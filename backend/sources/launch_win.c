#include "sources/launch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <tlhelp32.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

struct tracked_launch {
    long long appid;
    DWORD pid;
    char executable[PATH_MAX];
};

struct install_slot {
    long long appid;
    DWORD pid;
};

static struct tracked_launch tracked[8];
static struct install_slot g_installs[8];

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '\\');
    const char *fwd = strrchr(path, '/');
    if (fwd != NULL && (slash == NULL || fwd > slash)) {
        slash = fwd;
    }
    return slash == NULL ? path : slash + 1;
}

static int file_exists(const char *path) {
    DWORD attr;
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static int dir_exists(const char *path) {
    DWORD attr;
    if (path == NULL || path[0] == '\0') {
        return 0;
    }
    attr = GetFileAttributesA(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static int mkdir_p(const char *path) {
    char mutable[PATH_MAX];
    size_t length;
    if (path == NULL || path[0] == '\0') {
        return -1;
    }
    snprintf(mutable, sizeof mutable, "%s", path);
    length = strlen(mutable);
    for (size_t i = 0; i < length; ++i) {
        if (mutable[i] != '\\' && mutable[i] != '/') {
            continue;
        }
        if (i == 0 || (i == 2 && mutable[1] == ':')) {
            continue;
        }
        mutable[i] = '\0';
        if (!dir_exists(mutable) && !CreateDirectoryA(mutable, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return -1;
        }
        mutable[i] = path[i];
    }
    if (!dir_exists(mutable) && !CreateDirectoryA(mutable, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return -1;
    }
    return 0;
}

static void parent_dir(const char *path, char *out, size_t out_len) {
    const char *slash;
    size_t length;
    snprintf(out, out_len, "%s", path);
    slash = strrchr(out, '\\');
    if (slash == NULL) {
        slash = strrchr(out, '/');
    }
    if (slash == NULL || slash == out) {
        snprintf(out, out_len, ".");
        return;
    }
    length = (size_t)(slash - out);
    out[length] = '\0';
}

static int spawn_windows(const char *file, const char *arguments, const char *cwd, DWORD *pid_out) {
    STARTUPINFOA startup;
    PROCESS_INFORMATION info;
    char command[PATH_MAX * 2];
    memset(&startup, 0, sizeof startup);
    startup.cb = sizeof startup;
    if (arguments != NULL && arguments[0] != '\0') {
        snprintf(command, sizeof command, "\"%s\" %s", file, arguments);
    } else {
        snprintf(command, sizeof command, "\"%s\"", file);
    }
    if (!CreateProcessA(file, command, NULL, NULL, FALSE, 0, NULL, cwd, &startup, &info)) {
        return -1;
    }
    if (pid_out != NULL) {
        *pid_out = info.dwProcessId;
    }
    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
    return 0;
}

static int pid_alive(DWORD pid) {
    HANDLE process;
    DWORD code = 0;
    if (pid == 0) {
        return 0;
    }
    process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == NULL) {
        return 0;
    }
    if (!GetExitCodeProcess(process, &code)) {
        CloseHandle(process);
        return 0;
    }
    CloseHandle(process);
    return code == STILL_ACTIVE;
}

static int exe_matches(const wchar_t *exe, const char *needle) {
    char name[MAX_PATH];
    if (exe == NULL || needle == NULL || needle[0] == '\0') {
        return 0;
    }
    WideCharToMultiByte(CP_UTF8, 0, exe, -1, name, sizeof name, NULL, NULL);
    return _stricmp(name, needle) == 0 || _stricmp(name, base_name(needle)) == 0;
}

static DWORD find_pid_by_exe(const char *executable) {
    HANDLE snapshot;
    PROCESSENTRY32W entry;
    DWORD found = 0;
    if (executable == NULL || executable[0] == '\0') {
        return 0;
    }
    snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    entry.dwSize = sizeof entry;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (exe_matches(entry.szExeFile, executable) && entry.th32ProcessID != GetCurrentProcessId()) {
                found = entry.th32ProcessID;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

static void kill_pid(DWORD pid) {
    HANDLE process;
    if (pid == 0 || pid == GetCurrentProcessId()) {
        return;
    }
    process = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (process == NULL) {
        return;
    }
    TerminateProcess(process, 1);
    CloseHandle(process);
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
        if ((appid != 0 && tracked[i].appid == appid)
            || (executable != NULL && executable[0] != '\0' && _stricmp(tracked[i].executable, executable) == 0)) {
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

static DWORD live_game(long long appid, const char *executable) {
    DWORD live = 0;
    struct tracked_launch *slot;
    if (executable != NULL && executable[0] != '\0') {
        live = find_pid_by_exe(executable);
    }
    slot = track_slot(appid, executable, 0);
    if (live == 0 && slot != NULL && pid_alive(slot->pid)) {
        live = slot->pid;
    }
    return live;
}

static int find_steam_exe(char *out, size_t out_len) {
    HKEY key;
    DWORD type = 0;
    DWORD size = (DWORD)out_len;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExA(key, "SteamExe", NULL, &type, (LPBYTE)out, &size) == ERROR_SUCCESS && file_exists(out)) {
            RegCloseKey(key);
            return 0;
        }
        RegCloseKey(key);
    }
    snprintf(out, out_len, "C:\\Program Files (x86)\\Steam\\steam.exe");
    return file_exists(out) ? 0 : -1;
}

int caldera_launch_steam(long long appid) {
    char bin[PATH_MAX];
    char url[64];
    DWORD pid = 0;
    if (appid <= 0) {
        return -1;
    }
    if (live_game(appid, NULL) != 0) {
        return 0;
    }
    if (find_steam_exe(bin, sizeof bin) != 0) {
        fprintf(stderr, "launch: steam client was not found\n");
        return -1;
    }
    snprintf(url, sizeof url, "steam://rungameid/%lld", appid);
    if (spawn_windows(bin, url, NULL, &pid) != 0) {
        fprintf(stderr, "launch: steam failed to start %s\n", url);
        return -1;
    }
    {
        struct tracked_launch *slot = track_slot(appid, NULL, 1);
        if (slot != NULL) {
            slot->pid = pid;
        }
    }
    fprintf(stderr, "launch: steam %lld\n", appid);
    return 0;
}

int caldera_launch_custom(const char *executable, const char *proton, const char *arguments, long long appid) {
    char cwd[PATH_MAX];
    DWORD pid = 0;
    (void)proton;
    if (executable == NULL || executable[0] == '\0' || !file_exists(executable)) {
        fprintf(stderr, "launch: executable is missing\n");
        return -1;
    }
    if (live_game(appid, executable) != 0) {
        return 0;
    }
    parent_dir(executable, cwd, sizeof cwd);
    if (spawn_windows(executable, arguments, cwd, &pid) != 0) {
        fprintf(stderr, "launch: could not start %s\n", executable);
        return -1;
    }
    {
        struct tracked_launch *slot = track_slot(appid, executable, 1);
        if (slot != NULL) {
            slot->pid = pid;
        }
    }
    fprintf(stderr, "launch: %s\n", executable);
    return 0;
}

int caldera_game_running(long long appid, const char *executable) {
    return live_game(appid, executable) != 0;
}

int caldera_game_stop(long long appid, const char *executable) {
    DWORD live = live_game(appid, executable);
    struct tracked_launch *slot;
    if (live == 0) {
        return -1;
    }
    kill_pid(live);
    slot = track_slot(appid, executable, 0);
    if (slot != NULL) {
        memset(slot, 0, sizeof *slot);
    }
    fprintf(stderr, "launch: killed %lld\n", appid);
    return 0;
}

int caldera_manual_install_running(long long appid) {
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].appid != appid || g_installs[i].pid == 0) {
            continue;
        }
        if (pid_alive(g_installs[i].pid)) {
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
        if (g_installs[i].appid != appid || g_installs[i].pid == 0) {
            continue;
        }
        kill_pid(g_installs[i].pid);
        g_installs[i].appid = 0;
        g_installs[i].pid = 0;
        stopped = 1;
    }
    return stopped ? 0 : -1;
}

static void remember_install(long long appid, DWORD pid) {
    for (size_t i = 0; i < sizeof g_installs / sizeof g_installs[0]; ++i) {
        if (g_installs[i].appid == appid || g_installs[i].pid == 0) {
            g_installs[i].appid = appid;
            g_installs[i].pid = pid;
            return;
        }
    }
}

int caldera_manual_install(const char *setup, const char *proton, const char *directory, long long appid) {
    char args[PATH_MAX * 2];
    DWORD pid = 0;
    (void)proton;
    if (setup == NULL || setup[0] == '\0' || !file_exists(setup)) {
        fprintf(stderr, "unpack: setup file is missing\n");
        return -1;
    }
    if (directory == NULL || directory[0] == '\0') {
        fprintf(stderr, "unpack: unpack directory is missing\n");
        return -1;
    }
    if (mkdir_p(directory) != 0) {
        fprintf(stderr, "unpack: could not create %s\n", directory);
        return -1;
    }
    snprintf(args, sizeof args, "/SILENT /NORESTART /DIR=\"%s\" /LOG=\"%s\\install.log\"", directory, directory);
    if (spawn_windows(setup, args, directory, &pid) != 0) {
        fprintf(stderr, "unpack: setup failed to start\n");
        return -1;
    }
    remember_install(appid, pid);
    fprintf(stderr, "unpack: %s into %s\n", setup, directory);
    return 0;
}
