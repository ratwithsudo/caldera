#define _GNU_SOURCE

#include "sources/launch.h"

#include "sources/steam/steam_read.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

static int mkdir_p(char *path) {
    for (char *slash = path + 1; *slash != '\0'; ++slash) {
        if (*slash != '/') {
            continue;
        }
        *slash = '\0';
        if (mkdir(path, 0755) != 0 && errno != EEXIST) {
            *slash = '/';
            return -1;
        }
        *slash = '/';
    }
    if (mkdir(path, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

static int steam_root(char *out, size_t out_len) {
    const char *home = getenv("HOME");
    const char *tails[] = {".steam/steam", ".steam/root", ".local/share/Steam"};
    if (home == NULL || home[0] == '\0') {
        return -1;
    }
    for (size_t i = 0; i < sizeof tails / sizeof tails[0]; ++i) {
        char candidate[PATH_MAX];
        snprintf(candidate, sizeof candidate, "%s/%s/steamapps/libraryfolders.vdf", home, tails[i]);
        if (access(candidate, R_OK) == 0) {
            snprintf(out, out_len, "%s/%s", home, tails[i]);
            return 0;
        }
    }
    return -1;
}

static int find_steam_bin(const char *root, char *out, size_t out_len) {
    const char *home = getenv("HOME");
    char candidate[PATH_MAX];
    if (home != NULL) {
        snprintf(candidate, sizeof candidate, "%s/.local/bin/steam", home);
        if (access(candidate, X_OK) == 0) {
            snprintf(out, out_len, "%s", candidate);
            return 0;
        }
    }
    const char *path = getenv("PATH");
    if (path != NULL) {
        const char *cursor = path;
        while (*cursor != '\0') {
            const char *end = strchr(cursor, ':');
            size_t length = end == NULL ? strlen(cursor) : (size_t)(end - cursor);
            if (length > 0 && length + 7 < sizeof candidate) {
                memcpy(candidate, cursor, length);
                candidate[length] = '\0';
                strcat(candidate, "/steam");
                if (access(candidate, X_OK) == 0) {
                    snprintf(out, out_len, "%s", candidate);
                    return 0;
                }
            }
            if (end == NULL) {
                break;
            }
            cursor = end + 1;
        }
    }
    if (root != NULL && root[0] != '\0') {
        snprintf(candidate, sizeof candidate, "%s/steam.sh", root);
        if (access(candidate, X_OK) == 0) {
            snprintf(out, out_len, "%s", candidate);
            return 0;
        }
    }
    return -1;
}

static pid_t g_last_pid = 0;

static int spawn_detached(const char *file, char *const argv[], char *const envp[], const char *cwd) {
    posix_spawnattr_t attr;
    posix_spawn_file_actions_t actions;
    pid_t pid = 0;
    int use_actions = 0;
    g_last_pid = 0;
    if (posix_spawnattr_init(&attr) != 0) {
        return -1;
    }
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
    posix_spawn_file_actions_init(&actions);
    if (cwd != NULL && cwd[0] != '\0' && posix_spawn_file_actions_addchdir_np(&actions, cwd) == 0) {
        use_actions = 1;
    }
    int rc = posix_spawn(&pid, file, use_actions ? &actions : NULL, &attr, argv, envp == NULL ? environ : envp);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);
    if (rc != 0) {
        errno = rc;
        return -1;
    }
    g_last_pid = pid;
    return 0;
}

static int spawnp_detached(const char *file, char *const argv[], const char *cwd) {
    posix_spawnattr_t attr;
    posix_spawn_file_actions_t actions;
    pid_t pid = 0;
    int use_actions = 0;
    g_last_pid = 0;
    if (posix_spawnattr_init(&attr) != 0) {
        return -1;
    }
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
    posix_spawn_file_actions_init(&actions);
    if (cwd != NULL && cwd[0] != '\0' && posix_spawn_file_actions_addchdir_np(&actions, cwd) == 0) {
        use_actions = 1;
    }
    int rc = posix_spawnp(&pid, file, use_actions ? &actions : NULL, &attr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attr);
    if (rc != 0) {
        errno = rc;
        return -1;
    }
    g_last_pid = pid;
    return 0;
}

static void fullscreen_rules(void) {
    static int applied = 0;
    if (applied) {
        return;
    }
    applied = 1;
    system("hyprctl eval 'hl.window_rule({ name = \"caldera-steam-fullscreen\", match = { class = \"^steam_app_[0-9]+$\" }, fullscreen = true, fullscreen_state = \"2 2\" })'");
    system("hyprctl eval 'hl.window_rule({ name = \"caldera-gamescope-fullscreen\", match = { class = \"^gamescope$\" }, fullscreen = true, fullscreen_state = \"2 2\" })'");
}

static void read_mode(int *width, int *height, int *refresh) {
    *width = 1920;
    *height = 1200;
    *refresh = 60;
    FILE *pipe = popen("hyprctl monitors -j", "r");
    if (pipe == NULL) {
        return;
    }
    char json[65536];
    size_t used = 0;
    size_t nread = 0;
    while (used + 1 < sizeof json && (nread = fread(json + used, 1, sizeof json - 1 - used, pipe)) > 0) {
        used += nread;
    }
    json[used] = '\0';
    pclose(pipe);
    const char *focused = strstr(json, "\"focused\": true");
    if (focused == NULL) {
        focused = strstr(json, "\"focused\":true");
    }
    if (focused == NULL) {
        return;
    }
    const char *start = focused - 2500;
    if (start < json) {
        start = json;
    }
    const char *width_at = NULL;
    const char *height_at = NULL;
    const char *refresh_at = NULL;
    for (const char *cursor = start; cursor < focused; ++cursor) {
        if (strncmp(cursor, "\"width\":", 8) == 0) {
            width_at = cursor;
        } else if (strncmp(cursor, "\"height\":", 9) == 0) {
            height_at = cursor;
        } else if (strncmp(cursor, "\"refreshRate\":", 15) == 0) {
            refresh_at = cursor;
        }
    }
    if (width_at != NULL) {
        *width = atoi(strchr(width_at, ':') + 1);
    }
    if (height_at != NULL) {
        *height = atoi(strchr(height_at, ':') + 1);
    }
    if (refresh_at != NULL) {
        *refresh = atoi(strchr(refresh_at, ':') + 1);
    }
    if (*width < 640 || *height < 480) {
        *width = 1920;
        *height = 1200;
    }
    if (*refresh < 30 || *refresh > 500) {
        *refresh = 60;
    }
}

static int find_gamescope(char *out, size_t out_len) {
    if (access("/usr/bin/gamescope", X_OK) == 0) {
        snprintf(out, out_len, "%s", "/usr/bin/gamescope");
        return 0;
    }
    const char *path = getenv("PATH");
    if (path == NULL) {
        return -1;
    }
    const char *cursor = path;
    while (*cursor != '\0') {
        const char *end = strchr(cursor, ':');
        size_t length = end == NULL ? strlen(cursor) : (size_t)(end - cursor);
        char candidate[PATH_MAX];
        if (length > 0 && length + 12 < sizeof candidate) {
            memcpy(candidate, cursor, length);
            candidate[length] = '\0';
            strcat(candidate, "/gamescope");
            if (access(candidate, X_OK) == 0) {
                snprintf(out, out_len, "%s", candidate);
                return 0;
            }
        }
        if (end == NULL) {
            break;
        }
        cursor = end + 1;
    }
    return -1;
}

static const char *skip_quoted(const char *text) {
    if (text == NULL || *text != '"') {
        return text;
    }
    ++text;
    while (*text != '\0' && *text != '"') {
        if (*text == '\\' && text[1] != '\0') {
            text += 2;
            continue;
        }
        ++text;
    }
    if (*text == '"') {
        ++text;
    }
    return text;
}

static const char *brace_end(const char *open) {
    int depth = 0;
    if (open == NULL || *open != '{') {
        return NULL;
    }
    for (const char *cursor = open; *cursor != '\0';) {
        if (*cursor == '"') {
            cursor = skip_quoted(cursor);
            continue;
        }
        if (*cursor == '{') {
            ++depth;
        } else if (*cursor == '}') {
            --depth;
            if (depth == 0) {
                return cursor;
            }
        }
        ++cursor;
    }
    return NULL;
}

static int vdf_sane(const char *text) {
    int depth = 0;
    int in_string = 0;
    int escaped = 0;
    if (text == NULL) {
        return 0;
    }
    for (const char *cursor = text; *cursor != '\0'; ++cursor) {
        if (in_string) {
            if (escaped) {
                escaped = 0;
            } else if (*cursor == '\\') {
                escaped = 1;
            } else if (*cursor == '"') {
                in_string = 0;
            }
            continue;
        }
        if (*cursor == '"') {
            in_string = 1;
        } else if (*cursor == '{') {
            ++depth;
        } else if (*cursor == '}') {
            --depth;
            if (depth < 0) {
                return 0;
            }
        }
    }
    return depth == 0 && !in_string;
}

static int line_tabs(const char *text, const char *at) {
    const char *line = at;
    int tabs = 0;
    while (line > text && line[-1] != '\n') {
        --line;
    }
    for (const char *cursor = line; cursor < at; ++cursor) {
        if (*cursor == '\t') {
            ++tabs;
        }
    }
    return tabs;
}

static void tabs_into(char *out, int count) {
    if (count < 1) {
        count = 1;
    }
    if (count > 16) {
        count = 16;
    }
    memset(out, '\t', (size_t)count);
    out[count] = '\0';
}

static void steam_fullscreen_option(long long appid, int width, int height, int refresh) {
    const char *home = getenv("HOME");
    char userdata[PATH_MAX];
    char config_path[PATH_MAX];
    char option[512];
    DIR *directory;
    struct dirent *entry;
    if (home == NULL || width < 640 || height < 480) {
        return;
    }
    snprintf(userdata, sizeof userdata, "%s/.local/share/Steam/userdata", home);
    directory = opendir(userdata);
    if (directory == NULL) {
        return;
    }
    config_path[0] = '\0';
    while ((entry = readdir(directory)) != NULL) {
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        snprintf(config_path, sizeof config_path, "%s/%s/config/localconfig.vdf", userdata, entry->d_name);
        if (access(config_path, R_OK) == 0) {
            break;
        }
        config_path[0] = '\0';
    }
    closedir(directory);
    if (config_path[0] == '\0') {
        return;
    }
    snprintf(option, sizeof option,
             "gamescope -f -W %d -H %d -w %d -h %d -r %d --force-windows-fullscreen -e -- %%command%%",
             width, height, width, height, refresh);
    FILE *file = fopen(config_path, "rb");
    if (file == NULL) {
        return;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return;
    }
    long bytes = ftell(file);
    if (bytes < 0 || bytes > 8 * 1024 * 1024) {
        fclose(file);
        return;
    }
    rewind(file);
    char *text = malloc((size_t)bytes + 1);
    if (text == NULL || fread(text, 1, (size_t)bytes, file) != (size_t)bytes) {
        free(text);
        fclose(file);
        return;
    }
    text[bytes] = '\0';
    fclose(file);
    const char *apps = strstr(text, "\"apps\"");
    const char *apps_open = apps == NULL ? NULL : strchr(apps, '{');
    const char *apps_end = brace_end(apps_open);
    if (apps_end == NULL) {
        free(text);
        return;
    }
    char needle[40];
    snprintf(needle, sizeof needle, "\"%lld\"", appid);
    const char *hit = apps_open;
    const char *block = NULL;
    while (hit < apps_end && (hit = strstr(hit, needle)) != NULL && hit < apps_end) {
        const char *before = hit;
        while (before > apps_open && (before[-1] == ' ' || before[-1] == '\t')) {
            --before;
        }
        if (before > apps_open && (before[-1] == '\n' || before[-1] == '{')) {
            const char *after = hit + strlen(needle);
            while (*after == ' ' || *after == '\t' || *after == '\n' || *after == '\r') {
                ++after;
            }
            if (*after == '{') {
                block = after;
                break;
            }
        }
        hit += strlen(needle);
    }
    char insert[1200];
    char value[1024];
    const char *replace_from = NULL;
    const char *replace_to = NULL;
    const char *insert_at = NULL;
    insert[0] = '\0';
    value[0] = '\0';
    if (block != NULL) {
        const char *block_end = brace_end(block);
        const char *key = block_end == NULL || block_end > apps_end ? NULL : strstr(block, "\"LaunchOptions\"");
        if (key != NULL && key < block_end) {
            const char *quote = strchr(key + 15, '"');
            const char *end_quote = quote == NULL ? NULL : skip_quoted(quote);
            if (quote == NULL || end_quote == NULL || end_quote <= quote || end_quote[-1] != '"' || end_quote > block_end) {
                free(text);
                return;
            }
            const char *inner = quote + 1;
            size_t inner_len = (size_t)(end_quote - 1 - inner);
            for (size_t i = 0; i < inner_len; ++i) {
                if (inner[i] == '"') {
                    free(text);
                    return;
                }
            }
            const char *command = NULL;
            for (size_t i = 0; i + 9 <= inner_len; ++i) {
                if (memcmp(inner + i, "%command%", 9) == 0) {
                    command = inner + i;
                    break;
                }
            }
            char prefix[512];
            char suffix[512];
            prefix[0] = '\0';
            suffix[0] = '\0';
            if (command != NULL) {
                size_t prefix_len = (size_t)(command - inner);
                size_t suffix_len = inner_len - prefix_len - 9;
                if (prefix_len >= sizeof prefix || suffix_len >= sizeof suffix) {
                    free(text);
                    return;
                }
                memcpy(prefix, inner, prefix_len);
                prefix[prefix_len] = '\0';
                memcpy(suffix, command + 9, suffix_len);
                suffix[suffix_len] = '\0';
                char *gamescope_at = strstr(prefix, "gamescope ");
                char *last = NULL;
                while (gamescope_at != NULL) {
                    last = gamescope_at;
                    gamescope_at = strstr(gamescope_at + 1, "gamescope ");
                }
                if (last != NULL) {
                    *last = '\0';
                }
            } else if (inner_len > 0 && strncmp(inner, "gamescope ", 10) != 0) {
                if (inner_len + 1 >= sizeof suffix) {
                    free(text);
                    return;
                }
                suffix[0] = ' ';
                memcpy(suffix + 1, inner, inner_len);
                suffix[inner_len + 1] = '\0';
            }
            if (snprintf(value, sizeof value, "%s%s%s", prefix, option, suffix) >= (int)sizeof value) {
                free(text);
                return;
            }
            if (strlen(value) == inner_len && memcmp(inner, value, inner_len) == 0) {
                free(text);
                return;
            }
            replace_from = quote;
            replace_to = end_quote;
        } else {
            char pad[17];
            tabs_into(pad, line_tabs(text, block) + 1);
            if (snprintf(insert, sizeof insert, "\n%s\"LaunchOptions\"\t\t\"%s\"", pad, option) >= (int)sizeof insert) {
                free(text);
                return;
            }
            insert_at = block + 1;
        }
    } else {
        char pad[17];
        char inner_pad[17];
        tabs_into(pad, line_tabs(text, apps_end) + 1);
        tabs_into(inner_pad, line_tabs(text, apps_end) + 2);
        if (snprintf(insert, sizeof insert,
                     "%s\"%lld\"\n%s{\n%s\"LaunchOptions\"\t\t\"%s\"\n%s}\n",
                     pad, appid, pad, inner_pad, option, pad) >= (int)sizeof insert) {
            free(text);
            return;
        }
        insert_at = apps_end;
        while (insert_at > text && insert_at[-1] != '\n') {
            --insert_at;
        }
    }
    size_t extra = replace_from != NULL ? strlen(value) + 2 : strlen(insert);
    char *next = malloc((size_t)bytes + extra + 8);
    if (next == NULL) {
        free(text);
        return;
    }
    if (replace_from != NULL) {
        size_t head = (size_t)(replace_from - text);
        memcpy(next, text, head);
        next[head] = '"';
        memcpy(next + head + 1, value, strlen(value));
        next[head + 1 + strlen(value)] = '"';
        strcpy(next + head + 2 + strlen(value), replace_to);
    } else if (insert_at != NULL) {
        size_t head = (size_t)(insert_at - text);
        memcpy(next, text, head);
        memcpy(next + head, insert, strlen(insert));
        strcpy(next + head + strlen(insert), insert_at);
    } else {
        free(next);
        free(text);
        return;
    }
    size_t next_len = strlen(next);
    if (!vdf_sane(next) || next_len + 100 < (size_t)bytes || next_len > (size_t)bytes + 4096) {
        fprintf(stderr, "launch: left Steam launch options unchanged\n");
        free(next);
        free(text);
        return;
    }
    char backup[PATH_MAX];
    if (strlen(config_path) + 12 < sizeof backup) {
        snprintf(backup, sizeof backup, "%s.caldera-bak", config_path);
        if (access(backup, F_OK) != 0) {
            FILE *saved = fopen(backup, "wb");
            if (saved != NULL) {
                if (fwrite(text, 1, (size_t)bytes, saved) != (size_t)bytes) {
                    fclose(saved);
                    unlink(backup);
                } else {
                    fclose(saved);
                }
            }
        }
    }
    char temporary[PATH_MAX];
    snprintf(temporary, sizeof temporary, "%s.caldera", config_path);
    FILE *out = fopen(temporary, "wb");
    if (out != NULL && fwrite(next, 1, next_len, out) == next_len && fclose(out) == 0) {
        if (rename(temporary, config_path) != 0) {
            unlink(temporary);
        } else {
            fprintf(stderr, "launch: fullscreen option for %lld\n", appid);
        }
    } else if (out != NULL) {
        fclose(out);
        unlink(temporary);
    }
    free(next);
    free(text);
}

static int spawn_fullscreen(const char *file, char **argv, char **envp, const char *cwd) {
    char gamescope[PATH_MAX];
    char width[16];
    char height[16];
    char refresh[16];
    char *owned[24];
    char *wrapped[64];
    int owned_count = 0;
    int argc = 0;
    int wrapped_count = 0;
    int started;
    int mode_width = 0;
    int mode_height = 0;
    int mode_refresh = 0;
    fullscreen_rules();
    while (argv[argc] != NULL) {
        ++argc;
    }
    if (find_gamescope(gamescope, sizeof gamescope) != 0 || argc + 16 >= 64) {
        return spawn_detached(file, argv, envp, cwd);
    }
    read_mode(&mode_width, &mode_height, &mode_refresh);
    snprintf(width, sizeof width, "%d", mode_width);
    snprintf(height, sizeof height, "%d", mode_height);
    snprintf(refresh, sizeof refresh, "%d", mode_refresh);
    owned[owned_count++] = strdup(gamescope);
    owned[owned_count++] = strdup("-f");
    owned[owned_count++] = strdup("-W");
    owned[owned_count++] = strdup(width);
    owned[owned_count++] = strdup("-H");
    owned[owned_count++] = strdup(height);
    owned[owned_count++] = strdup("-w");
    owned[owned_count++] = strdup(width);
    owned[owned_count++] = strdup("-h");
    owned[owned_count++] = strdup(height);
    owned[owned_count++] = strdup("-r");
    owned[owned_count++] = strdup(refresh);
    owned[owned_count++] = strdup("--force-windows-fullscreen");
    if (getenv("WAYLAND_DISPLAY") != NULL) {
        owned[owned_count++] = strdup("--backend");
        owned[owned_count++] = strdup("wayland");
    }
    owned[owned_count++] = strdup("--");
    for (int i = 0; i < owned_count; ++i) {
        if (owned[i] == NULL) {
            for (int j = 0; j < owned_count; ++j) {
                free(owned[j]);
            }
            return spawn_detached(file, argv, envp, cwd);
        }
        wrapped[wrapped_count++] = owned[i];
    }
    for (int i = 0; i < argc; ++i) {
        wrapped[wrapped_count++] = argv[i];
    }
    wrapped[wrapped_count] = NULL;
    started = spawn_detached(wrapped[0], wrapped, envp, cwd);
    for (int i = 0; i < owned_count; ++i) {
        free(owned[i]);
    }
    return started;
}

static int proc_alive(pid_t pid) {
    char path[64];
    char stat_text[1024];
    FILE *file;
    size_t bytes;
    char *paren;
    if (pid <= 0) {
        return 0;
    }
    snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
    file = fopen(path, "r");
    if (file == NULL) {
        return 0;
    }
    bytes = fread(stat_text, 1, sizeof stat_text - 1, file);
    fclose(file);
    if (bytes == 0) {
        return 0;
    }
    stat_text[bytes] = '\0';
    paren = strrchr(stat_text, ')');
    if (paren == NULL || paren[1] != ' ' || paren[2] == '\0' || paren[2] == 'Z') {
        return 0;
    }
    return 1;
}

static int cmdline_has_arg(pid_t pid, const char *needle, int *is_gamescope) {
    char path[64];
    char buffer[65536];
    FILE *file;
    size_t bytes;
    size_t length;
    size_t index = 0;
    int found = 0;
    if (needle == NULL || needle[0] == '\0') {
        return 0;
    }
    snprintf(path, sizeof path, "/proc/%d/cmdline", (int)pid);
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    bytes = fread(buffer, 1, sizeof buffer, file);
    fclose(file);
    length = strlen(needle);
    if (is_gamescope != NULL) {
        size_t first = 0;
        const char *base = buffer;
        while (first < bytes && buffer[first] != '\0') {
            if (buffer[first] == '/') {
                base = buffer + first + 1;
            }
            ++first;
        }
        *is_gamescope = (size_t)(buffer + first - base) == 9 && memcmp(base, "gamescope", 9) == 0;
    }
    while (index < bytes) {
        size_t end = index;
        while (end < bytes && buffer[end] != '\0') {
            ++end;
        }
        if (end - index == length && memcmp(buffer + index, needle, length) == 0) {
            found = 1;
        }
        if (end >= bytes) {
            break;
        }
        index = end + 1;
    }
    return found;
}

static pid_t find_by_executable(const char *executable) {
    DIR *directory;
    struct dirent *entry;
    pid_t gamescope_pid = 0;
    pid_t other_pid = 0;
    if (executable == NULL || executable[0] == '\0') {
        return 0;
    }
    directory = opendir("/proc");
    if (directory == NULL) {
        return 0;
    }
    while ((entry = readdir(directory)) != NULL) {
        pid_t pid;
        int is_gamescope = 0;
        char *end = NULL;
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        pid = (pid_t)strtol(entry->d_name, &end, 10);
        if (end == NULL || *end != '\0' || !proc_alive(pid)) {
            continue;
        }
        if (!cmdline_has_arg(pid, executable, &is_gamescope)) {
            continue;
        }
        if (is_gamescope) {
            gamescope_pid = pid;
        } else if (other_pid == 0) {
            other_pid = pid;
        }
    }
    closedir(directory);
    return gamescope_pid != 0 ? gamescope_pid : other_pid;
}

static pid_t pid_near(const char *json, const char *at) {
    const char *window_start = at;
    const char *window_end;
    const char *pid_key;
    char *end = NULL;
    long value;
    while (window_start > json && *window_start != '{') {
        --window_start;
    }
    window_end = strchr(at, '}');
    if (window_end == NULL) {
        return 0;
    }
    pid_key = strstr(window_start, "\"pid\":");
    if (pid_key == NULL || pid_key > window_end) {
        return 0;
    }
    value = strtol(pid_key + 6, &end, 10);
    if (value <= 0) {
        return 0;
    }
    return (pid_t)value;
}

static pid_t find_steam_app(long long appid) {
    char needle[80];
    char json[1 << 20];
    FILE *pipe;
    size_t bytes = 0;
    const char *cursor;
    pid_t found = 0;
    snprintf(needle, sizeof needle, "\"steam_app_%lld\"", appid);
    pipe = popen("hyprctl clients -j", "r");
    if (pipe == NULL) {
        return 0;
    }
    bytes = fread(json, 1, sizeof json - 1, pipe);
    pclose(pipe);
    json[bytes] = '\0';
    cursor = json;
    while (found == 0 && (cursor = strstr(cursor, needle)) != NULL) {
        found = pid_near(json, cursor);
        if (!proc_alive(found)) {
            found = 0;
        }
        cursor += strlen(needle);
    }
    return found;
}

struct tracked_launch {
    long long appid;
    pid_t pid;
    time_t started;
    int seen;
    char executable[PATH_MAX];
};

static struct tracked_launch tracked[8];

static int same_game(const struct tracked_launch *slot, long long appid, const char *executable) {
    if (appid != 0 && slot->appid == appid) {
        return 1;
    }
    if (executable != NULL && executable[0] != '\0' && slot->executable[0] != '\0' &&
        strcmp(slot->executable, executable) == 0) {
        return 1;
    }
    return 0;
}

static void focus_pid(pid_t pid) {
    char command[192];
    if (!proc_alive(pid)) {
        return;
    }
    snprintf(command, sizeof command, "hyprctl dispatch 'hl.dsp.focus({ window = \"pid:%d\" })' >/dev/null 2>&1", (int)pid);
    system(command);
}

static struct tracked_launch *track_slot(long long appid, const char *executable, int create) {
    struct tracked_launch *empty = NULL;
    for (size_t i = 0; i < sizeof tracked / sizeof tracked[0]; ++i) {
        if (tracked[i].appid == 0 && tracked[i].executable[0] == '\0') {
            if (empty == NULL) {
                empty = &tracked[i];
            }
            continue;
        }
        if (same_game(&tracked[i], appid, executable)) {
            return &tracked[i];
        }
    }
    if (!create || empty == NULL) {
        return empty;
    }
    memset(empty, 0, sizeof *empty);
    empty->appid = appid;
    if (executable != NULL) {
        snprintf(empty->executable, sizeof empty->executable, "%s", executable);
    }
    return empty;
}

static int hold_existing(long long appid, const char *executable) {
    pid_t live = 0;
    struct tracked_launch *slot;
    time_t now = time(NULL);
    if (executable != NULL && executable[0] != '\0') {
        live = find_by_executable(executable);
    }
    if (live <= 0 && appid > 0) {
        live = find_steam_app(appid);
    }
    slot = track_slot(appid, executable, 0);
    if (live > 0) {
        if (slot == NULL) {
            slot = track_slot(appid, executable, 1);
        }
        if (slot != NULL) {
            slot->pid = live;
            slot->seen = 1;
            slot->appid = appid;
        }
        focus_pid(live);
        fprintf(stderr, "launch: already running %lld\n", appid);
        return 1;
    }
    if (slot != NULL && slot->pid > 0 && proc_alive(slot->pid)) {
        focus_pid(slot->pid);
        fprintf(stderr, "launch: already running %lld\n", appid);
        return 1;
    }
    if (slot != NULL && slot->seen) {
        memset(slot, 0, sizeof *slot);
        return 0;
    }
    if (slot != NULL && slot->started != 0 && now - slot->started < 60) {
        fprintf(stderr, "launch: already starting %lld\n", appid);
        return 1;
    }
    if (slot != NULL) {
        memset(slot, 0, sizeof *slot);
    }
    return 0;
}

static void remember_launch(long long appid, const char *executable, pid_t pid) {
    struct tracked_launch *slot = track_slot(appid, executable, 1);
    if (slot == NULL) {
        return;
    }
    slot->appid = appid;
    slot->pid = pid;
    slot->started = time(NULL);
    slot->seen = pid > 0;
    if (executable != NULL) {
        snprintf(slot->executable, sizeof slot->executable, "%s", executable);
    }
}

static pid_t live_game(long long appid, const char *executable) {
    pid_t live = 0;
    if (executable != NULL && executable[0] != '\0') {
        live = find_by_executable(executable);
    }
    if (live <= 0 && appid > 0) {
        live = find_steam_app(appid);
    }
    if (live <= 0) {
        struct tracked_launch *slot = track_slot(appid, executable, 0);
        if (slot != NULL && slot->pid > 0 && proc_alive(slot->pid)) {
            live = slot->pid;
        }
    }
    return live;
}

static int proc_comm(pid_t pid, char *out, size_t out_len) {
    char path[64];
    FILE *file;
    size_t length;
    if (out_len == 0) {
        return -1;
    }
    out[0] = '\0';
    snprintf(path, sizeof path, "/proc/%d/comm", (int)pid);
    file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }
    if (fgets(out, (int)out_len, file) == NULL) {
        fclose(file);
        return -1;
    }
    fclose(file);
    length = strlen(out);
    if (length > 0 && out[length - 1] == '\n') {
        out[length - 1] = '\0';
    }
    return 0;
}

static int protected_pid(pid_t pid) {
    pid_t self = getpid();
    if (pid <= 1 || pid == self) {
        return 1;
    }
    if (getpgid(pid) == getpgid(self)) {
        return 1;
    }
    return 0;
}

static int steam_client_pid(pid_t pid) {
    char comm[64];
    if (proc_comm(pid, comm, sizeof comm) != 0) {
        return 0;
    }
    return strcmp(comm, "steam") == 0 || strcmp(comm, "steamwebhelper") == 0;
}

static void kill_pid(pid_t pid) {
    if (pid <= 1 || protected_pid(pid) || steam_client_pid(pid) || !proc_alive(pid)) {
        return;
    }
    kill(pid, SIGKILL);
}

static pid_t parent_pid(pid_t pid) {
    char path[64];
    char statbuf[256];
    FILE *file;
    pid_t ppid = 0;
    snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
    file = fopen(path, "r");
    if (file == NULL) {
        return 0;
    }
    if (fgets(statbuf, sizeof statbuf, file) != NULL) {
        char *close = strrchr(statbuf, ')');
        if (close != NULL) {
            sscanf(close + 2, "%*c %d", &ppid);
        }
    }
    fclose(file);
    return ppid;
}

static void kill_descendants(pid_t parent) {
    DIR *directory = opendir("/proc");
    struct dirent *entry;
    if (directory == NULL || parent <= 1) {
        if (directory != NULL) {
            closedir(directory);
        }
        return;
    }
    while ((entry = readdir(directory)) != NULL) {
        pid_t pid;
        char *end = NULL;
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        pid = (pid_t)strtol(entry->d_name, &end, 10);
        if (end == NULL || *end != '\0' || pid == parent) {
            continue;
        }
        if (parent_pid(pid) == parent) {
            kill_descendants(pid);
            kill_pid(pid);
        }
    }
    closedir(directory);
}

static void kill_session(pid_t sid) {
    DIR *directory;
    struct dirent *entry;
    pid_t members[512];
    size_t count = 0;
    if (sid <= 1) {
        return;
    }
    directory = opendir("/proc");
    if (directory == NULL) {
        return;
    }
    while ((entry = readdir(directory)) != NULL && count < sizeof members / sizeof members[0]) {
        pid_t pid;
        char *end = NULL;
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        pid = (pid_t)strtol(entry->d_name, &end, 10);
        if (end == NULL || *end != '\0') {
            continue;
        }
        if (getsid(pid) == sid) {
            members[count++] = pid;
        }
    }
    closedir(directory);
    for (size_t i = 0; i < count; ++i) {
        kill_descendants(members[i]);
    }
    for (size_t i = 0; i < count; ++i) {
        kill_pid(members[i]);
    }
}

static int environ_has_appid(pid_t pid, long long appid) {
    char path[64];
    char buffer[65536];
    char steam_app[48];
    char steam_game[48];
    FILE *file;
    size_t bytes;
    size_t index = 0;
    if (appid == 0) {
        return 0;
    }
    snprintf(path, sizeof path, "/proc/%d/environ", (int)pid);
    file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    bytes = fread(buffer, 1, sizeof buffer, file);
    fclose(file);
    snprintf(steam_app, sizeof steam_app, "SteamAppId=%lld", appid);
    snprintf(steam_game, sizeof steam_game, "SteamGameId=%lld", appid);
    while (index < bytes) {
        size_t end = index;
        while (end < bytes && buffer[end] != '\0') {
            ++end;
        }
        if ((end - index == strlen(steam_app) && memcmp(buffer + index, steam_app, end - index) == 0) ||
            (end - index == strlen(steam_game) && memcmp(buffer + index, steam_game, end - index) == 0)) {
            return 1;
        }
        if (end >= bytes) {
            break;
        }
        index = end + 1;
    }
    return 0;
}

static void kill_appid_processes(long long appid) {
    DIR *directory = opendir("/proc");
    struct dirent *entry;
    if (directory == NULL || appid == 0) {
        if (directory != NULL) {
            closedir(directory);
        }
        return;
    }
    while ((entry = readdir(directory)) != NULL) {
        pid_t pid;
        char *end = NULL;
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }
        pid = (pid_t)strtol(entry->d_name, &end, 10);
        if (end == NULL || *end != '\0') {
            continue;
        }
        if (environ_has_appid(pid, appid)) {
            kill_descendants(pid);
            kill_pid(pid);
        }
    }
    closedir(directory);
}

static int another_game_running(long long appid, const char *executable) {
    for (size_t i = 0; i < sizeof tracked / sizeof tracked[0]; ++i) {
        if (tracked[i].appid == 0 && tracked[i].executable[0] == '\0') {
            continue;
        }
        if (same_game(&tracked[i], appid, executable)) {
            continue;
        }
        if (live_game(tracked[i].appid, tracked[i].executable) > 0) {
            return 1;
        }
    }
    return 0;
}

int caldera_game_running(long long appid, const char *executable) {
    return live_game(appid, executable) > 0;
}

int caldera_game_stop(long long appid, const char *executable) {
    pid_t live = live_game(appid, executable);
    pid_t sid;
    pid_t self_sid;
    struct tracked_launch *slot;
    if (live <= 0) {
        return -1;
    }
    sid = getsid(live);
    self_sid = getsid(0);
    if (sid > 1 && sid != self_sid && !steam_client_pid(sid)) {
        kill_session(sid);
    } else {
        kill_descendants(live);
        kill_pid(live);
    }
    kill_appid_processes(appid);
    slot = track_slot(appid, executable, 0);
    if (slot != NULL) {
        memset(slot, 0, sizeof *slot);
    }
    fprintf(stderr, "launch: killed %lld\n", appid);
    return 0;
}

int caldera_launch_steam(long long appid) {
    char root[PATH_MAX];
    char bin[PATH_MAX];
    char url[64];
    if (appid <= 0) {
        return -1;
    }
    if (hold_existing(appid, NULL)) {
        return 0;
    }
    if (another_game_running(appid, NULL)) {
        fprintf(stderr, "launch: another game is running\n");
        return -1;
    }
    steam_root(root, sizeof root);
    if (find_steam_bin(root, bin, sizeof bin) != 0) {
        fprintf(stderr, "launch: steam client was not found\n");
        return -1;
    }
    snprintf(url, sizeof url, "steam://rungameid/%lld", appid);
    int mode_width = 0;
    int mode_height = 0;
    int mode_refresh = 0;
    read_mode(&mode_width, &mode_height, &mode_refresh);
    fullscreen_rules();
    steam_fullscreen_option(appid, mode_width, mode_height, mode_refresh);
    char *argv[] = {bin, url, NULL};
    if (spawn_detached(bin, argv, NULL, NULL) != 0) {
        fprintf(stderr, "launch: steam failed to start %s\n", url);
        return -1;
    }
    remember_launch(appid, NULL, 0);
    fprintf(stderr, "launch: steam %lld\n", appid);
    return 0;
}

static void add_library(char libraries[][PATH_MAX], size_t *count, size_t max, const char *path) {
    if (path == NULL || path[0] == '\0' || *count >= max) {
        return;
    }
    for (size_t i = 0; i < *count; ++i) {
        if (strcmp(libraries[i], path) == 0) {
            return;
        }
    }
    snprintf(libraries[*count], PATH_MAX, "%s", path);
    *count += 1;
}

static void read_libraries(const char *root, char libraries[][PATH_MAX], size_t *count, size_t max) {
    char vdf_path[PATH_MAX];
    snprintf(vdf_path, sizeof vdf_path, "%s/steamapps/libraryfolders.vdf", root);
    FILE *file = fopen(vdf_path, "rb");
    if (file == NULL) {
        return;
    }
    char line[PATH_MAX];
    while (fgets(line, sizeof line, file) != NULL) {
        char *key = strstr(line, "\"path\"");
        if (key == NULL) {
            continue;
        }
        char *open = strchr(key + 6, '"');
        if (open == NULL) {
            continue;
        }
        char *close = strchr(open + 1, '"');
        if (close == NULL || close - open >= PATH_MAX) {
            continue;
        }
        *close = '\0';
        add_library(libraries, count, max, open + 1);
    }
    fclose(file);
}

static int proton_script(const char *directory, const char *name, char *out, size_t out_len) {
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s/proton", directory, name);
    if (access(path, X_OK) != 0) {
        return -1;
    }
    snprintf(out, out_len, "%s", path);
    return 0;
}

static int find_proton(const char *name, const char *root, char libraries[][PATH_MAX], size_t library_count, char *out, size_t out_len) {
    char directory[PATH_MAX];
    if (name == NULL || name[0] == '\0') {
        return -1;
    }
    snprintf(directory, sizeof directory, "%s/compatibilitytools.d", root);
    if (proton_script(directory, name, out, out_len) == 0) {
        return 0;
    }
    snprintf(directory, sizeof directory, "%s/steamapps/common", root);
    if (proton_script(directory, name, out, out_len) == 0) {
        return 0;
    }
    for (size_t i = 0; i < library_count; ++i) {
        snprintf(directory, sizeof directory, "%s/compatibilitytools.d", libraries[i]);
        if (proton_script(directory, name, out, out_len) == 0) {
            return 0;
        }
        snprintf(directory, sizeof directory, "%s/steamapps/common", libraries[i]);
        if (proton_script(directory, name, out, out_len) == 0) {
            return 0;
        }
    }
    return -1;
}

static int split_arguments(const char *text, char **out, int max) {
    int count = 0;
    if (text == NULL) {
        return 0;
    }
    while (*text != '\0' && count < max) {
        while (*text == ' ' || *text == '\t') {
            ++text;
        }
        if (*text == '\0') {
            break;
        }
        char token[PATH_MAX];
        size_t length = 0;
        int quote = 0;
        while (*text != '\0' && length + 1 < sizeof token) {
            if (!quote && (*text == ' ' || *text == '\t')) {
                break;
            }
            if (*text == '"') {
                quote = !quote;
                ++text;
                continue;
            }
            token[length++] = *text++;
        }
        token[length] = '\0';
        out[count] = strdup(token);
        if (out[count] == NULL) {
            return -1;
        }
        ++count;
    }
    return count;
}

static char *env_pair(const char *key, const char *value) {
    size_t bytes = strlen(key) + strlen(value) + 2;
    char *pair = malloc(bytes);
    if (pair != NULL) {
        snprintf(pair, bytes, "%s=%s", key, value);
    }
    return pair;
}

static int overridden(const char *entry) {
    const char *keys[] = {
        "STEAM_COMPAT_DATA_PATH=",
        "STEAM_COMPAT_CLIENT_INSTALL_PATH=",
        "STEAM_COMPAT_INSTALL_PATH=",
        "SteamAppId=",
        "SteamGameId=",
    };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        if (strncmp(entry, keys[i], strlen(keys[i])) == 0) {
            return 1;
        }
    }
    return 0;
}

struct install_slot {
    long long appid;
    pid_t pid;
};

static struct install_slot g_installs[8];

int caldera_manual_install_running(long long appid) {
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].appid != appid || g_installs[i].pid <= 0) {
            continue;
        }
        if (kill(g_installs[i].pid, 0) == 0) {
            return 1;
        }
        g_installs[i].appid = 0;
        g_installs[i].pid = 0;
    }
    return 0;
}

int caldera_manual_install_stop(long long appid) {
    int stopped = 0;
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].appid != appid || g_installs[i].pid <= 0) {
            continue;
        }
        /* spawn_detached makes the installer a session leader, so its pid is
         * also the process group to sweep. */
        killpg(g_installs[i].pid, SIGTERM);
        kill(g_installs[i].pid, SIGTERM);
        g_installs[i].appid = 0;
        g_installs[i].pid = 0;
        stopped = 1;
    }
    return stopped ? 0 : -1;
}

static void remember_install(long long appid, pid_t pid) {
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].appid == appid) {
            g_installs[i].pid = pid;
            return;
        }
    }
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].pid <= 0) {
            g_installs[i].appid = appid;
            g_installs[i].pid = pid;
            return;
        }
    }
}

/* The prefix maps Z: to the filesystem root, so an absolute Linux path can be
 * handed to the Windows installer unchanged apart from the drive and slashes. */
static void windows_path(const char *directory, char *out, size_t out_len) {
    size_t used = 0;
    if (out_len < 4) {
        return;
    }
    out[used++] = 'Z';
    out[used++] = ':';
    for (const char *cursor = directory; *cursor != '\0' && used + 2 < out_len; ++cursor) {
        out[used++] = *cursor == '/' ? '\\' : *cursor;
    }
    out[used] = '\0';
}

int caldera_manual_install(const char *setup, const char *proton, const char *directory, long long appid) {
    char root[PATH_MAX];
    char script[PATH_MAX];
    char compat[PATH_MAX];
    char mutable_compat[PATH_MAX];
    char install[PATH_MAX];
    char win_dir[PATH_MAX + 8];
    char dir_arg[PATH_MAX + 24];
    char log_arg[PATH_MAX + 40];
    char game_id[32];
    char libraries[16][PATH_MAX];
    size_t library_count = 0;
    char *argv[16];
    int argc = 0;
    /* FitGirl repacks crash on /VERYSILENT and abort when given /SP- or
     * /NOICONS. This minimal set skips every wizard page (and the music)
     * while keeping their custom progress window alive. */
    const char *flags[] = {"/SILENT", "/NORESTART", dir_arg, log_arg};
    if (setup == NULL || setup[0] == '\0' || access(setup, F_OK) != 0) {
        fprintf(stderr, "unpack: setup file is missing\n");
        return -1;
    }
    if (directory == NULL || directory[0] != '/' || strlen(directory) + 8 > sizeof win_dir) {
        fprintf(stderr, "unpack: unpack directory is missing\n");
        return -1;
    }
    snprintf(install, sizeof install, "%s", directory);
    if (mkdir_p(install) != 0) {
        fprintf(stderr, "unpack: could not create %s\n", directory);
        return -1;
    }
    windows_path(directory, win_dir, sizeof win_dir);
    /* No embedded quotes: posix_spawn argv is rebuilt into a Windows command
     * line by Wine, which quotes each space-containing argument itself.
     * Embedded quotes arrive doubled and the installer then cannot find the
     * path ("Error creating log file: Path not found"). */
    snprintf(dir_arg, sizeof dir_arg, "/DIR=%s", win_dir);
    snprintf(log_arg, sizeof log_arg, "/LOG=%s\\install.log", win_dir);
    if (proton != NULL && proton[0] != '\0') {
        if (steam_root(root, sizeof root) != 0) {
            fprintf(stderr, "unpack: Steam is not installed\n");
            return -1;
        }
        read_libraries(root, libraries, &library_count, 16);
        if (find_proton(proton, root, libraries, library_count, script, sizeof script) != 0) {
            fprintf(stderr, "unpack: Proton was not found: %s\n", proton);
            return -1;
        }
        const char *db = caldera_library_db_path();
        const char *db_slash = db == NULL ? NULL : strrchr(db, '/');
        if (db_slash == NULL) {
            fprintf(stderr, "unpack: no library directory for the Proton prefix\n");
            return -1;
        }
        snprintf(compat, sizeof compat, "%.*s/compatdata/%lld", (int)(db_slash - db), db, appid);
        snprintf(mutable_compat, sizeof mutable_compat, "%s", compat);
        if (mkdir_p(mutable_compat) != 0) {
            fprintf(stderr, "unpack: could not create %s\n", compat);
            return -1;
        }
        snprintf(game_id, sizeof game_id, "%lld", appid);
        /* No STEAM_COMPAT_INSTALL_PATH here: Proton's gamedrive remaps the
         * target drive, and FitGirl setups then write nowhere and abort. */
        char *data = env_pair("STEAM_COMPAT_DATA_PATH", compat);
        char *client = env_pair("STEAM_COMPAT_CLIENT_INSTALL_PATH", root);
        char *app = env_pair("SteamAppId", game_id);
        char *gid = env_pair("SteamGameId", game_id);
        if (data == NULL || client == NULL || app == NULL || gid == NULL) {
            free(data);
            free(client);
            free(app);
            free(gid);
            return -1;
        }
        size_t inherited = 0;
        while (environ[inherited] != NULL) {
            ++inherited;
        }
        char **envp = calloc(inherited + 5, sizeof *envp);
        if (envp == NULL) {
            free(data);
            free(client);
            free(app);
            free(gid);
            return -1;
        }
        size_t env_count = 0;
        for (size_t i = 0; i < inherited; ++i) {
            if (!overridden(environ[i])) {
                envp[env_count++] = environ[i];
            }
        }
        envp[env_count++] = data;
        envp[env_count++] = client;
        envp[env_count++] = app;
        envp[env_count++] = gid;
        envp[env_count] = NULL;
        argv[argc++] = script;
        argv[argc++] = "waitforexitandrun";
        argv[argc++] = (char *)setup;
        for (size_t i = 0; i < sizeof flags / sizeof flags[0]; ++i) {
            argv[argc++] = (char *)flags[i];
        }
        argv[argc] = NULL;
        int started = spawn_detached(script, argv, envp, install);
        free(data);
        free(client);
        free(app);
        free(gid);
        free(envp);
        if (started != 0) {
            fprintf(stderr, "unpack: Proton failed to start\n");
            return -1;
        }
        remember_install(appid, g_last_pid);
        fprintf(stderr, "unpack: proton %s into %s\n", proton, directory);
        return 0;
    }
    argv[argc++] = "wine";
    argv[argc++] = (char *)setup;
    for (size_t i = 0; i < sizeof flags / sizeof flags[0]; ++i) {
        argv[argc++] = (char *)flags[i];
    }
    argv[argc] = NULL;
    if (spawnp_detached("wine", argv, install) != 0) {
        fprintf(stderr, "unpack: wine failed to start\n");
        return -1;
    }
    remember_install(appid, g_last_pid);
    fprintf(stderr, "unpack: wine into %s\n", directory);
    return 0;
}

int caldera_launch_custom(const char *executable, const char *proton, const char *arguments, long long appid) {
    char root[PATH_MAX];
    char script[PATH_MAX];
    char compat[PATH_MAX];
    char mutable_compat[PATH_MAX];
    char install[PATH_MAX];
    char game_id[32];
    char libraries[16][PATH_MAX];
    size_t library_count = 0;
    char *extra[32];
    int extra_count = 0;
    char *argv[40];
    int argc = 0;
    const char *slash;
    const char *launch_file;
    if (executable == NULL || executable[0] == '\0' || access(executable, F_OK) != 0) {
        fprintf(stderr, "launch: executable is missing\n");
        return -1;
    }
    if (hold_existing(appid, executable)) {
        return 0;
    }
    if (another_game_running(appid, executable)) {
        fprintf(stderr, "launch: another game is running\n");
        return -1;
    }
    extra_count = split_arguments(arguments, extra, 32);
    if (extra_count < 0) {
        return -1;
    }
    slash = strrchr(executable, '/');
    if (slash == NULL || slash == executable) {
        snprintf(install, sizeof install, "%s", ".");
    } else {
        size_t length = (size_t)(slash - executable);
        if (length >= sizeof install) {
            length = sizeof install - 1;
        }
        memcpy(install, executable, length);
        install[length] = '\0';
    }
    script[0] = '\0';
    if (proton != NULL && proton[0] != '\0') {
        if (steam_root(root, sizeof root) != 0) {
            fprintf(stderr, "launch: Steam is not installed\n");
            goto fail;
        }
        read_libraries(root, libraries, &library_count, 16);
        if (find_proton(proton, root, libraries, library_count, script, sizeof script) != 0) {
            fprintf(stderr, "launch: Proton was not found: %s\n", proton);
            goto fail;
        }
        const char *db = caldera_library_db_path();
        const char *db_slash = db == NULL ? NULL : strrchr(db, '/');
        if (db_slash == NULL) {
            fprintf(stderr, "launch: no library directory for the Proton prefix\n");
            goto fail;
        }
        snprintf(compat, sizeof compat, "%.*s/compatdata/%lld", (int)(db_slash - db), db, appid);
        snprintf(mutable_compat, sizeof mutable_compat, "%s", compat);
        if (mkdir_p(mutable_compat) != 0) {
            fprintf(stderr, "launch: could not create %s\n", compat);
            goto fail;
        }
        snprintf(game_id, sizeof game_id, "%lld", appid);
        char *data = env_pair("STEAM_COMPAT_DATA_PATH", compat);
        char *client = env_pair("STEAM_COMPAT_CLIENT_INSTALL_PATH", root);
        char *installed = env_pair("STEAM_COMPAT_INSTALL_PATH", install);
        char *app = env_pair("SteamAppId", game_id);
        char *gid = env_pair("SteamGameId", game_id);
        if (data == NULL || client == NULL || installed == NULL || app == NULL || gid == NULL) {
            free(data);
            free(client);
            free(installed);
            free(app);
            free(gid);
            goto fail;
        }
        size_t inherited = 0;
        while (environ[inherited] != NULL) {
            ++inherited;
        }
        char **envp = calloc(inherited + 6, sizeof *envp);
        if (envp == NULL) {
            free(data);
            free(client);
            free(installed);
            free(app);
            free(gid);
            goto fail;
        }
        size_t env_count = 0;
        for (size_t i = 0; i < inherited; ++i) {
            if (!overridden(environ[i])) {
                envp[env_count++] = environ[i];
            }
        }
        envp[env_count++] = data;
        envp[env_count++] = client;
        envp[env_count++] = installed;
        envp[env_count++] = app;
        envp[env_count++] = gid;
        envp[env_count] = NULL;
        argv[argc++] = script;
        argv[argc++] = "waitforexitandrun";
        argv[argc++] = (char *)executable;
        for (int i = 0; i < extra_count; ++i) {
            argv[argc++] = extra[i];
        }
        argv[argc] = NULL;
        launch_file = script;
        int started = spawn_fullscreen(launch_file, argv, envp, install);
        free(data);
        free(client);
        free(installed);
        free(app);
        free(gid);
        free(envp);
        for (int i = 0; i < extra_count; ++i) {
            free(extra[i]);
        }
        if (started != 0) {
            fprintf(stderr, "launch: Proton failed to start\n");
            return -1;
        }
        remember_launch(appid, executable, g_last_pid);
        fprintf(stderr, "launch: proton %s %s\n", proton, executable);
        return 0;
    }
    argv[argc++] = (char *)executable;
    for (int i = 0; i < extra_count; ++i) {
        argv[argc++] = extra[i];
    }
    argv[argc] = NULL;
    if (spawn_fullscreen(executable, argv, NULL, install) != 0) {
        fprintf(stderr, "launch: could not start %s\n", executable);
        for (int i = 0; i < extra_count; ++i) {
            free(extra[i]);
        }
        return -1;
    }
    for (int i = 0; i < extra_count; ++i) {
        free(extra[i]);
    }
    remember_launch(appid, executable, g_last_pid);
    fprintf(stderr, "launch: %s\n", executable);
    return 0;
fail:
    for (int i = 0; i < extra_count; ++i) {
        free(extra[i]);
    }
    return -1;
}
