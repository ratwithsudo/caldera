#include "sources/steam/steam_read.h"
#include "sources/igdb/igdb_read.h"

#include <sqlite3.h>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include "win_posix.h"
#else
#include <dirent.h>
#include <unistd.h>
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

enum { kMaxGames = 1024 };

static char g_db_path[PATH_MAX];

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

static int library_root(char *out, size_t out_len) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
#ifdef _WIN32
    const char *home = caldera_home_dir();
    const char *appdata = getenv("APPDATA");
#else
    const char *home = getenv("HOME");
#endif
    if (xdg != NULL && xdg[0] != '\0') {
        snprintf(out, out_len, "%s/caldera/library", xdg);
        return 0;
    }
    if (home != NULL && home[0] != '\0') {
        snprintf(out, out_len, "%s/.config/caldera/library", home);
        return 0;
    }
#ifdef _WIN32
    if (appdata != NULL && appdata[0] != '\0') {
        snprintf(out, out_len, "%s/caldera/library", appdata);
        return 0;
    }
#endif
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
#ifdef _WIN32
    const char *candidates[] = {
        "C:/Program Files (x86)/Steam",
        "C:/Program Files/Steam",
    };
    HKEY key;
    DWORD type = 0;
    DWORD size = (DWORD)out_len;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExA(key, "SteamPath", NULL, &type, (LPBYTE)out, &size) == ERROR_SUCCESS && out[0] != '\0') {
            char folders[PATH_MAX];
            RegCloseKey(key);
            for (char *cursor = out; *cursor != '\0'; ++cursor) {
                if (*cursor == '\\') {
                    *cursor = '/';
                }
            }
            snprintf(folders, sizeof folders, "%s/steamapps/libraryfolders.vdf", out);
            if (access(folders, R_OK) == 0) {
                return 0;
            }
        } else {
            RegCloseKey(key);
        }
    }
    for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; ++i) {
        char folders[PATH_MAX];
        snprintf(folders, sizeof folders, "%s/steamapps/libraryfolders.vdf", candidates[i]);
        if (access(folders, R_OK) == 0) {
            snprintf(out, out_len, "%s", candidates[i]);
            return 0;
        }
    }
    return -1;
#else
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
#endif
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
    const char *win_base = strrchr(path, '\\');
    if (win_base != NULL && (base == NULL || win_base > base)) {
        base = win_base;
    }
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
    sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS removed (appid INTEGER PRIMARY KEY)", NULL, NULL, NULL);
    sqlite3_exec(db, "BEGIN", NULL, NULL, NULL);
    /* Custom games use a negative appid and are not part of the Steam scan. */
    sqlite3_exec(db, "DELETE FROM games WHERE appid > 0", NULL, NULL, NULL);
    sqlite3_stmt *stmt = NULL;
    sqlite3_stmt *skip = NULL;
    const char *sql = "INSERT INTO games(appid, name, poster, banner, logo, studio) VALUES(?,?,?,?,?,?)";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "library db: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        return -1;
    }
    sqlite3_prepare_v2(db, "SELECT 1 FROM removed WHERE appid=?", -1, &skip, NULL);
    for (size_t i = 0; i < count; ++i) {
        if (skip != NULL) {
            sqlite3_reset(skip);
            sqlite3_clear_bindings(skip);
            sqlite3_bind_int64(skip, 1, games[i].appid);
            if (sqlite3_step(skip) == SQLITE_ROW) {
                continue;
            }
        }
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
            sqlite3_finalize(skip);
            sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
            sqlite3_close(db);
            return -1;
        }
    }
    sqlite3_finalize(stmt);
    sqlite3_finalize(skip);
    sqlite3_exec(db, "COMMIT", NULL, NULL, NULL);
    sqlite3_close(db);
    return 0;
}

const char *caldera_library_db_path(void) {
    return g_db_path;
}

struct kept_banner {
    long long appid;
    char path[PATH_MAX];
};

static size_t load_kept_column(const char *column, const char *marker, struct kept_banner **out) {
    *out = NULL;
    sqlite3 *db = NULL;
    if (sqlite3_open(g_db_path, &db) != SQLITE_OK) {
        sqlite3_close(db);
        return 0;
    }
    char sql[64];
    snprintf(sql, sizeof sql, "SELECT appid, %s FROM games", column);
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        sqlite3_close(db);
        return 0;
    }
    size_t count = 0;
    size_t cap = 0;
    struct kept_banner *rows = NULL;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *path = sqlite3_column_text(stmt, 1);
        if (path == NULL || strstr((const char *)path, marker) == NULL) {
            continue;
        }
        if (access((const char *)path, R_OK) != 0) {
            continue;
        }
        if (count == cap) {
            size_t next = cap == 0 ? 16 : cap * 2;
            struct kept_banner *grown = realloc(rows, next * sizeof *rows);
            if (grown == NULL) {
                break;
            }
            rows = grown;
            cap = next;
        }
        rows[count].appid = sqlite3_column_int64(stmt, 0);
        snprintf(rows[count].path, sizeof rows[count].path, "%s", (const char *)path);
        ++count;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    *out = rows;
    return count;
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
    char backgrounds[PATH_MAX];
    snprintf(posters, sizeof posters, "%s/images/posters", root);
    snprintf(banners, sizeof banners, "%s/images/banners", root);
    snprintf(logos, sizeof logos, "%s/images/logo", root);
    snprintf(studios, sizeof studios, "%s/images/studio", root);
    snprintf(backgrounds, sizeof backgrounds, "%s/images/backgrounds", root);
    snprintf(g_db_path, sizeof g_db_path, "%s/library.db", root);
    if (mkdir_p(posters) != 0 || mkdir_p(banners) != 0 || mkdir_p(logos) != 0 || mkdir_p(studios) != 0 || mkdir_p(backgrounds) != 0) {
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

    sqlite3 *removed_db = NULL;
    if (sqlite3_open(g_db_path, &removed_db) == SQLITE_OK) {
        sqlite3_exec(removed_db, "CREATE TABLE IF NOT EXISTS removed (appid INTEGER PRIMARY KEY)", NULL, NULL, NULL);
        sqlite3_stmt *removed_stmt = NULL;
        if (sqlite3_prepare_v2(removed_db, "SELECT 1 FROM removed WHERE appid=?", -1, &removed_stmt, NULL) == SQLITE_OK) {
            size_t kept = 0;
            for (size_t i = 0; i < count; ++i) {
                sqlite3_reset(removed_stmt);
                sqlite3_clear_bindings(removed_stmt);
                sqlite3_bind_int64(removed_stmt, 1, games[i].appid);
                if (sqlite3_step(removed_stmt) == SQLITE_ROW) {
                    continue;
                }
                games[kept++] = games[i];
            }
            count = kept;
        }
        sqlite3_finalize(removed_stmt);
    }
    sqlite3_close(removed_db);

    caldera_igdb_fill(games, count, backgrounds);
    size_t background_root_len = strlen(backgrounds);
    for (size_t i = 0; i < count; ++i) {
        store_image(games[i].poster_src, posters, games[i].appid, games[i].poster, sizeof games[i].poster);
        if (strncmp(games[i].banner_src, backgrounds, background_root_len) == 0) {
            snprintf(games[i].banner, sizeof games[i].banner, "%s", games[i].banner_src);
        } else {
            store_image(games[i].banner_src, banners, games[i].appid, games[i].banner, sizeof games[i].banner);
        }
        store_image(games[i].logo_src, logos, games[i].appid, games[i].logo, sizeof games[i].logo);
        store_image(games[i].studio_src, studios, games[i].appid, games[i].studio, sizeof games[i].studio);
        {
#ifdef _WIN32
            char prefix[PATH_MAX];
            snprintf(prefix, sizeof prefix, "%s/caldera-igdb-", caldera_tmp_dir());
#else
            const char *prefix = "/tmp/caldera-igdb-";
#endif
            size_t prefix_len = strlen(prefix);
            if (strncmp(games[i].poster_src, prefix, prefix_len) == 0) {
                unlink(games[i].poster_src);
            }
            if (strncmp(games[i].banner_src, prefix, prefix_len) == 0) {
                unlink(games[i].banner_src);
            }
            if (strncmp(games[i].logo_src, prefix, prefix_len) == 0) {
                unlink(games[i].logo_src);
            }
            if (strncmp(games[i].studio_src, prefix, prefix_len) == 0) {
                unlink(games[i].studio_src);
            }
        }
    }
    struct kept_banner *kept_banners = NULL;
    struct kept_banner *kept_posters = NULL;
    struct kept_banner *kept_logos = NULL;
    size_t banner_count = load_kept_column("banner", "/images/backgrounds/", &kept_banners);
    size_t poster_count = load_kept_column("poster", "/images/posters/choices/", &kept_posters);
    size_t logo_count = load_kept_column("logo", "/images/logo/choices/", &kept_logos);
    for (size_t k = 0; k < banner_count; ++k) {
        if (access(kept_banners[k].path, R_OK) != 0) {
            continue;
        }
        for (size_t i = 0; i < count; ++i) {
            if (games[i].appid == kept_banners[k].appid) {
                snprintf(games[i].banner, sizeof games[i].banner, "%s", kept_banners[k].path);
                break;
            }
        }
    }
    for (size_t k = 0; k < poster_count; ++k) {
        if (access(kept_posters[k].path, R_OK) != 0) {
            continue;
        }
        for (size_t i = 0; i < count; ++i) {
            if (games[i].appid == kept_posters[k].appid) {
                snprintf(games[i].poster, sizeof games[i].poster, "%s", kept_posters[k].path);
                break;
            }
        }
    }
    for (size_t k = 0; k < logo_count; ++k) {
        if (access(kept_logos[k].path, R_OK) != 0) {
            continue;
        }
        for (size_t i = 0; i < count; ++i) {
            if (games[i].appid == kept_logos[k].appid) {
                snprintf(games[i].logo, sizeof games[i].logo, "%s", kept_logos[k].path);
                break;
            }
        }
    }
    free(kept_banners);
    free(kept_posters);
    free(kept_logos);
    int status = write_db(games, count);
    free(games);
    return status;
}
