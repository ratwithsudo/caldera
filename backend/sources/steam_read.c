#include "sources/steam_read.h"

#include <sqlite3.h>

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

enum { kMaxGames = 1024 };

struct game {
    long long appid;
    char name[512];
    char poster_src[PATH_MAX];
    char banner_src[PATH_MAX];
    char logo_src[PATH_MAX];
    char studio_src[PATH_MAX];
    char poster[PATH_MAX];
    char banner[PATH_MAX];
    char logo[PATH_MAX];
    char studio[PATH_MAX];
};

static char g_db_path[PATH_MAX];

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

static int library_root(char *out, size_t out_len) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    if (xdg != NULL && xdg[0] != '\0') {
        snprintf(out, out_len, "%s/caldera/library", xdg);
        return 0;
    }
    if (home != NULL && home[0] != '\0') {
        snprintf(out, out_len, "%s/.config/caldera/library", home);
        return 0;
    }
    return -1;
}

static char *read_all(const char *path, size_t *out_len) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        return NULL;
    }
    rewind(file);
    char *text = malloc((size_t)size + 1);
    if (text == NULL) {
        fclose(file);
        return NULL;
    }
    size_t n = fread(text, 1, (size_t)size, file);
    text[n] = '\0';
    fclose(file);
    if (out_len != NULL) {
        *out_len = n;
    }
    return text;
}

static char *parse_quoted(char *cursor, char *out, size_t out_len) {
    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\n' || *cursor == '\r') {
        ++cursor;
    }
    if (*cursor != '"') {
        return NULL;
    }
    ++cursor;
    size_t n = 0;
    while (*cursor != '\0' && *cursor != '"') {
        if (n + 1 < out_len) {
            out[n++] = *cursor;
        }
        ++cursor;
    }
    out[n] = '\0';
    if (*cursor == '"') {
        ++cursor;
    }
    return cursor;
}

static int steam_root(char *out, size_t out_len) {
    const char *home = getenv("HOME");
    if (home == NULL || home[0] == '\0') {
        return -1;
    }
    const char *tails[] = {
        ".steam/steam",
        ".steam/root",
        ".local/share/Steam",
    };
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

static int is_runtime(const char *name) {
    return strncmp(name, "Proton", 6) == 0 || strncmp(name, "Steam Linux Runtime", 19) == 0 ||
           strcmp(name, "Steamworks Common Redistributables") == 0 ||
           strcmp(name, "Legacy Steam Runtime") == 0;
}

static int already_have(const struct game *games, size_t count, long long appid) {
    for (size_t i = 0; i < count; ++i) {
        if (games[i].appid == appid) {
            return 1;
        }
    }
    return 0;
}

static const char *poster_names[] = {
    "library_600x900.jpg",
    "library_600x900_2x.jpg",
    "library_capsule.jpg",
    "library_header.jpg",
    "header.jpg",
    NULL,
};

static const char *banner_names[] = {
    "library_hero.jpg",
    "library_hero_blur.jpg",
    "library_header.jpg",
    "header.jpg",
    NULL,
};

static const char *logo_names[] = {
    "logo.png",
    "logo.jpg",
    NULL,
};

static int name_rank(const char *filename, const char *const *names) {
    for (int i = 0; names[i] != NULL; ++i) {
        if (strcmp(filename, names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static void keep_best(char *slot, size_t slot_len, int *rank, const char *path, const char *const *names) {
    const char *base = strrchr(path, '/');
    base = base == NULL ? path : base + 1;
    int found = name_rank(base, names);
    if (found >= 0 && (*rank < 0 || found < *rank)) {
        *rank = found;
        snprintf(slot, slot_len, "%s", path);
    }
}

static void walk_art(const char *dir, struct game *game, int *poster_rank, int *banner_rank, int *logo_rank) {
    DIR *folder = opendir(dir);
    if (folder == NULL) {
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        char child[PATH_MAX];
        snprintf(child, sizeof child, "%s/%s", dir, entry->d_name);
        int is_dir = entry->d_type == DT_DIR;
        if (entry->d_type == DT_UNKNOWN) {
            struct stat info;
            if (stat(child, &info) == 0) {
                is_dir = S_ISDIR(info.st_mode);
            }
        }
        if (is_dir) {
            walk_art(child, game, poster_rank, banner_rank, logo_rank);
            continue;
        }
        keep_best(game->poster_src, sizeof game->poster_src, poster_rank, child, poster_names);
        keep_best(game->banner_src, sizeof game->banner_src, banner_rank, child, banner_names);
        keep_best(game->logo_src, sizeof game->logo_src, logo_rank, child, logo_names);
    }
    closedir(folder);
}

static void use_if_present(char *slot, size_t slot_len, int *rank, int candidate_rank, const char *path) {
    if (*rank >= 0 && *rank <= candidate_rank) {
        return;
    }
    if (access(path, R_OK) != 0) {
        return;
    }
    *rank = candidate_rank;
    snprintf(slot, slot_len, "%s", path);
}

static void search_grid(const char *steam, struct game *game, int *poster_rank, int *banner_rank, int *logo_rank) {
    char userdata[PATH_MAX];
    snprintf(userdata, sizeof userdata, "%s/userdata", steam);
    DIR *folder = opendir(userdata);
    if (folder == NULL) {
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        char grid[PATH_MAX];
        snprintf(grid, sizeof grid, "%s/%s/config/grid", userdata, entry->d_name);
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%s/%lldp.jpg", grid, game->appid);
        use_if_present(game->poster_src, sizeof game->poster_src, poster_rank, 0, path);
        snprintf(path, sizeof path, "%s/%lldp.png", grid, game->appid);
        use_if_present(game->poster_src, sizeof game->poster_src, poster_rank, 0, path);
        snprintf(path, sizeof path, "%s/%lld_hero.jpg", grid, game->appid);
        use_if_present(game->banner_src, sizeof game->banner_src, banner_rank, 0, path);
        snprintf(path, sizeof path, "%s/%lld_logo.png", grid, game->appid);
        use_if_present(game->logo_src, sizeof game->logo_src, logo_rank, 0, path);
    }
    closedir(folder);
}

static int copy_file(const char *src, const char *dest) {
    struct stat src_info;
    struct stat dest_info;
    if (stat(src, &src_info) != 0) {
        return -1;
    }
    if (stat(dest, &dest_info) == 0 && dest_info.st_size == src_info.st_size &&
        dest_info.st_mtime >= src_info.st_mtime) {
        return 0;
    }
    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        return -1;
    }
    FILE *out = fopen(dest, "wb");
    if (out == NULL) {
        fclose(in);
        return -1;
    }
    char buffer[1 << 16];
    size_t n;
    int failed = 0;
    while ((n = fread(buffer, 1, sizeof buffer, in)) > 0) {
        if (fwrite(buffer, 1, n, out) != n) {
            failed = 1;
            break;
        }
    }
    if (ferror(in)) {
        failed = 1;
    }
    fclose(in);
    if (fclose(out) != 0) {
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int curl_request(const char *url, const char *method, const char *const *headers, const char *body_path, const char *dest) {
    char data_arg[PATH_MAX + 2];
    char *argv[32];
    int argc = 0;
    argv[argc++] = "curl";
    argv[argc++] = "-fsSL";
    argv[argc++] = "--max-time";
    argv[argc++] = "30";
    if (method != NULL) {
        argv[argc++] = "-X";
        argv[argc++] = (char *)method;
    }
    if (headers != NULL) {
        for (int i = 0; headers[i] != NULL && argc + 3 < 32; ++i) {
            argv[argc++] = "-H";
            argv[argc++] = (char *)headers[i];
        }
    }
    if (body_path != NULL) {
        snprintf(data_arg, sizeof data_arg, "@%s", body_path);
        argv[argc++] = "--data-binary";
        argv[argc++] = data_arg;
    }
    argv[argc++] = "-o";
    argv[argc++] = (char *)dest;
    argv[argc++] = (char *)url;
    argv[argc] = NULL;

    pid_t pid = 0;
    if (posix_spawnp(&pid, "curl", NULL, NULL, argv, environ) != 0) {
        return -1;
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return -1;
    }
    return 0;
}

static const char *kEnvFile = "/home/bark/CODESPACE/caldera/.env";

static int env_value(const char *path, const char *name, char *out, size_t out_len) {
    char *text = read_all(path, NULL);
    if (text == NULL) {
        return -1;
    }
    const size_t name_len = strlen(name);
    char *line = text;
    int found = -1;
    while (*line != '\0') {
        char *next = strchr(line, '\n');
        if (next != NULL) {
            *next = '\0';
        }
        char *cursor = line;
        while (*cursor == ' ' || *cursor == '\t') {
            ++cursor;
        }
        if (*cursor != '#' && strncmp(cursor, name, name_len) == 0) {
            cursor += name_len;
            while (*cursor == ' ' || *cursor == '\t') {
                ++cursor;
            }
            if (*cursor == '=') {
                ++cursor;
                while (*cursor == ' ' || *cursor == '\t') {
                    ++cursor;
                }
                if (*cursor == '"' || *cursor == '\'') {
                    char quote = *cursor;
                    ++cursor;
                    char *end = strchr(cursor, quote);
                    if (end != NULL) {
                        *end = '\0';
                    }
                }
                snprintf(out, out_len, "%s", cursor);
                found = 0;
            }
        }
        if (next == NULL) {
            break;
        }
        line = next + 1;
    }
    free(text);
    return found;
}

static int load_secret(const char *name, char *out, size_t out_len) {
    const char *env = getenv(name);
    if (env != NULL && env[0] != '\0') {
        snprintf(out, out_len, "%s", env);
    } else if (env_value(kEnvFile, name, out, out_len) != 0) {
        return -1;
    }
    size_t n = strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' ' || out[n - 1] == '\t')) {
        out[--n] = '\0';
    }
    return out[0] == '\0' ? -1 : 0;
}

static void pause_briefly(void) {
    struct timespec delay = {0, 250000000L};
    nanosleep(&delay, NULL);
}

static const char *skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
        ++p;
    }
    return p;
}

static const char *close_string(const char *open_quote, const char *end) {
    for (const char *p = open_quote + 1; p < end; ++p) {
        if (*p == '\\' && p + 1 < end) {
            ++p;
            continue;
        }
        if (*p == '"') {
            return p;
        }
    }
    return end;
}

static const char *matching_brace(const char *start, char open, char close) {
    int depth = 0;
    int in_string = 0;
    for (const char *p = start; *p != '\0'; ++p) {
        if (in_string) {
            if (*p == '\\' && p[1] != '\0') {
                ++p;
                continue;
            }
            if (*p == '"') {
                in_string = 0;
            }
            continue;
        }
        if (*p == '"') {
            in_string = 1;
            continue;
        }
        if (*p == open) {
            ++depth;
        } else if (*p == close) {
            --depth;
            if (depth == 0) {
                return p;
            }
        }
    }
    return NULL;
}

static const char *depth1_value(const char *object, const char *end, const char *key) {
    int depth = 0;
    size_t key_len = strlen(key);
    for (const char *p = object; p < end; ++p) {
        if (*p == '"') {
            const char *closed = close_string(p, end);
            if (depth == 1 && (size_t)(closed - (p + 1)) == key_len && memcmp(p + 1, key, key_len) == 0) {
                const char *value = skip_ws(closed + 1);
                if (*value == ':') {
                    return skip_ws(value + 1);
                }
            }
            p = closed;
            continue;
        }
        if (*p == '{' || *p == '[') {
            ++depth;
        } else if (*p == '}' || *p == ']') {
            --depth;
        }
    }
    return NULL;
}

static int json_string_at(const char *value, const char *end, char *out, size_t out_len) {
    if (value == NULL || value >= end || *value != '"') {
        return -1;
    }
    const char *cursor = value;
    const char *closed = close_string(cursor, end);
    if (closed >= end || *closed != '"') {
        return -1;
    }
    size_t n = 0;
    for (const char *p = cursor + 1; p < closed; ++p) {
        if (*p == '\\' && p + 1 < closed) {
            ++p;
        }
        if (n + 1 >= out_len) {
            return -1;
        }
        out[n++] = *p;
    }
    out[n] = '\0';
    return n > 0 ? 0 : -1;
}

static int json_number_at(const char *value, long long *out) {
    if (value == NULL) {
        return -1;
    }
    char *end = NULL;
    long long parsed = strtoll(value, &end, 10);
    if (end == value) {
        return -1;
    }
    *out = parsed;
    return 0;
}

static int image_id_ok(const char *image_id) {
    size_t n = strlen(image_id);
    if (n == 0 || n > 60) {
        return 0;
    }
    for (size_t i = 0; i < n; ++i) {
        char c = image_id[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

enum { kMaxLogos = 32, kMaxShots = 16 };

struct igdb_logo {
    char image_id[64];
    int width;
    int height;
};

struct igdb_shot {
    char image_id[64];
    int width;
    int height;
};

struct igdb_pick {
    long long igdb_id;
    char cover[64];
    char studio[64];
    struct igdb_shot shots[kMaxShots];
    int shot_count;
    struct igdb_logo logos[kMaxLogos];
    int logo_count;
};

extern int caldera_logo_light(const char *path, long long *light, long long *pixels, int *all_white);
extern int caldera_logo_make_white(const char *path);
extern int caldera_image_luma(const char *path, long long *luma);

static const char *next_object(const char **cursor, const char *end, const char **obj_end) {
    const char *p = *cursor;
    while (p < end) {
        if (*p == '{') {
            const char *close = matching_brace(p, '{', '}');
            if (close == NULL || close > end) {
                *cursor = end;
                return NULL;
            }
            *obj_end = close;
            *cursor = close + 1;
            return p;
        }
        ++p;
    }
    *cursor = end;
    return NULL;
}

static int json_is_true(const char *value) {
    return value != NULL && strncmp(value, "true", 4) == 0;
}

static void take_studio(const char *object, const char *end, char *best_id, int *have_developer) {
    if (*have_developer) {
        return;
    }
    int developer = json_is_true(depth1_value(object, end, "developer"));
    int publisher = json_is_true(depth1_value(object, end, "publisher"));
    if (!developer && !publisher) {
        return;
    }
    const char *company = depth1_value(object, end, "company");
    if (company == NULL || *company != '{') {
        return;
    }
    const char *company_end = matching_brace(company, '{', '}');
    if (company_end == NULL || company_end > end) {
        return;
    }
    const char *logo = depth1_value(company, company_end, "logo");
    if (logo == NULL || *logo != '{') {
        return;
    }
    const char *logo_end = matching_brace(logo, '{', '}');
    if (logo_end == NULL || logo_end > company_end) {
        return;
    }
    char image_id[64];
    if (json_string_at(depth1_value(logo, logo_end, "image_id"), logo_end, image_id, sizeof image_id) != 0 || !image_id_ok(image_id)) {
        return;
    }
    if (!developer && best_id[0] != '\0') {
        return;
    }
    snprintf(best_id, 64, "%s", image_id);
    *have_developer = developer;
}

static int shot_landscape(int width, int height) {
    return width > 0 && width >= height;
}

static void add_screenshot(struct igdb_shot *shots, int *count, const char *image_id, int width, int height) {
    for (int i = 0; i < *count; ++i) {
        if (strcmp(shots[i].image_id, image_id) == 0) {
            return;
        }
    }
    struct igdb_shot incoming;
    snprintf(incoming.image_id, sizeof incoming.image_id, "%s", image_id);
    incoming.width = width;
    incoming.height = height;
    int incoming_landscape = shot_landscape(width, height);
    int replace = -1;
    if (*count < kMaxShots) {
        replace = *count;
        *count += 1;
    } else if (incoming_landscape) {
        for (int i = 0; i < *count; ++i) {
            if (!shot_landscape(shots[i].width, shots[i].height)) {
                replace = i;
                break;
            }
        }
        if (replace < 0) {
            int narrow = 0;
            for (int i = 1; i < *count; ++i) {
                if (shots[i].width < shots[narrow].width) {
                    narrow = i;
                }
            }
            if (width > shots[narrow].width) {
                replace = narrow;
            }
        }
    }
    if (replace >= 0) {
        shots[replace] = incoming;
    }
}

static void take_screenshot(const char *object, const char *end, struct igdb_shot *shots, int *count) {
    const char *id_value = depth1_value(object, end, "image_id");
    char image_id[64];
    long long width = 0;
    long long height = 0;
    if (json_string_at(id_value, end, image_id, sizeof image_id) != 0 || !image_id_ok(image_id)) {
        return;
    }
    json_number_at(depth1_value(object, end, "width"), &width);
    json_number_at(depth1_value(object, end, "height"), &height);
    add_screenshot(shots, count, image_id, width > 0 ? (int)width : 0, height > 0 ? (int)height : 0);
}

static void read_games_json(const char *json, struct game *games, size_t count, struct igdb_pick *picks) {
    const char *array = strchr(json, '[');
    if (array == NULL) {
        return;
    }
    const char *cursor = array + 1;
    const char *array_end = matching_brace(array, '[', ']');
    if (array_end == NULL) {
        return;
    }
    const char *object;
    const char *object_end;
    while ((object = next_object(&cursor, array_end, &object_end)) != NULL) {
        long long igdb_id = 0;
        if (json_number_at(depth1_value(object, object_end, "id"), &igdb_id) != 0 || igdb_id <= 0) {
            continue;
        }
        char cover[64] = "";
        const char *cover_value = depth1_value(object, object_end, "cover");
        if (cover_value != NULL && *cover_value == '{') {
            const char *cover_end = matching_brace(cover_value, '{', '}');
            if (cover_end != NULL) {
                char image_id[64];
                if (json_string_at(depth1_value(cover_value, cover_end, "image_id"), cover_end, image_id, sizeof image_id) == 0 &&
                    image_id_ok(image_id)) {
                    snprintf(cover, sizeof cover, "%s", image_id);
                }
            }
        }
        struct igdb_shot shots[kMaxShots];
        int shot_count = 0;
        memset(shots, 0, sizeof shots);
        char studio[64] = "";
        int studio_developer = 0;
        const char *company_value = depth1_value(object, object_end, "involved_companies");
        if (company_value != NULL && *company_value == '[') {
            const char *company_end = matching_brace(company_value, '[', ']');
            const char *company_cursor = company_value + 1;
            const char *company_object;
            const char *company_object_end;
            if (company_end != NULL) {
                while ((company_object = next_object(&company_cursor, company_end, &company_object_end)) != NULL) {
                    take_studio(company_object, company_object_end, studio, &studio_developer);
                }
            }
        }
        const char *shot_value = depth1_value(object, object_end, "screenshots");
        if (shot_value != NULL && *shot_value == '[') {
            const char *shot_end = matching_brace(shot_value, '[', ']');
            const char *shot_cursor = shot_value + 1;
            const char *shot_object;
            const char *shot_object_end;
            if (shot_end != NULL) {
                while ((shot_object = next_object(&shot_cursor, shot_end, &shot_object_end)) != NULL) {
                    take_screenshot(shot_object, shot_object_end, shots, &shot_count);
                }
            }
        }
        const char *external_value = depth1_value(object, object_end, "external_games");
        if (external_value == NULL || *external_value != '[') {
            continue;
        }
        const char *external_end = matching_brace(external_value, '[', ']');
        if (external_end == NULL) {
            continue;
        }
        const char *external_cursor = external_value + 1;
        const char *external_object;
        const char *external_object_end;
        while ((external_object = next_object(&external_cursor, external_end, &external_object_end)) != NULL) {
            long long source = 0;
            char uid[64];
            if (json_number_at(depth1_value(external_object, external_object_end, "external_game_source"), &source) != 0 || source != 1) {
                continue;
            }
            if (json_string_at(depth1_value(external_object, external_object_end, "uid"), external_object_end, uid, sizeof uid) != 0) {
                continue;
            }
            char *uid_end = NULL;
            long long appid = strtoll(uid, &uid_end, 10);
            if (uid_end == uid || *uid_end != '\0') {
                continue;
            }
            for (size_t i = 0; i < count; ++i) {
                if (games[i].appid != appid) {
                    continue;
                }
                if (picks[i].igdb_id != 0 && picks[i].cover[0] != '\0') {
                    break;
                }
                picks[i].igdb_id = igdb_id;
                if (cover[0] != '\0') {
                    snprintf(picks[i].cover, sizeof picks[i].cover, "%s", cover);
                }
                if (shot_count > 0) {
                    memcpy(picks[i].shots, shots, sizeof shots);
                    picks[i].shot_count = shot_count;
                }
                if (studio[0] != '\0') {
                    snprintf(picks[i].studio, sizeof picks[i].studio, "%s", studio);
                }
                break;
            }
        }
    }
}

static void read_logos_json(const char *json, struct igdb_pick *picks, size_t count) {
    const char *array = strchr(json, '[');
    if (array == NULL) {
        return;
    }
    const char *array_end = matching_brace(array, '[', ']');
    if (array_end == NULL) {
        return;
    }
    const char *cursor = array + 1;
    const char *object;
    const char *object_end;
    while ((object = next_object(&cursor, array_end, &object_end)) != NULL) {
        long long igdb_id = 0;
        long long width = 0;
        long long height = 0;
        char image_id[64];
        if (json_number_at(depth1_value(object, object_end, "game"), &igdb_id) != 0) {
            continue;
        }
        if (json_string_at(depth1_value(object, object_end, "image_id"), object_end, image_id, sizeof image_id) != 0 || !image_id_ok(image_id)) {
            continue;
        }
        json_number_at(depth1_value(object, object_end, "width"), &width);
        json_number_at(depth1_value(object, object_end, "height"), &height);
        for (size_t i = 0; i < count; ++i) {
            int duplicate = 0;
            if (picks[i].igdb_id != igdb_id || picks[i].logo_count >= kMaxLogos) {
                continue;
            }
            for (int n = 0; n < picks[i].logo_count; ++n) {
                if (strcmp(picks[i].logos[n].image_id, image_id) == 0) {
                    duplicate = 1;
                    break;
                }
            }
            if (duplicate) {
                continue;
            }
            struct igdb_logo *logo = &picks[i].logos[picks[i].logo_count++];
            snprintf(logo->image_id, sizeof logo->image_id, "%s", image_id);
            logo->width = width > 0 ? (int)width : 0;
            logo->height = height > 0 ? (int)height : 0;
        }
    }
}

static int write_text(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return -1;
    }
    size_t len = strlen(text);
    int failed = fwrite(text, 1, len, file) != len;
    if (fclose(file) != 0) {
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int append_encoded(char *out, size_t out_len, size_t *used, const char *value) {
    static const char hex[] = "0123456789ABCDEF";
    for (const unsigned char *p = (const unsigned char *)value; *p != '\0'; ++p) {
        int raw = (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.' || *p == '~';
        size_t need = raw ? 1 : 3;
        if (*used + need >= out_len) {
            return -1;
        }
        if (raw) {
            out[(*used)++] = (char)*p;
        } else {
            out[(*used)++] = '%';
            out[(*used)++] = hex[*p >> 4];
            out[(*used)++] = hex[*p & 15];
        }
    }
    out[*used] = '\0';
    return 0;
}

static int append_raw(char *out, size_t out_len, size_t *used, const char *literal) {
    size_t len = strlen(literal);
    if (*used + len >= out_len) {
        return -1;
    }
    memcpy(out + *used, literal, len);
    *used += len;
    out[*used] = '\0';
    return 0;
}

static int igdb_token(const char *client_id, const char *client_secret, char *token, size_t token_len) {
    char body[2048];
    size_t used = 0;
    body[0] = '\0';
    if (append_raw(body, sizeof body, &used, "client_id=") != 0 || append_encoded(body, sizeof body, &used, client_id) != 0 ||
        append_raw(body, sizeof body, &used, "&client_secret=") != 0 || append_encoded(body, sizeof body, &used, client_secret) != 0 ||
        append_raw(body, sizeof body, &used, "&grant_type=client_credentials") != 0) {
        return -1;
    }

    const char *body_path = "/tmp/caldera-igdb-token-body";
    const char *dest = "/tmp/caldera-igdb-token.json";
    if (write_text(body_path, body) != 0) {
        return -1;
    }
    const char *headers[] = {"Content-Type: application/x-www-form-urlencoded", NULL};
    int status = curl_request("https://id.twitch.tv/oauth2/token", "POST", headers, body_path, dest);
    unlink(body_path);
    if (status != 0) {
        unlink(dest);
        return -1;
    }
    char *json = read_all(dest, NULL);
    unlink(dest);
    if (json == NULL) {
        return -1;
    }
    const char *value = strstr(json, "\"access_token\"");
    int found = -1;
    if (value != NULL) {
        value = strchr(value + 14, '"');
        if (value != NULL) {
            ++value;
            const char *end = strchr(value, '"');
            if (end != NULL && (size_t)(end - value) + 1 < token_len && end > value) {
                memcpy(token, value, (size_t)(end - value));
                token[end - value] = '\0';
                found = 0;
            }
        }
    }
    free(json);
    return found;
}

static int igdb_query(const char *endpoint, const char *client_id, const char *token, const char *body, const char *dest) {
    char client_header[320];
    char auth_header[1600];
    snprintf(client_header, sizeof client_header, "Client-ID: %s", client_id);
    snprintf(auth_header, sizeof auth_header, "Authorization: Bearer %s", token);
    const char *body_path = "/tmp/caldera-igdb-query.txt";
    if (write_text(body_path, body) != 0) {
        return -1;
    }
    const char *headers[] = {client_header, auth_header, "Accept: application/json", NULL};
    int status = curl_request(endpoint, "POST", headers, body_path, dest);
    unlink(body_path);
    return status;
}

static int download_image(const char *image_id, const char *ext, const char *size, long long appid, const char *slot, char *dest, size_t dest_len);

static void choose_logo(struct game *game, const struct igdb_pick *pick) {
    __int128 best_score = -1;
    char best_path[PATH_MAX] = "";
    for (int n = 0; n < pick->logo_count; ++n) {
        char slot[16];
        char path[PATH_MAX];
        long long light = 0;
        long long pixels = 0;
        int all_white = 0;
        snprintf(slot, sizeof slot, "logo%d", n);
        if (download_image(pick->logos[n].image_id, "png", "t_1080p", game->appid, slot, path, sizeof path) != 0) {
            continue;
        }
        if (caldera_logo_light(path, &light, &pixels, &all_white) != 0 || pixels <= 0) {
            unlink(path);
            continue;
        }
        long long area = (long long)pick->logos[n].width * pick->logos[n].height;
        if (area <= 0) {
            area = pixels;
        }
        __int128 score = (__int128)light * area / pixels;
        if (all_white) {
            score += ((__int128)1) << 96;
        }
        if (score > best_score) {
            if (best_path[0] != '\0') {
                unlink(best_path);
            }
            best_score = score;
            snprintf(best_path, sizeof best_path, "%s", path);
        } else {
            unlink(path);
        }
    }
    if (best_path[0] != '\0') {
        snprintf(game->logo_src, sizeof game->logo_src, "%s", best_path);
    }
}

static int download_image(const char *image_id, const char *ext, const char *size, long long appid, const char *slot, char *dest, size_t dest_len) {
    char url[320];
    snprintf(url, sizeof url, "https://images.igdb.com/igdb/image/upload/%s/%s.%s", size, image_id, ext);
    snprintf(dest, dest_len, "/tmp/caldera-igdb-%lld-%s.%s", appid, slot, ext);
    if (curl_request(url, NULL, NULL, NULL, dest) != 0) {
        unlink(dest);
        return -1;
    }
    return 0;
}

static void choose_banner(struct game *game, const struct igdb_pick *pick) {
    int best = -1;
    int best_landscape = 0;
    int best_width = -1;
    long long best_luma = 0;
    for (int n = 0; n < pick->shot_count; ++n) {
        char slot[16];
        char path[PATH_MAX];
        long long luma = 0;
        snprintf(slot, sizeof slot, "shot%d", n);
        if (download_image(pick->shots[n].image_id, "jpg", "t_thumb", game->appid, slot, path, sizeof path) != 0) {
            continue;
        }
        int measured = caldera_image_luma(path, &luma);
        unlink(path);
        if (measured != 0) {
            continue;
        }
        int landscape = shot_landscape(pick->shots[n].width, pick->shots[n].height);
        int better = best < 0 || (landscape != best_landscape ? landscape : luma < best_luma || (luma == best_luma && pick->shots[n].width > best_width));
        if (!better) {
            continue;
        }
        best = n;
        best_landscape = landscape;
        best_width = pick->shots[n].width;
        best_luma = luma;
    }
    if (best < 0) {
        return;
    }
    char path[PATH_MAX];
    if (download_image(pick->shots[best].image_id, "jpg", "t_1080p", game->appid, "banner", path, sizeof path) == 0) {
        snprintf(game->banner_src, sizeof game->banner_src, "%s", path);
    }
}

enum { kIgdbChunk = 80 };

static char *games_query(const struct game *games, size_t begin, size_t end) {
    size_t bytes = 512 + (end - begin) * 24;
    char *body = malloc(bytes);
    if (body == NULL) {
        return NULL;
    }
    size_t used = (size_t)snprintf(body, bytes,
        "fields id,cover.image_id,screenshots.image_id,screenshots.width,screenshots.height,external_games.uid,external_games.external_game_source,"
        "involved_companies.developer,involved_companies.publisher,involved_companies.company.logo.image_id;"
        " where external_games.external_game_source = 1 & external_games.uid = (");
    for (size_t i = begin; i < end; ++i) {
        int wrote = snprintf(body + used, bytes - used, "%s\"%lld\"", i == begin ? "" : ",", games[i].appid);
        if (wrote < 0 || (size_t)wrote >= bytes - used) {
            free(body);
            return NULL;
        }
        used += (size_t)wrote;
    }
    if ((size_t)snprintf(body + used, bytes - used, "); limit 500;") >= bytes - used) {
        free(body);
        return NULL;
    }
    return body;
}

static char *logos_query(const struct igdb_pick *picks, size_t count) {
    size_t bytes = 128 + count * 24;
    char *body = malloc(bytes);
    if (body == NULL) {
        return NULL;
    }
    size_t used = (size_t)snprintf(body, bytes, "fields game,image_id,alpha_channel,width,height; where game = (");
    int any = 0;
    for (size_t i = 0; i < count; ++i) {
        if (picks[i].igdb_id == 0) {
            continue;
        }
        int wrote = snprintf(body + used, bytes - used, "%s%lld", any ? "," : "", picks[i].igdb_id);
        if (wrote < 0 || (size_t)wrote >= bytes - used) {
            free(body);
            return NULL;
        }
        used += (size_t)wrote;
        any = 1;
    }
    if (!any || (size_t)snprintf(body + used, bytes - used, "); limit 500;") >= bytes - used) {
        free(body);
        return NULL;
    }
    return body;
}

static void prefer_igdb(const char *client_id, const char *client_secret, struct game *games, size_t count) {
    char token[1024];
    if (igdb_token(client_id, client_secret, token, sizeof token) != 0) {
        fprintf(stderr, "library: IGDB login failed, keeping Steam's cached art\n");
        return;
    }
    struct igdb_pick *picks = calloc(count, sizeof *picks);
    if (picks == NULL) {
        return;
    }
    for (size_t begin = 0; begin < count; begin += kIgdbChunk) {
        size_t end = begin + kIgdbChunk;
        if (end > count) {
            end = count;
        }
        char *body = games_query(games, begin, end);
        if (body == NULL) {
            break;
        }
        const char *dest = "/tmp/caldera-igdb-games.json";
        pause_briefly();
        int status = igdb_query("https://api.igdb.com/v4/games", client_id, token, body, dest);
        free(body);
        if (status != 0) {
            unlink(dest);
            fprintf(stderr, "library: IGDB games query failed, keeping Steam's cached art\n");
            free(picks);
            return;
        }
        char *json = read_all(dest, NULL);
        unlink(dest);
        if (json == NULL) {
            free(picks);
            return;
        }
        if (*skip_ws(json) != '[') {
            fprintf(stderr, "library: IGDB games query failed: %.180s\n", skip_ws(json));
            free(json);
            free(picks);
            return;
        }
        read_games_json(json, games, count, picks);
        free(json);
    }
    char *logo_body = logos_query(picks, count);
    if (logo_body != NULL) {
        const char *dest = "/tmp/caldera-igdb-logos.json";
        pause_briefly();
        if (igdb_query("https://api.igdb.com/v4/logos", client_id, token, logo_body, dest) == 0) {
            char *json = read_all(dest, NULL);
            unlink(dest);
            if (json != NULL) {
                if (*skip_ws(json) == '[') {
                    read_logos_json(json, picks, count);
                } else {
                    fprintf(stderr, "library: IGDB logos query failed: %.180s\n", skip_ws(json));
                }
                free(json);
            }
        } else {
            unlink(dest);
            fprintf(stderr, "library: IGDB logos query failed, keeping Steam logos\n");
        }
        free(logo_body);
    }
    size_t matched = 0;
    size_t studios = 0;
    for (size_t i = 0; i < count; ++i) {
        if (picks[i].igdb_id == 0) {
            continue;
        }
        ++matched;
        char path[PATH_MAX];
        if (picks[i].cover[0] != '\0' && download_image(picks[i].cover, "jpg", "t_1080p", games[i].appid, "poster", path, sizeof path) == 0) {
            snprintf(games[i].poster_src, sizeof games[i].poster_src, "%s", path);
        }
        choose_banner(&games[i], &picks[i]);
        if (picks[i].studio[0] != '\0' && download_image(picks[i].studio, "png", "t_1080p", games[i].appid, "studio", path, sizeof path) == 0) {
            snprintf(games[i].studio_src, sizeof games[i].studio_src, "%s", path);
            ++studios;
        }
        choose_logo(&games[i], &picks[i]);
    }
    fprintf(stderr, "library: IGDB matched %zu of %zu games\n", matched, count);
    fprintf(stderr, "library: IGDB studio logos %zu of %zu games\n", studios, count);
    free(picks);
}

static void store_image(const char *src, const char *dir, long long appid, char *dest, size_t dest_len) {
    dest[0] = '\0';
    if (src[0] == '\0') {
        return;
    }
    const char *dot = strrchr(src, '.');
    const char *ext = dot == NULL ? "" : dot;
    snprintf(dest, dest_len, "%s/%lld%s", dir, appid, ext);
    if (copy_file(src, dest) != 0) {
        dest[0] = '\0';
    }
}

static int read_manifest(const char *path, struct game *game) {
    char *text = read_all(path, NULL);
    if (text == NULL) {
        return -1;
    }
    char appid[64];
    char *appid_at = strstr(text, "\"appid\"");
    char *name_at = strstr(text, "\"name\"");
    if (appid_at == NULL || name_at == NULL || parse_quoted(appid_at + 7, appid, sizeof appid) == NULL ||
        parse_quoted(name_at + 6, game->name, sizeof game->name) == NULL) {
        free(text);
        return -1;
    }
    game->appid = strtoll(appid, NULL, 10);
    free(text);
    if (game->appid <= 0 || game->name[0] == '\0' || is_runtime(game->name)) {
        return -1;
    }
    return 0;
}

static int collect_library(const char *library_path, const char *steam, struct game *games, size_t *count) {
    char apps[PATH_MAX];
    snprintf(apps, sizeof apps, "%s/steamapps", library_path);
    DIR *folder = opendir(apps);
    if (folder == NULL) {
        return 0;
    }
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (strncmp(entry->d_name, "appmanifest_", 12) != 0) {
            continue;
        }
        if (*count >= kMaxGames) {
            break;
        }
        char manifest[PATH_MAX];
        snprintf(manifest, sizeof manifest, "%s/%s", apps, entry->d_name);
        struct game game;
        memset(&game, 0, sizeof game);
        if (read_manifest(manifest, &game) != 0 || already_have(games, *count, game.appid)) {
            continue;
        }
        char cache[PATH_MAX];
        snprintf(cache, sizeof cache, "%s/appcache/librarycache/%lld", steam, game.appid);
        int poster_rank = -1;
        int banner_rank = -1;
        int logo_rank = -1;
        walk_art(cache, &game, &poster_rank, &banner_rank, &logo_rank);
        search_grid(steam, &game, &poster_rank, &banner_rank, &logo_rank);
        games[*count] = game;
        *count += 1;
    }
    closedir(folder);
    return 0;
}

static int write_db(struct game *games, size_t count) {
    sqlite3 *db = NULL;
    if (sqlite3_open(g_db_path, &db) != SQLITE_OK) {
        fprintf(stderr, "library db: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return -1;
    }
    char *error = NULL;
    if (sqlite3_exec(db,
                     "CREATE TABLE IF NOT EXISTS games ("
                     "appid INTEGER PRIMARY KEY,"
                     "name TEXT NOT NULL,"
                     "poster TEXT,"
                     "banner TEXT,"
                     "logo TEXT,"
                     "studio TEXT);",
                     NULL, NULL, &error) != SQLITE_OK) {
        fprintf(stderr, "library db: %s\n", error == NULL ? "create failed" : error);
        sqlite3_free(error);
        sqlite3_close(db);
        return -1;
    }
    sqlite3_free(error);
    error = NULL;
    if (sqlite3_exec(db, "ALTER TABLE games ADD COLUMN studio TEXT", NULL, NULL, &error) != SQLITE_OK) {
        int duplicate = error != NULL && strstr(error, "duplicate column") != NULL;
        sqlite3_free(error);
        if (!duplicate) {
            fprintf(stderr, "library db: could not add studio\n");
            sqlite3_close(db);
            return -1;
        }
    }
    sqlite3_exec(db, "BEGIN", NULL, NULL, NULL);
    sqlite3_exec(db, "DELETE FROM games", NULL, NULL, NULL);
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT INTO games(appid, name, poster, banner, logo, studio) VALUES(?,?,?,?,?,?)";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "library db: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        sqlite3_reset(stmt);
        sqlite3_clear_bindings(stmt);
        sqlite3_bind_int64(stmt, 1, games[i].appid);
        sqlite3_bind_text(stmt, 2, games[i].name, -1, SQLITE_TRANSIENT);
        if (games[i].poster[0] != '\0') {
            sqlite3_bind_text(stmt, 3, games[i].poster, -1, SQLITE_TRANSIENT);
        }
        if (games[i].banner[0] != '\0') {
            sqlite3_bind_text(stmt, 4, games[i].banner, -1, SQLITE_TRANSIENT);
        }
        if (games[i].logo[0] != '\0') {
            sqlite3_bind_text(stmt, 5, games[i].logo, -1, SQLITE_TRANSIENT);
        }
        if (games[i].studio[0] != '\0') {
            sqlite3_bind_text(stmt, 6, games[i].studio, -1, SQLITE_TRANSIENT);
        }
        if (sqlite3_step(stmt) != SQLITE_DONE) {
            fprintf(stderr, "library db: %s\n", sqlite3_errmsg(db));
            sqlite3_finalize(stmt);
            sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
            sqlite3_close(db);
            return -1;
        }
    }
    sqlite3_finalize(stmt);
    sqlite3_exec(db, "COMMIT", NULL, NULL, NULL);
    sqlite3_close(db);
    return 0;
}

const char *caldera_library_db_path(void) {
    return g_db_path;
}

int caldera_steam_sync(void) {
    char root[PATH_MAX];
    if (library_root(root, sizeof root) != 0) {
        fprintf(stderr, "library: no home directory\n");
        return -1;
    }
    char posters[PATH_MAX];
    char banners[PATH_MAX];
    char logos[PATH_MAX];
    char studios[PATH_MAX];
    snprintf(posters, sizeof posters, "%s/images/posters", root);
    snprintf(banners, sizeof banners, "%s/images/banners", root);
    snprintf(logos, sizeof logos, "%s/images/logo", root);
    snprintf(studios, sizeof studios, "%s/images/studio", root);
    snprintf(g_db_path, sizeof g_db_path, "%s/library.db", root);
    if (mkdir_p(posters) != 0 || mkdir_p(banners) != 0 || mkdir_p(logos) != 0 || mkdir_p(studios) != 0) {
        fprintf(stderr, "library: could not create %s\n", root);
        return -1;
    }

    char steam[PATH_MAX];
    if (steam_root(steam, sizeof steam) != 0) {
        fprintf(stderr, "library: Steam is not installed\n");
        return -1;
    }
    char folders_vdf[PATH_MAX];
    snprintf(folders_vdf, sizeof folders_vdf, "%s/steamapps/libraryfolders.vdf", steam);
    char *folders = read_all(folders_vdf, NULL);
    if (folders == NULL) {
        fprintf(stderr, "library: could not read %s\n", folders_vdf);
        return -1;
    }

    struct game *games = calloc(kMaxGames, sizeof *games);
    if (games == NULL) {
        free(folders);
        return -1;
    }
    size_t count = 0;
    char *cursor = folders;
    while ((cursor = strstr(cursor, "\"path\"")) != NULL) {
        char library_path[PATH_MAX];
        cursor = parse_quoted(cursor + 6, library_path, sizeof library_path);
        if (cursor == NULL) {
            break;
        }
        collect_library(library_path, steam, games, &count);
    }
    free(folders);

    char client_id[256];
    char client_secret[256];
    int have_igdb = load_secret("IGDB_CLIENT_ID", client_id, sizeof client_id) == 0 &&
                    load_secret("IGDB_CLIENT_SECRET", client_secret, sizeof client_secret) == 0;
    if (!have_igdb) {
        fprintf(stderr, "library: no IGDB client id or secret in .env, keeping Steam's cached art\n");
    } else if (count > 0) {
        prefer_igdb(client_id, client_secret, games, count);
    }
    for (size_t i = 0; i < count; ++i) {
        store_image(games[i].poster_src, posters, games[i].appid, games[i].poster, sizeof games[i].poster);
        store_image(games[i].banner_src, banners, games[i].appid, games[i].banner, sizeof games[i].banner);
        store_image(games[i].logo_src, logos, games[i].appid, games[i].logo, sizeof games[i].logo);
        store_image(games[i].studio_src, studios, games[i].appid, games[i].studio, sizeof games[i].studio);
        if (games[i].logo[0] != '\0') {
            caldera_logo_make_white(games[i].logo);
        }
        if (games[i].studio[0] != '\0') {
            caldera_logo_make_white(games[i].studio);
        }
        if (strncmp(games[i].poster_src, "/tmp/caldera-igdb-", 18) == 0) {
            unlink(games[i].poster_src);
        }
        if (strncmp(games[i].banner_src, "/tmp/caldera-igdb-", 18) == 0) {
            unlink(games[i].banner_src);
        }
        if (strncmp(games[i].logo_src, "/tmp/caldera-igdb-", 18) == 0) {
            unlink(games[i].logo_src);
        }
        if (strncmp(games[i].studio_src, "/tmp/caldera-igdb-", 18) == 0) {
            unlink(games[i].studio_src);
        }
    }
    int status = write_db(games, count);
    free(games);
    return status;
}
