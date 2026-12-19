#include "sources/manual_add.h"

#include "sources/igdb/igdb_read.h"
#include "sources/steam/steam_read.h"

#include <ctype.h>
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
#include <strings.h>
#include <unistd.h>
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#include <sqlite3.h>

static const char *trim(const char *text, char *out, size_t out_len) {
    size_t length;
    if (text == NULL || out_len == 0) {
        return NULL;
    }
    while (*text != '\0' && isspace((unsigned char)*text)) {
        ++text;
    }
    length = strlen(text);
    while (length > 0 && isspace((unsigned char)text[length - 1])) {
        --length;
    }
    if (length == 0 || length + 1 > out_len) {
        return NULL;
    }
    memcpy(out, text, length);
    out[length] = '\0';
    return out;
}

static int mkdir_one(const char *path) {
    if (mkdir(path, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

static int library_root(char *out, size_t out_len) {
    const char *db = caldera_library_db_path();
    const char *slash;
    size_t length;
    if (db == NULL || db[0] == '\0') {
        return -1;
    }
    slash = strrchr(db, '/');
    {
        const char *win_slash = strrchr(db, '\\');
        if (win_slash != NULL && (slash == NULL || win_slash > slash)) {
            slash = win_slash;
        }
    }
    if (slash == NULL || slash == db) {
        return -1;
    }
    length = (size_t)(slash - db);
    if (length + 1 > out_len) {
        return -1;
    }
    memcpy(out, db, length);
    out[length] = '\0';
    return 0;
}

static int ensure_column(sqlite3 *db, const char *name) {
    char sql[96];
    char *error = NULL;
    int duplicate;
    snprintf(sql, sizeof sql, "ALTER TABLE games ADD COLUMN %s TEXT", name);
    if (sqlite3_exec(db, sql, NULL, NULL, &error) == SQLITE_OK) {
        sqlite3_free(error);
        return 0;
    }
    duplicate = error != NULL && strstr(error, "duplicate column") != NULL;
    sqlite3_free(error);
    return duplicate ? 0 : -1;
}

static int next_appid(sqlite3 *db, long long *appid) {
    sqlite3_stmt *stmt = NULL;
    long long lowest = 0;
    if (sqlite3_prepare_v2(db, "SELECT MIN(appid) FROM games", -1, &stmt, NULL) != SQLITE_OK) {
        return -1;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW && sqlite3_column_type(stmt, 0) != SQLITE_NULL) {
        lowest = sqlite3_column_int64(stmt, 0);
    }
    sqlite3_finalize(stmt);
    *appid = lowest < 0 ? lowest - 1 : -1;
    return 0;
}

struct exe_pick {
    char path[PATH_MAX];
    off_t size;
    int found;
};

static int skip_directory(const char *name) {
    static const char *skip[] = {"__redist", "_commonredist", "redist", "directx", "dotnet", "vcredist"};
    for (size_t i = 0; i < sizeof skip / sizeof skip[0]; ++i) {
        if (strcasecmp(name, skip[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

static void scan_executables(const char *directory, struct exe_pick *pick, int depth) {
    DIR *handle;
    struct dirent *entry;
    if (depth > 6) {
        return;
    }
    handle = opendir(directory);
    if (handle == NULL) {
        return;
    }
    while ((entry = readdir(handle)) != NULL) {
        char path[PATH_MAX];
        struct stat info;
        size_t length;
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        if (snprintf(path, sizeof path, "%s/%s", directory, entry->d_name) >= (int)sizeof path) {
            continue;
        }
        if (lstat(path, &info) != 0) {
            continue;
        }
        if (S_ISDIR(info.st_mode)) {
            if (!skip_directory(entry->d_name)) {
                scan_executables(path, pick, depth + 1);
            }
            continue;
        }
        if (!S_ISREG(info.st_mode)) {
            continue;
        }
        length = strlen(entry->d_name);
        if (length < 5 || strcasecmp(entry->d_name + length - 4, ".exe") != 0) {
            continue;
        }
        if (strncasecmp(entry->d_name, "unins", 5) == 0 || strcasecmp(entry->d_name, "setup.exe") == 0) {
            continue;
        }
        if (info.st_size < 512 * 1024) {
            continue;
        }
        if (!pick->found || info.st_size > pick->size) {
            snprintf(pick->path, sizeof pick->path, "%s", path);
            pick->size = info.st_size;
            pick->found = 1;
        }
    }
    closedir(handle);
}

int caldera_find_setup_executable(const char *directory, char *out, size_t out_len) {
    struct exe_pick pick;
    struct stat info;
    if (directory == NULL || directory[0] == '\0' || out_len == 0) {
        return -1;
    }
    if (stat(directory, &info) != 0 || !S_ISDIR(info.st_mode)) {
        return -1;
    }
    memset(&pick, 0, sizeof pick);
    scan_executables(directory, &pick, 0);
    if (!pick.found) {
        return -1;
    }
    snprintf(out, out_len, "%s", pick.path);
    return 0;
}

int caldera_manual_set_executable(long long appid, const char *executable) {
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int rc = -1;
    if (appid == 0 || executable == NULL || executable[0] == '\0') {
        return -1;
    }
    if (sqlite3_open(caldera_library_db_path(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return -1;
    }
    if (ensure_column(db, "executable") != 0) {
        sqlite3_close(db);
        return -1;
    }
    if (sqlite3_prepare_v2(db, "UPDATE games SET executable=? WHERE appid=?", -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, executable, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, appid);
        rc = sqlite3_step(stmt) == SQLITE_DONE ? 0 : -1;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return rc;
}

int caldera_manual_add(const char *name, const char *executable, const char *proton, const char *arguments, long long igdb_id, long long *appid_out) {
    char clean_name[512];
    char clean_executable[PATH_MAX];
    char clean_proton[256];
    char clean_arguments[1024];
    char root[PATH_MAX];
    char posters[PATH_MAX];
    char logos[PATH_MAX];
    char backgrounds[PATH_MAX];
    char poster[PATH_MAX];
    char logo[PATH_MAX];
    char banner[PATH_MAX];
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    long long appid = 0;
    const char *sql =
        "INSERT INTO games(appid, name, poster, banner, logo, studio, executable, proton, arguments) "
        "VALUES(?,?,?,?,?,?,?,?,?)";
    int wrote = 0;
    if (trim(name, clean_name, sizeof clean_name) == NULL) {
        return -1;
    }
    if (trim(executable, clean_executable, sizeof clean_executable) == NULL) {
        clean_executable[0] = '\0';
    }
    if (trim(proton, clean_proton, sizeof clean_proton) == NULL) {
        clean_proton[0] = '\0';
    }
    if (trim(arguments, clean_arguments, sizeof clean_arguments) == NULL) {
        clean_arguments[0] = '\0';
    }
    if (library_root(root, sizeof root) != 0) {
        fprintf(stderr, "library: custom game has no library database\n");
        return -1;
    }
    snprintf(posters, sizeof posters, "%s/images/posters", root);
    snprintf(logos, sizeof logos, "%s/images/logo", root);
    snprintf(backgrounds, sizeof backgrounds, "%s/images/backgrounds", root);
    if (mkdir_one(posters) != 0 || mkdir_one(logos) != 0 || mkdir_one(backgrounds) != 0) {
        return -1;
    }
    if (sqlite3_open(caldera_library_db_path(), &db) != SQLITE_OK) {
        fprintf(stderr, "library: custom game could not open the database\n");
        sqlite3_close(db);
        return -1;
    }
    if (ensure_column(db, "executable") != 0 || ensure_column(db, "proton") != 0 || ensure_column(db, "arguments") != 0 ||
        next_appid(db, &appid) != 0) {
        sqlite3_close(db);
        return -1;
    }
    poster[0] = '\0';
    logo[0] = '\0';
    banner[0] = '\0';
    if (igdb_id > 0) {
        caldera_igdb_commit_art();
        caldera_igdb_install_art(igdb_id, appid, backgrounds, poster, sizeof poster, banner, sizeof banner, logo, sizeof logo);
    }
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "library: custom game insert failed\n");
        sqlite3_close(db);
        return -1;
    }
    sqlite3_bind_int64(stmt, 1, appid);
    sqlite3_bind_text(stmt, 2, clean_name, -1, SQLITE_TRANSIENT);
    if (poster[0] != '\0') {
        sqlite3_bind_text(stmt, 3, poster, -1, SQLITE_TRANSIENT);
    }
    if (banner[0] != '\0') {
        sqlite3_bind_text(stmt, 4, banner, -1, SQLITE_TRANSIENT);
    }
    if (logo[0] != '\0') {
        sqlite3_bind_text(stmt, 5, logo, -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_null(stmt, 6);
    if (clean_executable[0] != '\0') {
        sqlite3_bind_text(stmt, 7, clean_executable, -1, SQLITE_TRANSIENT);
    }
    if (clean_proton[0] != '\0') {
        sqlite3_bind_text(stmt, 8, clean_proton, -1, SQLITE_TRANSIENT);
    }
    if (clean_arguments[0] != '\0') {
        sqlite3_bind_text(stmt, 9, clean_arguments, -1, SQLITE_TRANSIENT);
    }
    wrote = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    if (!wrote) {
        fprintf(stderr, "library: custom game insert failed\n");
        return -1;
    }
    if (appid_out != NULL) {
        *appid_out = appid;
    }
    fprintf(stderr, "library: added custom game %lld\n", appid);
    return 0;
}

int caldera_manual_apply_art(long long appid, long long igdb_id, char *poster, size_t poster_len, char *banner, size_t banner_len, char *logo, size_t logo_len) {
    char root[PATH_MAX];
    char backgrounds[PATH_MAX];
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int rc = -1;
    if (poster != NULL && poster_len > 0) {
        poster[0] = '\0';
    }
    if (banner != NULL && banner_len > 0) {
        banner[0] = '\0';
    }
    if (logo != NULL && logo_len > 0) {
        logo[0] = '\0';
    }
    if (appid == 0 || igdb_id <= 0 || library_root(root, sizeof root) != 0) {
        return -1;
    }
    snprintf(backgrounds, sizeof backgrounds, "%s/images/backgrounds", root);
    caldera_igdb_install_art(igdb_id, appid, backgrounds, poster, poster_len, banner, banner_len, logo, logo_len);
    if (sqlite3_open(caldera_library_db_path(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return -1;
    }
    if (sqlite3_prepare_v2(db,
                           "UPDATE games SET "
                           "poster=CASE WHEN ?1 != '' THEN ?1 ELSE poster END, "
                           "banner=CASE WHEN ?2 != '' THEN ?2 ELSE banner END, "
                           "logo=CASE WHEN ?3 != '' THEN ?3 ELSE logo END "
                           "WHERE appid=?4",
                           -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, poster != NULL ? poster : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, banner != NULL ? banner : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, logo != NULL ? logo : "", -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 4, appid);
        rc = sqlite3_step(stmt) == SQLITE_DONE ? 0 : -1;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return rc;
}
