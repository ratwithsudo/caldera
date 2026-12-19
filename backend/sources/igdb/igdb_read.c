#include "sources/igdb/igdb_read.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include "win_posix.h"
#else
#include <dirent.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#ifdef _MSC_VER
typedef long double caldera_score;
#else
typedef __int128 caldera_score;
#endif

static const char *tmp_root(void) {
#ifdef _WIN32
    return caldera_tmp_dir();
#else
    return "/tmp";
#endif
}

static int tmp_join(char *out, size_t out_len, const char *leaf) {
    int wrote = snprintf(out, out_len, "%s/%s", tmp_root(), leaf);
    return wrote > 0 && (size_t)wrote < out_len ? 0 : -1;
}

static int is_igdb_tmp(const char *path) {
    char prefix[PATH_MAX];
    size_t length;
    if (path == NULL || tmp_join(prefix, sizeof prefix, "caldera-igdb-") != 0) {
        return 0;
    }
    length = strlen(prefix);
    return strncmp(path, prefix, length) == 0;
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
#ifdef _WIN32
    if (posix_spawnp(&pid, "curl", NULL, NULL, argv, NULL) != 0) {
#else
    if (posix_spawnp(&pid, "curl", NULL, NULL, argv, environ) != 0) {
#endif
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

static int settings_secret(const char *name, char *out, size_t out_len) {
    const char *key = NULL;
    if (strcmp(name, "IGDB_CLIENT_ID") == 0) {
        key = "clientId";
    } else if (strcmp(name, "IGDB_CLIENT_SECRET") == 0) {
        key = "clientSecret";
    } else {
        return -1;
    }

    char path[PATH_MAX];
    const char *xdg = getenv("XDG_CONFIG_HOME");
#ifdef _WIN32
    const char *home = caldera_home_dir();
    const char *appdata = getenv("APPDATA");
#else
    const char *home = getenv("HOME");
#endif
    if (xdg != NULL && xdg[0] != '\0') {
        snprintf(path, sizeof path, "%s/caldera/settings.json", xdg);
    } else if (home != NULL && home[0] != '\0') {
        snprintf(path, sizeof path, "%s/.config/caldera/settings.json", home);
#ifdef _WIN32
    } else if (appdata != NULL && appdata[0] != '\0') {
        snprintf(path, sizeof path, "%s/caldera/settings.json", appdata);
#endif
    } else {
        return -1;
    }

    char *text = read_all(path, NULL);
    if (text == NULL) {
        return -1;
    }
    const char *igdb = strstr(text, "\"igdb\"");
    if (igdb == NULL) {
        free(text);
        return -1;
    }
    char needle[32];
    snprintf(needle, sizeof needle, "\"%s\"", key);
    const char *found = strstr(igdb, needle);
    if (found == NULL) {
        free(text);
        return -1;
    }
    const char *colon = strchr(found + strlen(needle), ':');
    if (colon == NULL) {
        free(text);
        return -1;
    }
    const char *cursor = colon + 1;
    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\n' || *cursor == '\r') {
        ++cursor;
    }
    if (*cursor != '"') {
        free(text);
        return -1;
    }
    ++cursor;
    size_t n = 0;
    while (*cursor != '\0' && *cursor != '"' && n + 1 < out_len) {
        if (*cursor == '\\' && cursor[1] != '\0') {
            ++cursor;
        }
        out[n++] = *cursor++;
    }
    out[n] = '\0';
    free(text);
    return out[0] == '\0' ? -1 : 0;
}

static int load_secret(const char *name, char *out, size_t out_len) {
    if (settings_secret(name, out, out_len) == 0) {
        return 0;
    }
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

enum { kMaxLogos = 64, kMaxShots = 24, kMaxArt = 48 };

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
    struct igdb_shot art[kMaxArt];
    int art_count;
    struct igdb_logo logos[kMaxLogos];
    int logo_count;
};

extern int caldera_logo_light(const char *path, long long *light, long long *pixels);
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

static void add_art(struct igdb_shot *art, int *count, const char *image_id, int width, int height) {
    if (*count >= kMaxArt) {
        return;
    }
    for (int i = 0; i < *count; ++i) {
        if (strcmp(art[i].image_id, image_id) == 0) {
            return;
        }
    }
    snprintf(art[*count].image_id, sizeof art[*count].image_id, "%s", image_id);
    art[*count].width = width;
    art[*count].height = height;
    *count += 1;
}

static void take_art(const char *object, const char *end, struct igdb_shot *art, int *count) {
    char image_id[64];
    long long width = 0;
    long long height = 0;
    if (json_string_at(depth1_value(object, end, "image_id"), end, image_id, sizeof image_id) != 0 || !image_id_ok(image_id)) {
        return;
    }
    json_number_at(depth1_value(object, end, "width"), &width);
    json_number_at(depth1_value(object, end, "height"), &height);
    add_art(art, count, image_id, width > 0 ? (int)width : 0, height > 0 ? (int)height : 0);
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
        struct igdb_shot art[kMaxArt];
        int art_count = 0;
        memset(art, 0, sizeof art);
        const char *art_value = depth1_value(object, object_end, "artworks");
        if (art_value != NULL && *art_value == '[') {
            const char *art_end = matching_brace(art_value, '[', ']');
            const char *art_cursor = art_value + 1;
            const char *art_object;
            const char *art_object_end;
            if (art_end != NULL) {
                while ((art_object = next_object(&art_cursor, art_end, &art_object_end)) != NULL) {
                    take_art(art_object, art_object_end, art, &art_count);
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
                if (art_count > 0) {
                    memcpy(picks[i].art, art, sizeof art);
                    picks[i].art_count = art_count;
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

    char body_path[PATH_MAX];
    char dest[PATH_MAX];
    if (tmp_join(body_path, sizeof body_path, "caldera-igdb-token-body") != 0 ||
        tmp_join(dest, sizeof dest, "caldera-igdb-token.json") != 0) {
        return -1;
    }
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
    char body_path[PATH_MAX];
    if (tmp_join(body_path, sizeof body_path, "caldera-igdb-query.txt") != 0) {
        return -1;
    }
    if (write_text(body_path, body) != 0) {
        return -1;
    }
    const char *headers[] = {client_header, auth_header, "Accept: application/json", NULL};
    int status = curl_request(endpoint, "POST", headers, body_path, dest);
    unlink(body_path);
    return status;
}

static int download_image(const char *image_id, const char *ext, const char *size, long long appid, const char *slot, char *dest, size_t dest_len);
static int mkdir_p(char *path);
static int file_nonempty(const char *path);
static int copy_path(const char *src, const char *dest);

static void choice_path(const char *backgrounds_root, const char *kind, long long appid, const char *image_id, const char *ext, char *dest, size_t dest_len) {
    const char *slash = backgrounds_root == NULL ? NULL : strrchr(backgrounds_root, '/');
    const char *win_slash = backgrounds_root == NULL ? NULL : strrchr(backgrounds_root, '\\');
    if (win_slash != NULL && (slash == NULL || win_slash > slash)) {
        slash = win_slash;
    }
    dest[0] = '\0';
    if (slash == NULL || image_id == NULL || image_id[0] == '\0') {
        return;
    }
    snprintf(dest, dest_len, "%.*s/%s/choices/%lld/%s.%s", (int)(slash - backgrounds_root), backgrounds_root, kind, appid, image_id, ext);
}

static void keep_choice(const char *backgrounds_root, const char *kind, long long appid, const char *image_id, const char *ext, const char *src) {
    char dest[PATH_MAX];
    char dir[PATH_MAX];
    char *slash;
    if (src == NULL || src[0] == '\0' || !file_nonempty(src)) {
        return;
    }
    choice_path(backgrounds_root, kind, appid, image_id, ext, dest, sizeof dest);
    if (dest[0] == '\0' || file_nonempty(dest)) {
        return;
    }
    snprintf(dir, sizeof dir, "%s", dest);
    slash = strrchr(dir, '/');
    {
        char *win_slash = strrchr(dir, '\\');
        if (win_slash != NULL && (slash == NULL || win_slash > slash)) {
            slash = win_slash;
        }
    }
    if (slash == NULL) {
        return;
    }
    *slash = '\0';
    if (mkdir_p(dir) != 0 || copy_path(src, dest) != 0) {
        return;
    }
}

static void choose_logo(struct game *game, const struct igdb_pick *pick, const char *backgrounds_root) {
    caldera_score best_score = -1;
    char best_path[PATH_MAX] = "";
    for (int n = 0; n < pick->logo_count; ++n) {
        char slot[16];
        char path[PATH_MAX];
        long long light = 0;
        long long pixels = 0;
        snprintf(slot, sizeof slot, "logo%d", n);
        if (download_image(pick->logos[n].image_id, "png", "t_1080p", game->appid, slot, path, sizeof path) != 0) {
            continue;
        }
        keep_choice(backgrounds_root, "logo", game->appid, pick->logos[n].image_id, "png", path);
        if (caldera_logo_light(path, &light, &pixels) != 0 || pixels <= 0) {
            unlink(path);
            continue;
        }
        long long area = (long long)pick->logos[n].width * pick->logos[n].height;
        if (area <= 0) {
            area = pixels;
        }
        caldera_score score = (caldera_score)light * area / pixels;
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
    snprintf(dest, dest_len, "%s/caldera-igdb-%lld-%s.%s", tmp_root(), appid, slot, ext);
    if (curl_request(url, NULL, NULL, NULL, dest) != 0) {
        unlink(dest);
        return -1;
    }
    return 0;
}

static int mkdir_p(char *path) {
    char *slash = path;
#ifdef _WIN32
    if (path[0] != '\0' && path[1] == ':') {
        slash = path + 2;
    }
#endif
    if (*slash == '/' || *slash == '\\') {
        ++slash;
    }
    for (; *slash != '\0'; ++slash) {
        if (*slash != '/' && *slash != '\\') {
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

static int file_nonempty(const char *path) {
    struct stat info;
    return stat(path, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0;
}

static int copy_path(const char *src, const char *dest) {
    char part[PATH_MAX];
    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        return -1;
    }
    if (snprintf(part, sizeof part, "%s.part", dest) >= (int)sizeof part) {
        fclose(in);
        return -1;
    }
    FILE *out = fopen(part, "wb");
    if (out == NULL) {
        fclose(in);
        return -1;
    }
    char buffer[1 << 16];
    size_t n = 0;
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
#ifdef _WIN32
    if (!failed) {
        unlink(dest);
    }
#endif
    if (failed || rename(part, dest) != 0) {
        unlink(part);
        return -1;
    }
    return 0;
}

static int keep_shot(const struct igdb_shot *shot, int only_landscape) {
    if (!only_landscape) {
        return 1;
    }
    return shot_landscape(shot->width, shot->height);
}

static void prune_backgrounds(const char *dir, const struct igdb_pick *pick, int only_landscape) {
    DIR *folder = opendir(dir);
    if (folder == NULL) {
        return;
    }
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (strncmp(entry->d_name, "user-", 5) == 0) {
            continue;
        }
        size_t len = strlen(entry->d_name);
        if (len < 5 || strcmp(entry->d_name + len - 4, ".jpg") != 0 || len - 4 >= 64) {
            continue;
        }
        char image_id[64];
        memcpy(image_id, entry->d_name, len - 4);
        image_id[len - 4] = '\0';
        int keep = 0;
        for (int n = 0; n < pick->shot_count; ++n) {
            if (!keep_shot(&pick->shots[n], only_landscape)) {
                continue;
            }
            if (strcmp(pick->shots[n].image_id, image_id) == 0) {
                keep = 1;
                break;
            }
        }
        if (!keep) {
            char path[PATH_MAX];
            if (snprintf(path, sizeof path, "%s/%s", dir, entry->d_name) > 0) {
                unlink(path);
            }
        }
    }
    closedir(folder);
}

static int store_backgrounds(struct game *game, const struct igdb_pick *pick, const char *backgrounds_root, int best, int only_landscape) {
    char dir[PATH_MAX];
    int dir_wrote = snprintf(dir, sizeof dir, "%s/%lld", backgrounds_root, game->appid);
    if (dir_wrote <= 0 || (size_t)dir_wrote >= sizeof dir) {
        return 0;
    }
    char mutable_dir[PATH_MAX];
    snprintf(mutable_dir, sizeof mutable_dir, "%s", dir);
    if (mkdir_p(mutable_dir) != 0) {
        return 0;
    }
    char chosen[PATH_MAX] = "";
    char fallback[PATH_MAX] = "";
    int stored = 0;
    for (int n = 0; n < pick->shot_count; ++n) {
        if (!keep_shot(&pick->shots[n], only_landscape)) {
            continue;
        }
        char dest[PATH_MAX];
        int wrote = snprintf(dest, sizeof dest, "%s/%s.jpg", dir, pick->shots[n].image_id);
        if (wrote <= 0 || (size_t)wrote >= sizeof dest) {
            continue;
        }
        if (!file_nonempty(dest)) {
            char slot[16];
            char temp[PATH_MAX];
            snprintf(slot, sizeof slot, "bg%d", n);
            if (download_image(pick->shots[n].image_id, "jpg", "t_1080p", game->appid, slot, temp, sizeof temp) != 0) {
                continue;
            }
            if (copy_path(temp, dest) != 0) {
                unlink(temp);
                continue;
            }
            unlink(temp);
        }
        if (!file_nonempty(dest)) {
            continue;
        }
        ++stored;
        if (fallback[0] == '\0') {
            snprintf(fallback, sizeof fallback, "%s", dest);
        }
        if (n == best) {
            snprintf(chosen, sizeof chosen, "%s", dest);
        }
    }
    prune_backgrounds(dir, pick, only_landscape);
    if (chosen[0] != '\0') {
        snprintf(game->banner_src, sizeof game->banner_src, "%s", chosen);
    } else if (fallback[0] != '\0') {
        snprintf(game->banner_src, sizeof game->banner_src, "%s", fallback);
    }
    return stored;
}

static int choose_banner(struct game *game, const struct igdb_pick *pick, const char *backgrounds_root) {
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
        return 0;
    }
    if (backgrounds_root != NULL && backgrounds_root[0] != '\0') {
        return store_backgrounds(game, pick, backgrounds_root, best, best_landscape);
    }
    char path[PATH_MAX];
    if (download_image(pick->shots[best].image_id, "jpg", "t_1080p", game->appid, "banner", path, sizeof path) == 0) {
        snprintf(game->banner_src, sizeof game->banner_src, "%s", path);
    }
    return 0;
}

enum { kIgdbChunk = 80 };

static char *games_query(const struct game *games, size_t begin, size_t end) {
    size_t bytes = 512 + (end - begin) * 24;
    char *body = malloc(bytes);
    if (body == NULL) {
        return NULL;
    }
    size_t used = (size_t)snprintf(body, bytes,
        "fields id,cover.image_id,artworks.image_id,artworks.width,artworks.height,screenshots.image_id,screenshots.width,screenshots.height,external_games.uid,external_games.external_game_source,"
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

static void save_posters(struct game *game, const struct igdb_pick *pick, const char *backgrounds_root) {
    if (pick->cover[0] != '\0' && game->poster_src[0] != '\0') {
        keep_choice(backgrounds_root, "posters", game->appid, pick->cover, "jpg", game->poster_src);
    }
    for (int n = 0; n < pick->art_count; ++n) {
        char slot[16];
        char path[PATH_MAX];
        snprintf(slot, sizeof slot, "art%d", n);
        if (download_image(pick->art[n].image_id, "jpg", "t_1080p", game->appid, slot, path, sizeof path) != 0) {
            continue;
        }
        keep_choice(backgrounds_root, "posters", game->appid, pick->art[n].image_id, "jpg", path);
        unlink(path);
    }
}

static char *logos_query(const struct igdb_pick *picks, size_t count, int offset) {
    size_t bytes = 160 + count * 24;
    char *body = malloc(bytes);
    if (body == NULL) {
        return NULL;
    }
    size_t used = (size_t)snprintf(body, bytes, "fields game,image_id,width,height; where game = (");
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
    if (!any || (size_t)snprintf(body + used, bytes - used, "); limit 500; offset %d;", offset) >= bytes - used) {
        free(body);
        return NULL;
    }
    return body;
}

static int json_object_count(const char *json) {
    const char *array = strchr(json, '[');
    const char *array_end;
    const char *cursor;
    const char *object;
    const char *object_end;
    int count = 0;
    if (array == NULL) {
        return 0;
    }
    array_end = matching_brace(array, '[', ']');
    if (array_end == NULL) {
        return 0;
    }
    cursor = array + 1;
    while ((object = next_object(&cursor, array_end, &object_end)) != NULL) {
        ++count;
    }
    return count;
}

static void read_art_json(const char *json, struct igdb_pick *picks, size_t count) {
    const char *array = strchr(json, '[');
    const char *array_end;
    const char *cursor;
    const char *object;
    const char *object_end;
    if (array == NULL) {
        return;
    }
    array_end = matching_brace(array, '[', ']');
    if (array_end == NULL) {
        return;
    }
    cursor = array + 1;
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
            if (picks[i].igdb_id != igdb_id) {
                continue;
            }
            add_art(picks[i].art, &picks[i].art_count, image_id, width > 0 ? (int)width : 0, height > 0 ? (int)height : 0);
        }
    }
}

static void fetch_related(const char *endpoint, struct igdb_pick *picks, size_t count, const char *client_id, const char *token, int posters) {
    char dest[PATH_MAX];
    if (tmp_join(dest, sizeof dest, posters ? "caldera-igdb-art.json" : "caldera-igdb-logos.json") != 0) {
        return;
    }
    for (int offset = 0; offset < 2000; offset += 500) {
        char *body = logos_query(picks, count, offset);
        int seen = 0;
        if (body == NULL) {
            return;
        }
        pause_briefly();
        if (igdb_query(endpoint, client_id, token, body, dest) != 0) {
            unlink(dest);
            free(body);
            fprintf(stderr, "library: IGDB %s query failed\n", posters ? "artwork" : "logo");
            return;
        }
        free(body);
        char *json = read_all(dest, NULL);
        unlink(dest);
        if (json == NULL) {
            return;
        }
        if (*skip_ws(json) == '[') {
            seen = json_object_count(json);
            if (posters) {
                read_art_json(json, picks, count);
            } else {
                read_logos_json(json, picks, count);
            }
        }
        free(json);
        if (seen < 500) {
            return;
        }
    }
}

static void prefer_igdb(const char *client_id, const char *client_secret, struct game *games, size_t count, const char *backgrounds_root) {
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
        char dest[PATH_MAX];
        if (tmp_join(dest, sizeof dest, "caldera-igdb-games.json") != 0) {
            free(body);
            break;
        }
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
    fetch_related("https://api.igdb.com/v4/logos", picks, count, client_id, token, 0);
    fetch_related("https://api.igdb.com/v4/artworks", picks, count, client_id, token, 1);
    fetch_related("https://api.igdb.com/v4/covers", picks, count, client_id, token, 1);
    size_t matched = 0;
    size_t studios = 0;
    size_t backgrounds = 0;
    for (size_t i = 0; i < count; ++i) {
        if (picks[i].igdb_id == 0) {
            continue;
        }
        ++matched;
        char path[PATH_MAX];
        if (picks[i].cover[0] != '\0' && download_image(picks[i].cover, "jpg", "t_1080p", games[i].appid, "poster", path, sizeof path) == 0) {
            snprintf(games[i].poster_src, sizeof games[i].poster_src, "%s", path);
        }
        save_posters(&games[i], &picks[i], backgrounds_root);
        backgrounds += (size_t)choose_banner(&games[i], &picks[i], backgrounds_root);
        if (picks[i].studio[0] != '\0' && download_image(picks[i].studio, "png", "t_1080p", games[i].appid, "studio", path, sizeof path) == 0) {
            snprintf(games[i].studio_src, sizeof games[i].studio_src, "%s", path);
            ++studios;
        }
        choose_logo(&games[i], &picks[i], backgrounds_root);
    }
    fprintf(stderr, "library: IGDB matched %zu of %zu games\n", matched, count);
    fprintf(stderr, "library: IGDB studio logos %zu of %zu games\n", studios, count);
    fprintf(stderr, "library: IGDB backgrounds %zu\n", backgrounds);
    free(picks);
}

static char g_search_token[1024];
static int g_search_token_ready;

static int search_token(const char *client_id, const char *client_secret) {
    if (g_search_token_ready) {
        return 0;
    }
    if (igdb_token(client_id, client_secret, g_search_token, sizeof g_search_token) != 0) {
        return -1;
    }
    g_search_token_ready = 1;
    return 0;
}

static int sanitize_search(const char *query, char *out, size_t out_len) {
    size_t n = 0;
    int word = 0;
    if (query == NULL || out_len == 0) {
        return -1;
    }
    for (const char *p = query; *p != '\0' && n + 1 < out_len; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c == '"' || c == '\\' || c == ';') {
            continue;
        }
        if (c == ' ' || c == '\t') {
            if (!word || n == 0) {
                continue;
            }
            out[n++] = ' ';
            word = 0;
            continue;
        }
        out[n++] = (char)c;
        word = 1;
    }
    while (n > 0 && out[n - 1] == ' ') {
        --n;
    }
    out[n] = '\0';
    return n == 0 ? -1 : 0;
}

static int decode_json_string(const char *value, const char *end, char *out, size_t out_len);

static void take_company_name(const char *object, const char *end, char *best, size_t best_len, int *have_developer) {
    if (*have_developer || best_len == 0) {
        return;
    }
    int developer = json_is_true(depth1_value(object, end, "developer"));
    int publisher = json_is_true(depth1_value(object, end, "publisher"));
    if (!developer && !publisher) {
        return;
    }
    if (!developer && best[0] != '\0') {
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
    char name[128];
    if (decode_json_string(depth1_value(company, company_end, "name"), company_end, name, sizeof name) != 0) {
        return;
    }
    snprintf(best, best_len, "%s", name);
    *have_developer = developer;
}

static int decode_json_string(const char *value, const char *end, char *out, size_t out_len) {
    const char *closed;
    size_t n = 0;
    if (value == NULL || value >= end || *value != '"') {
        return -1;
    }
    closed = close_string(value, end);
    if (closed >= end || *closed != '"') {
        return -1;
    }
    for (const char *p = value + 1; p < closed; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '\\' && p + 1 < closed) {
            ++p;
            if (*p == 'u' && p + 4 < closed) {
                int code = 0;
                for (int i = 1; i <= 4; ++i) {
                    char h = p[i];
                    code <<= 4;
                    if (h >= '0' && h <= '9') {
                        code += h - '0';
                    } else if (h >= 'a' && h <= 'f') {
                        code += h - 'a' + 10;
                    } else if (h >= 'A' && h <= 'F') {
                        code += h - 'A' + 10;
                    } else {
                        return -1;
                    }
                }
                p += 4;
                if (code < 0x80) {
                    c = (unsigned char)code;
                } else if (code < 0x800) {
                    if (n + 2 >= out_len) {
                        return -1;
                    }
                    out[n++] = (char)(0xC0 | (code >> 6));
                    c = (unsigned char)(0x80 | (code & 0x3F));
                } else {
                    if (n + 3 >= out_len) {
                        return -1;
                    }
                    out[n++] = (char)(0xE0 | (code >> 12));
                    out[n++] = (char)(0x80 | ((code >> 6) & 0x3F));
                    c = (unsigned char)(0x80 | (code & 0x3F));
                }
            } else if (*p == 'n') {
                c = '\n';
            } else if (*p == 't') {
                c = '\t';
            } else {
                c = (unsigned char)*p;
            }
        }
        if (n + 1 >= out_len) {
            return -1;
        }
        out[n++] = (char)c;
    }
    out[n] = '\0';
    return n > 0 ? 0 : -1;
}

static int read_search_json(const char *json, struct caldera_igdb_title *out, size_t capacity) {
    const char *cursor = skip_ws(json);
    size_t found = 0;
    if (*cursor != '[') {
        return -1;
    }
    ++cursor;
    while (found < capacity) {
        cursor = skip_ws(cursor);
        if (*cursor == ']' || *cursor == '\0') {
            break;
        }
        if (*cursor != '{') {
            return (int)found;
        }
        const char *end = matching_brace(cursor, '{', '}');
        if (end == NULL) {
            return (int)found;
        }
        char name[sizeof out[0].name];
        long long id = 0;
        long long released = 0;
        json_number_at(depth1_value(cursor, end, "id"), &id);
        if (decode_json_string(depth1_value(cursor, end, "name"), end, name, sizeof name) == 0) {
            memset(&out[found], 0, sizeof out[found]);
            out[found].id = id;
            snprintf(out[found].name, sizeof out[found].name, "%s", name);
            if (json_number_at(depth1_value(cursor, end, "first_release_date"), &released) == 0 && released > 0) {
                time_t stamp = (time_t)released;
                struct tm broken;
#ifdef _WIN32
                if (gmtime_s(&broken, &stamp) == 0) {
#else
                if (gmtime_r(&stamp, &broken) != NULL) {
#endif
                    out[found].year = broken.tm_year + 1900;
                }
            }
            const char *cover_value = depth1_value(cursor, end, "cover");
            if (cover_value != NULL && *cover_value == '{') {
                const char *cover_end = matching_brace(cover_value, '{', '}');
                char image_id[64];
                if (cover_end != NULL &&
                    json_string_at(depth1_value(cover_value, cover_end, "image_id"), cover_end, image_id, sizeof image_id) == 0 &&
                    image_id_ok(image_id)) {
                    snprintf(out[found].cover, sizeof out[found].cover, "%s", image_id);
                }
            }
            const char *company_value = depth1_value(cursor, end, "involved_companies");
            if (company_value != NULL && *company_value == '[') {
                const char *company_end = matching_brace(company_value, '[', ']');
                const char *company_cursor = company_value + 1;
                const char *company_object;
                const char *company_object_end;
                int studio_developer = 0;
                if (company_end != NULL) {
                    while ((company_object = next_object(&company_cursor, company_end, &company_object_end)) != NULL) {
                        take_company_name(company_object, company_object_end, out[found].studio, sizeof out[found].studio, &studio_developer);
                    }
                }
            }
            ++found;
        }
        cursor = skip_ws(end + 1);
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return (int)found;
}

int caldera_igdb_fetch_cover(const char *image_id, char *dest, size_t dest_len) {
    char dir[PATH_MAX];
    char url[320];
    if (image_id == NULL || dest == NULL || dest_len == 0 || !image_id_ok(image_id)) {
        return -1;
    }
    if (tmp_join(dir, sizeof dir, "caldera-igdb-covers") != 0) {
        return -1;
    }
    if (snprintf(dest, dest_len, "%s/%s.jpg", dir, image_id) >= (int)dest_len) {
        return -1;
    }
    if (file_nonempty(dest)) {
        return 0;
    }
    if (mkdir_p(dir) != 0) {
        return -1;
    }
    snprintf(url, sizeof url, "https://images.igdb.com/igdb/image/upload/t_1080p/%s.jpg", image_id);
    if (curl_request(url, NULL, NULL, NULL, dest) != 0 || !file_nonempty(dest)) {
        unlink(dest);
        return -1;
    }
    return 0;
}

int caldera_igdb_search_titles(const char *query, struct caldera_igdb_title *out, size_t capacity) {
    char safe[81];
    char client_id[256];
    char client_secret[256];
    char body[512];
    char dest[PATH_MAX];
    if (tmp_join(dest, sizeof dest, "caldera-igdb-search.json") != 0) {
        return -1;
    }
    int limit;
    if (out == NULL || capacity == 0) {
        return -1;
    }
    if (sanitize_search(query, safe, sizeof safe) != 0) {
        return 0;
    }
    if (load_secret("IGDB_CLIENT_ID", client_id, sizeof client_id) != 0 ||
        load_secret("IGDB_CLIENT_SECRET", client_secret, sizeof client_secret) != 0) {
        fprintf(stderr, "library: IGDB search has no client id or secret\n");
        return -1;
    }
    limit = capacity > 20 ? 20 : (int)capacity;
    if (snprintf(body, sizeof body,
                 "search \"%s\"; fields name,first_release_date,cover.image_id,"
                 "involved_companies.developer,involved_companies.publisher,involved_companies.company.name; limit %d;",
                 safe, limit) >= (int)sizeof body) {
        return -1;
    }
    if (search_token(client_id, client_secret) != 0) {
        fprintf(stderr, "library: IGDB search login failed\n");
        return -1;
    }
    pause_briefly();
    if (igdb_query("https://api.igdb.com/v4/games", client_id, g_search_token, body, dest) != 0) {
        g_search_token_ready = 0;
        unlink(dest);
        if (search_token(client_id, client_secret) != 0 ||
            igdb_query("https://api.igdb.com/v4/games", client_id, g_search_token, body, dest) != 0) {
            unlink(dest);
            fprintf(stderr, "library: IGDB search failed\n");
            return -1;
        }
    }
    char *json = read_all(dest, NULL);
    unlink(dest);
    if (json == NULL) {
        return -1;
    }
    int found = read_search_json(json, out, (size_t)limit);
    if (found < 0) {
        fprintf(stderr, "library: IGDB search failed: %.180s\n", skip_ws(json));
        found = -1;
    }
    free(json);
    return found;
}

void caldera_igdb_fill(struct game *games, size_t count, const char *backgrounds_root) {
    if (games == NULL || count == 0) {
        return;
    }
    char client_id[256];
    char client_secret[256];
    if (load_secret("IGDB_CLIENT_ID", client_id, sizeof client_id) != 0 ||
        load_secret("IGDB_CLIENT_SECRET", client_secret, sizeof client_secret) != 0) {
        fprintf(stderr, "library: no IGDB client id or secret in .env, keeping Steam's cached art\n");
        return;
    }
    prefer_igdb(client_id, client_secret, games, count, backgrounds_root);
}

static int read_one_game(const char *json, struct igdb_pick *pick) {
    const char *array = strchr(json, '[');
    if (array == NULL) {
        return -1;
    }
    const char *array_end = matching_brace(array, '[', ']');
    if (array_end == NULL) {
        return -1;
    }
    const char *cursor = array + 1;
    const char *object;
    const char *object_end;
    while ((object = next_object(&cursor, array_end, &object_end)) != NULL) {
        long long igdb_id = 0;
        if (json_number_at(depth1_value(object, object_end, "id"), &igdb_id) != 0 || igdb_id <= 0) {
            continue;
        }
        pick->igdb_id = igdb_id;
        const char *cover_value = depth1_value(object, object_end, "cover");
        if (cover_value != NULL && *cover_value == '{') {
            const char *cover_end = matching_brace(cover_value, '{', '}');
            if (cover_end != NULL) {
                char image_id[64];
                if (json_string_at(depth1_value(cover_value, cover_end, "image_id"), cover_end, image_id, sizeof image_id) == 0 &&
                    image_id_ok(image_id)) {
                    snprintf(pick->cover, sizeof pick->cover, "%s", image_id);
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
                    take_screenshot(shot_object, shot_object_end, pick->shots, &pick->shot_count);
                }
            }
        }
        const char *art_value = depth1_value(object, object_end, "artworks");
        if (art_value != NULL && *art_value == '[') {
            const char *art_end = matching_brace(art_value, '[', ']');
            const char *art_cursor = art_value + 1;
            const char *art_object;
            const char *art_object_end;
            if (art_end != NULL) {
                while ((art_object = next_object(&art_cursor, art_end, &art_object_end)) != NULL) {
                    take_art(art_object, art_object_end, pick->art, &pick->art_count);
                }
            }
        }
        return 0;
    }
    return -1;
}

static void read_one_logos(const char *json, struct igdb_pick *pick) {
    const char *array = strchr(json, '[');
    if (array == NULL || pick->igdb_id == 0) {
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
        int duplicate = 0;
        if (json_number_at(depth1_value(object, object_end, "game"), &igdb_id) != 0 || igdb_id != pick->igdb_id) {
            continue;
        }
        if (json_string_at(depth1_value(object, object_end, "image_id"), object_end, image_id, sizeof image_id) != 0 || !image_id_ok(image_id)) {
            continue;
        }
        if (pick->logo_count >= kMaxLogos) {
            continue;
        }
        for (int n = 0; n < pick->logo_count; ++n) {
            if (strcmp(pick->logos[n].image_id, image_id) == 0) {
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            continue;
        }
        json_number_at(depth1_value(object, object_end, "width"), &width);
        json_number_at(depth1_value(object, object_end, "height"), &height);
        struct igdb_logo *logo = &pick->logos[pick->logo_count++];
        snprintf(logo->image_id, sizeof logo->image_id, "%s", image_id);
        logo->width = width > 0 ? (int)width : 0;
        logo->height = height > 0 ? (int)height : 0;
    }
}

static pthread_mutex_t g_igdb_net = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_art_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_art_cond = PTHREAD_COND_INITIALIZER;
static long long g_art_id;
static int g_art_gen;
static int g_art_running;
static int g_art_done;
static int g_art_committed;

static int art_stale(int gen, long long igdb_id) {
    int stale;
    pthread_mutex_lock(&g_art_lock);
    stale = gen != g_art_gen || igdb_id != g_art_id || !g_art_running;
    pthread_mutex_unlock(&g_art_lock);
    return stale;
}

static int art_cancelled(void) {
    int cancelled;
    pthread_mutex_lock(&g_art_lock);
    cancelled = !g_art_running;
    pthread_mutex_unlock(&g_art_lock);
    return cancelled;
}

static void art_dir(long long igdb_id, char *dest, size_t dest_len) {
    snprintf(dest, dest_len, "%s/caldera-igdb-art/%lld", tmp_root(), igdb_id);
}

static int download_to(const char *image_id, const char *ext, const char *size, const char *dest) {
    char url[320];
    char dir[PATH_MAX];
    char *slash;
    if (image_id == NULL || image_id[0] == '\0' || dest == NULL || dest[0] == '\0') {
        return -1;
    }
    if (art_cancelled()) {
        return -1;
    }
    if (file_nonempty(dest)) {
        return 0;
    }
    snprintf(dir, sizeof dir, "%s", dest);
    slash = strrchr(dir, '/');
    if (slash == NULL) {
        return -1;
    }
    *slash = '\0';
    if (mkdir_p(dir) != 0) {
        return -1;
    }
    snprintf(url, sizeof url, "https://images.igdb.com/igdb/image/upload/%s/%s.%s", size, image_id, ext);
    char part[PATH_MAX];
    if (snprintf(part, sizeof part, "%s.part", dest) >= (int)sizeof part) {
        return -1;
    }
    pthread_mutex_lock(&g_igdb_net);
    int ok = curl_request(url, NULL, NULL, NULL, part);
    pthread_mutex_unlock(&g_igdb_net);
#ifdef _WIN32
    unlink(dest);
#endif
    if (ok != 0 || !file_nonempty(part) || rename(part, dest) != 0) {
        unlink(part);
        return -1;
    }
    return 0;
}

static int query_json(const char *endpoint, const char *client_id, const char *body, const char *dest, char **json_out) {
    *json_out = NULL;
    if (art_cancelled()) {
        return -1;
    }
    pause_briefly();
    if (art_cancelled()) {
        return -1;
    }
    pthread_mutex_lock(&g_igdb_net);
    int ok = igdb_query(endpoint, client_id, g_search_token, body, dest);
    pthread_mutex_unlock(&g_igdb_net);
    if (ok != 0) {
        unlink(dest);
        return -1;
    }
    *json_out = read_all(dest, NULL);
    unlink(dest);
    return *json_out == NULL ? -1 : 0;
}

static int first_logo(const struct igdb_pick *pick) {
    int best = -1;
    long long best_area = -1;
    for (int n = 0; n < pick->logo_count; ++n) {
        long long area = (long long)pick->logos[n].width * pick->logos[n].height;
        if (best < 0 || area > best_area) {
            best = n;
            best_area = area;
        }
    }
    return best;
}

static int first_shot(const struct igdb_pick *pick) {
    int fallback = pick->shot_count > 0 ? 0 : -1;
    for (int n = 0; n < pick->shot_count; ++n) {
        if (shot_landscape(pick->shots[n].width, pick->shots[n].height)) {
            return n;
        }
    }
    return fallback;
}

static int art_login(char client_id[256]) {
    char client_secret[256];
    if (load_secret("IGDB_CLIENT_ID", client_id, 256) != 0 ||
        load_secret("IGDB_CLIENT_SECRET", client_secret, sizeof client_secret) != 0) {
        fprintf(stderr, "library: IGDB art login failed\n");
        return -1;
    }
    pthread_mutex_lock(&g_igdb_net);
    int token_ok = search_token(client_id, client_secret);
    pthread_mutex_unlock(&g_igdb_net);
    if (token_ok != 0) {
        fprintf(stderr, "library: IGDB art login failed\n");
        return -1;
    }
    return 0;
}

static int load_game_pick(long long igdb_id, struct igdb_pick *pick, const char *client_id) {
    char body[512];
    char *json = NULL;
    char dest[PATH_MAX];
    if (tmp_join(dest, sizeof dest, "caldera-igdb-prefetch.json") != 0) {
        return -1;
    }
    snprintf(body, sizeof body,
             "fields id,cover.image_id,artworks.image_id,artworks.width,artworks.height,screenshots.image_id,screenshots.width,screenshots.height; where id = %lld; limit 1;",
             igdb_id);
    if (query_json("https://api.igdb.com/v4/games", client_id, body, dest, &json) != 0) {
        fprintf(stderr, "library: IGDB art query failed\n");
        return -1;
    }
    memset(pick, 0, sizeof *pick);
    if (read_one_game(json, pick) != 0) {
        fprintf(stderr, "library: IGDB art query failed: %.180s\n", skip_ws(json));
        free(json);
        return -1;
    }
    free(json);
    return 0;
}

static void load_pick_rest(long long igdb_id, struct igdb_pick *pick, const char *client_id, int logos, int extras) {
    char body[512];
    char *json = NULL;
    char dest[PATH_MAX];
    if (tmp_join(dest, sizeof dest, "caldera-igdb-prefetch.json") != 0) {
        return;
    }
    snprintf(body, sizeof body, "fields game,image_id,width,height; where game = %lld; limit 500;", igdb_id);
    if (logos && query_json("https://api.igdb.com/v4/logos", client_id, body, dest, &json) == 0) {
        if (*skip_ws(json) == '[') {
            read_one_logos(json, pick);
        }
        free(json);
    }
    if (!extras) {
        return;
    }
    if (query_json("https://api.igdb.com/v4/artworks", client_id, body, dest, &json) == 0) {
        if (*skip_ws(json) == '[') {
            read_art_json(json, pick, 1);
        }
        free(json);
    }
    if (query_json("https://api.igdb.com/v4/covers", client_id, body, dest, &json) == 0) {
        if (*skip_ws(json) == '[') {
            read_art_json(json, pick, 1);
        }
        free(json);
    }
}

static int prefetch_locked(long long igdb_id, int gen) {
    struct igdb_pick pick;
    char client_id[256];
    char root[PATH_MAX];
    char path[PATH_MAX];
    char cache[PATH_MAX];
    if (art_login(client_id) != 0 || load_game_pick(igdb_id, &pick, client_id) != 0) {
        return -1;
    }
    if (art_stale(gen, igdb_id)) {
        return -1;
    }
    art_dir(igdb_id, root, sizeof root);
    if (mkdir_p(root) != 0) {
        return -1;
    }
    if (pick.cover[0] != '\0') {
        snprintf(path, sizeof path, "%s/poster.jpg", root);
        snprintf(cache, sizeof cache, "%s/caldera-igdb-covers/%s.jpg", tmp_root(), pick.cover);
        if (file_nonempty(cache)) {
            copy_path(cache, path);
        } else {
            download_to(pick.cover, "jpg", "t_1080p", path);
        }
        snprintf(path, sizeof path, "%s/posters/%s.jpg", root, pick.cover);
        snprintf(cache, sizeof cache, "%s/poster.jpg", root);
        if (file_nonempty(cache)) {
            char posters[PATH_MAX];
            snprintf(posters, sizeof posters, "%s/posters", root);
            mkdir_p(posters);
            copy_path(cache, path);
        }
    }
    if (art_stale(gen, igdb_id)) {
        return -1;
    }
    load_pick_rest(igdb_id, &pick, client_id, 1, 0);
    int logo = first_logo(&pick);
    if (logo >= 0) {
        snprintf(path, sizeof path, "%s/logo.png", root);
        download_to(pick.logos[logo].image_id, "png", "t_1080p", path);
        snprintf(path, sizeof path, "%s/logos/%s.png", root, pick.logos[logo].image_id);
        snprintf(cache, sizeof cache, "%s/logo.png", root);
        if (file_nonempty(cache)) {
            char logos[PATH_MAX];
            snprintf(logos, sizeof logos, "%s/logos", root);
            mkdir_p(logos);
            copy_path(cache, path);
        }
    }
    if (art_stale(gen, igdb_id)) {
        return -1;
    }
    int shot = first_shot(&pick);
    if (shot >= 0) {
        snprintf(path, sizeof path, "%s/banner.jpg", root);
        download_to(pick.shots[shot].image_id, "jpg", "t_1080p", path);
        snprintf(path, sizeof path, "%s/backgrounds/%s.jpg", root, pick.shots[shot].image_id);
        snprintf(cache, sizeof cache, "%s/banner.jpg", root);
        if (file_nonempty(cache)) {
            char backgrounds[PATH_MAX];
            snprintf(backgrounds, sizeof backgrounds, "%s/backgrounds", root);
            mkdir_p(backgrounds);
            copy_path(cache, path);
        }
        snprintf(path, sizeof path, "%s/banner_id", root);
        FILE *mark = fopen(path, "wb");
        if (mark != NULL) {
            fputs(pick.shots[shot].image_id, mark);
            fclose(mark);
        }
    }
    if (art_stale(gen, igdb_id)) {
        return -1;
    }
    load_pick_rest(igdb_id, &pick, client_id, 0, 1);
    for (int n = 0; n < pick.art_count; ++n) {
        if (art_stale(gen, igdb_id)) {
            return -1;
        }
        if (pick.cover[0] != '\0' && strcmp(pick.art[n].image_id, pick.cover) == 0) {
            continue;
        }
        snprintf(path, sizeof path, "%s/posters/%s.jpg", root, pick.art[n].image_id);
        download_to(pick.art[n].image_id, "jpg", "t_1080p", path);
    }
    caldera_score best_logo = -1;
    char best_logo_path[PATH_MAX] = "";
    for (int n = 0; n < pick.logo_count; ++n) {
        if (art_stale(gen, igdb_id)) {
            return -1;
        }
        snprintf(path, sizeof path, "%s/logos/%s.png", root, pick.logos[n].image_id);
        if (download_to(pick.logos[n].image_id, "png", "t_1080p", path) != 0) {
            continue;
        }
        long long light = 0;
        long long pixels = 0;
        if (caldera_logo_light(path, &light, &pixels) != 0 || pixels <= 0) {
            continue;
        }
        long long area = (long long)pick.logos[n].width * pick.logos[n].height;
        if (area <= 0) {
            area = pixels;
        }
        caldera_score score = (caldera_score)light * area / pixels;
        if (score > best_logo) {
            best_logo = score;
            snprintf(best_logo_path, sizeof best_logo_path, "%s", path);
        }
    }
    if (best_logo_path[0] != '\0') {
        snprintf(path, sizeof path, "%s/logo.png", root);
        copy_path(best_logo_path, path);
    }
    int best = -1;
    int best_landscape = 0;
    int best_width = -1;
    long long best_luma = 0;
    for (int n = 0; n < pick.shot_count; ++n) {
        if (art_stale(gen, igdb_id)) {
            return -1;
        }
        snprintf(path, sizeof path, "%s/thumbs/%s.jpg", root, pick.shots[n].image_id);
        if (download_to(pick.shots[n].image_id, "jpg", "t_thumb", path) != 0) {
            continue;
        }
        long long luma = 0;
        if (caldera_image_luma(path, &luma) != 0) {
            continue;
        }
        int landscape = shot_landscape(pick.shots[n].width, pick.shots[n].height);
        int better = best < 0 || (landscape != best_landscape ? landscape : luma < best_luma || (luma == best_luma && pick.shots[n].width > best_width));
        if (!better) {
            continue;
        }
        best = n;
        best_landscape = landscape;
        best_width = pick.shots[n].width;
        best_luma = luma;
    }
    for (int n = 0; n < pick.shot_count; ++n) {
        if (art_stale(gen, igdb_id)) {
            return -1;
        }
        if (best >= 0 && shot_landscape(pick.shots[n].width, pick.shots[n].height) != best_landscape) {
            continue;
        }
        snprintf(path, sizeof path, "%s/backgrounds/%s.jpg", root, pick.shots[n].image_id);
        download_to(pick.shots[n].image_id, "jpg", "t_1080p", path);
    }
    if (best >= 0) {
        snprintf(path, sizeof path, "%s/backgrounds/%s.jpg", root, pick.shots[best].image_id);
        snprintf(cache, sizeof cache, "%s/banner.jpg", root);
        if (file_nonempty(path)) {
            copy_path(path, cache);
        }
        snprintf(path, sizeof path, "%s/banner_id", root);
        FILE *mark = fopen(path, "wb");
        if (mark != NULL) {
            fputs(pick.shots[best].image_id, mark);
            fclose(mark);
        }
    }
    return 0;
}

int caldera_igdb_prefetch_art(long long igdb_id) {
    int gen;
    if (igdb_id <= 0) {
        return -1;
    }
    pthread_mutex_lock(&g_art_lock);
    while (g_art_committed && g_art_running && g_art_id != igdb_id) {
        pthread_cond_wait(&g_art_cond, &g_art_lock);
    }
    if (g_art_running && g_art_id == igdb_id) {
        pthread_mutex_unlock(&g_art_lock);
        return 0;
    }
    if (g_art_done && g_art_id == igdb_id) {
        g_art_committed = 0;
        pthread_mutex_unlock(&g_art_lock);
        return 0;
    }
    gen = ++g_art_gen;
    if (g_art_id != 0 && g_art_id != igdb_id) {
        g_art_committed = 0;
    }
    g_art_id = igdb_id;
    g_art_running = 1;
    g_art_done = 0;
    pthread_mutex_unlock(&g_art_lock);

    int ok = prefetch_locked(igdb_id, gen);

    pthread_mutex_lock(&g_art_lock);
    if (gen == g_art_gen) {
        g_art_running = 0;
        g_art_done = ok == 0;
        g_art_committed = 0;
        pthread_cond_broadcast(&g_art_cond);
    }
    pthread_mutex_unlock(&g_art_lock);
    return ok;
}

void caldera_igdb_wait_art(long long igdb_id) {
    pthread_mutex_lock(&g_art_lock);
    while (g_art_running && g_art_id == igdb_id) {
        pthread_cond_wait(&g_art_cond, &g_art_lock);
    }
    pthread_mutex_unlock(&g_art_lock);
}

void caldera_igdb_cancel_art(void) {
    pthread_mutex_lock(&g_art_lock);
    if (g_art_committed) {
        pthread_mutex_unlock(&g_art_lock);
        return;
    }
    ++g_art_gen;
    g_art_id = 0;
    g_art_running = 0;
    g_art_done = 0;
    pthread_cond_broadcast(&g_art_cond);
    pthread_mutex_unlock(&g_art_lock);
}

void caldera_igdb_commit_art(void) {
    pthread_mutex_lock(&g_art_lock);
    g_art_committed = 1;
    pthread_mutex_unlock(&g_art_lock);
}

int caldera_igdb_art_busy(long long igdb_id) {
    int busy;
    pthread_mutex_lock(&g_art_lock);
    busy = g_art_committed || (g_art_running && g_art_id == igdb_id);
    pthread_mutex_unlock(&g_art_lock);
    return busy;
}

static int apply_art(long long igdb_id, struct game *game, const char *backgrounds_root) {
    char root[PATH_MAX];
    char path[PATH_MAX];
    art_dir(igdb_id, root, sizeof root);
    snprintf(path, sizeof path, "%s/poster.jpg", root);
    if (file_nonempty(path)) {
        snprintf(game->poster_src, sizeof game->poster_src, "%s", path);
    }
    snprintf(path, sizeof path, "%s/logo.png", root);
    if (file_nonempty(path)) {
        snprintf(game->logo_src, sizeof game->logo_src, "%s", path);
    }
    if (backgrounds_root != NULL && backgrounds_root[0] != '\0') {
        char posters[PATH_MAX];
        snprintf(posters, sizeof posters, "%s/posters", root);
        DIR *folder = opendir(posters);
        if (folder != NULL) {
            struct dirent *entry;
            while ((entry = readdir(folder)) != NULL) {
                size_t len = strlen(entry->d_name);
                if (len < 5 || strcmp(entry->d_name + len - 4, ".jpg") != 0 || len - 4 >= 64) {
                    continue;
                }
                char image_id[64];
                memcpy(image_id, entry->d_name, len - 4);
                image_id[len - 4] = '\0';
                snprintf(path, sizeof path, "%s/%s", posters, entry->d_name);
                keep_choice(backgrounds_root, "posters", game->appid, image_id, "jpg", path);
            }
            closedir(folder);
        }
        char logos[PATH_MAX];
        snprintf(logos, sizeof logos, "%s/logos", root);
        folder = opendir(logos);
        if (folder != NULL) {
            struct dirent *entry;
            while ((entry = readdir(folder)) != NULL) {
                size_t len = strlen(entry->d_name);
                if (len < 5 || strcmp(entry->d_name + len - 4, ".png") != 0 || len - 4 >= 64) {
                    continue;
                }
                char image_id[64];
                memcpy(image_id, entry->d_name, len - 4);
                image_id[len - 4] = '\0';
                snprintf(path, sizeof path, "%s/%s", logos, entry->d_name);
                keep_choice(backgrounds_root, "logo", game->appid, image_id, "png", path);
            }
            closedir(folder);
        }
        char staged[PATH_MAX];
        char library[PATH_MAX];
        snprintf(staged, sizeof staged, "%s/backgrounds", root);
        snprintf(library, sizeof library, "%s/%lld", backgrounds_root, game->appid);
        char mutable_library[PATH_MAX];
        snprintf(mutable_library, sizeof mutable_library, "%s", library);
        mkdir_p(mutable_library);
        folder = opendir(staged);
        if (folder != NULL) {
            struct dirent *entry;
            while ((entry = readdir(folder)) != NULL) {
                if (entry->d_name[0] == '.') {
                    continue;
                }
                snprintf(path, sizeof path, "%s/%s", staged, entry->d_name);
                char dest[PATH_MAX];
                snprintf(dest, sizeof dest, "%s/%s", library, entry->d_name);
                if (file_nonempty(path) && !file_nonempty(dest)) {
                    copy_path(path, dest);
                }
            }
            closedir(folder);
        }
        char banner_id[64] = "";
        snprintf(path, sizeof path, "%s/banner_id", root);
        FILE *mark = fopen(path, "rb");
        if (mark != NULL) {
            if (fgets(banner_id, sizeof banner_id, mark) == NULL) {
                banner_id[0] = '\0';
            }
            fclose(mark);
        }
        if (banner_id[0] != '\0') {
            snprintf(path, sizeof path, "%s/%s.jpg", library, banner_id);
            if (file_nonempty(path)) {
                snprintf(game->banner_src, sizeof game->banner_src, "%s", path);
            }
        }
        if (game->banner_src[0] == '\0') {
            snprintf(path, sizeof path, "%s/banner.jpg", root);
            if (file_nonempty(path)) {
                snprintf(game->banner_src, sizeof game->banner_src, "%s", path);
            }
        }
    } else {
        snprintf(path, sizeof path, "%s/banner.jpg", root);
        if (file_nonempty(path)) {
            snprintf(game->banner_src, sizeof game->banner_src, "%s", path);
        }
    }
    return game->poster_src[0] != '\0' || game->logo_src[0] != '\0' || game->banner_src[0] != '\0' ? 0 : -1;
}

int caldera_igdb_fetch_art(long long igdb_id, struct game *game, const char *backgrounds_root) {
    if (igdb_id <= 0 || game == NULL) {
        return -1;
    }
    pthread_mutex_lock(&g_art_lock);
    int ready = g_art_id == igdb_id && (g_art_running || g_art_done);
    pthread_mutex_unlock(&g_art_lock);
    if (!ready) {
        caldera_igdb_prefetch_art(igdb_id);
    } else {
        caldera_igdb_wait_art(igdb_id);
    }
    return apply_art(igdb_id, game, backgrounds_root);
}

static int copy_fresh(const char *src, const char *dest) {
    struct stat src_info;
    struct stat dest_info;
    if (!file_nonempty(src)) {
        return -1;
    }
    if (file_nonempty(dest) && stat(src, &src_info) == 0 && stat(dest, &dest_info) == 0 && dest_info.st_mtime >= src_info.st_mtime) {
        return 0;
    }
    return copy_path(src, dest);
}

int caldera_igdb_install_art(long long igdb_id, long long appid, const char *backgrounds_root,
                             char *poster, size_t poster_len, char *banner, size_t banner_len,
                             char *logo, size_t logo_len) {
    struct game art;
    char images[PATH_MAX];
    char posters[PATH_MAX];
    char logos[PATH_MAX];
    const char *slash;
    if (poster != NULL && poster_len > 0) {
        poster[0] = '\0';
    }
    if (banner != NULL && banner_len > 0) {
        banner[0] = '\0';
    }
    if (logo != NULL && logo_len > 0) {
        logo[0] = '\0';
    }
    if (igdb_id <= 0 || appid == 0 || backgrounds_root == NULL || backgrounds_root[0] == '\0') {
        return -1;
    }
    memset(&art, 0, sizeof art);
    art.appid = appid;
    apply_art(igdb_id, &art, backgrounds_root);
    slash = strrchr(backgrounds_root, '/');
    {
        const char *win_slash = strrchr(backgrounds_root, '\\');
        if (win_slash != NULL && (slash == NULL || win_slash > slash)) {
            slash = win_slash;
        }
    }
    if (slash == NULL || slash == backgrounds_root) {
        return -1;
    }
    snprintf(images, sizeof images, "%.*s", (int)(slash - backgrounds_root), backgrounds_root);
    snprintf(posters, sizeof posters, "%s/posters", images);
    snprintf(logos, sizeof logos, "%s/logo", images);
    mkdir_p(posters);
    mkdir_p(logos);
    if (art.poster_src[0] != '\0' && poster != NULL && poster_len > 0) {
        snprintf(poster, poster_len, "%s/%lld.jpg", posters, appid);
        if (copy_fresh(art.poster_src, poster) != 0) {
            poster[0] = '\0';
        }
    }
    if (art.logo_src[0] != '\0' && logo != NULL && logo_len > 0) {
        snprintf(logo, logo_len, "%s/%lld.png", logos, appid);
        if (copy_fresh(art.logo_src, logo) != 0) {
            logo[0] = '\0';
        }
    }
    if (art.banner_src[0] != '\0' && banner != NULL && banner_len > 0) {
        if (is_igdb_tmp(art.banner_src)) {
            char folder[PATH_MAX];
            snprintf(folder, sizeof folder, "%s/%lld", backgrounds_root, appid);
            mkdir_p(folder);
            snprintf(banner, banner_len, "%s/banner.jpg", folder);
            if (copy_fresh(art.banner_src, banner) != 0) {
                banner[0] = '\0';
            }
        } else {
            snprintf(banner, banner_len, "%s", art.banner_src);
        }
    }
    return (poster != NULL && poster[0] != '\0') || (logo != NULL && logo[0] != '\0') || (banner != NULL && banner[0] != '\0') ? 0 : -1;
}
