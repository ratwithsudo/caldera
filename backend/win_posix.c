#ifdef _WIN32

#include "win_posix.h"

#include <stdio.h>
#include <string.h>

struct DIR {
    HANDLE handle;
    WIN32_FIND_DATAA data;
    int first;
    struct dirent entry;
};

static void slash_to_backslash(char *path) {
    for (char *cursor = path; *cursor != '\0'; ++cursor) {
        if (*cursor == '/') {
            *cursor = '\\';
        }
    }
}

DIR *opendir(const char *path) {
    char pattern[PATH_MAX];
    DIR *directory;
    size_t length;
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }
    length = strlen(path);
    if (length + 3 > sizeof pattern) {
        return NULL;
    }
    snprintf(pattern, sizeof pattern, "%s\\*", path);
    slash_to_backslash(pattern);
    directory = calloc(1, sizeof *directory);
    if (directory == NULL) {
        return NULL;
    }
    directory->handle = FindFirstFileA(pattern, &directory->data);
    if (directory->handle == INVALID_HANDLE_VALUE) {
        free(directory);
        return NULL;
    }
    directory->first = 1;
    return directory;
}

struct dirent *readdir(DIR *directory) {
    if (directory == NULL) {
        return NULL;
    }
    if (!directory->first) {
        if (!FindNextFileA(directory->handle, &directory->data)) {
            return NULL;
        }
    }
    directory->first = 0;
    snprintf(directory->entry.d_name, sizeof directory->entry.d_name, "%s", directory->data.cFileName);
    if ((directory->data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        directory->entry.d_type = DT_DIR;
    } else {
        directory->entry.d_type = DT_REG;
    }
    return &directory->entry;
}

int closedir(DIR *directory) {
    if (directory == NULL) {
        return -1;
    }
    FindClose(directory->handle);
    free(directory);
    return 0;
}

int pthread_mutex_lock(pthread_mutex_t *mutex) {
    AcquireSRWLockExclusive(mutex);
    return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex) {
    ReleaseSRWLockExclusive(mutex);
    return 0;
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
    SleepConditionVariableSRW(cond, mutex, INFINITE, 0);
    return 0;
}

int pthread_cond_broadcast(pthread_cond_t *cond) {
    WakeAllConditionVariable(cond);
    return 0;
}

static int append_arg(char *command, size_t command_len, const char *arg, int first) {
    size_t used = strlen(command);
    int quote = 0;
    if (!first) {
        if (used + 1 >= command_len) {
            return -1;
        }
        command[used++] = ' ';
        command[used] = '\0';
    }
    if (arg == NULL) {
        arg = "";
    }
    for (const char *cursor = arg; *cursor != '\0'; ++cursor) {
        if (*cursor == ' ' || *cursor == '\t' || *cursor == '"') {
            quote = 1;
            break;
        }
    }
    if (quote) {
        if (used + 1 >= command_len) {
            return -1;
        }
        command[used++] = '"';
        command[used] = '\0';
    }
    for (const char *cursor = arg; *cursor != '\0'; ++cursor) {
        if (*cursor == '"') {
            if (used + 2 >= command_len) {
                return -1;
            }
            command[used++] = '\\';
        }
        if (used + 1 >= command_len) {
            return -1;
        }
        command[used++] = *cursor;
        command[used] = '\0';
    }
    if (quote) {
        if (used + 1 >= command_len) {
            return -1;
        }
        command[used++] = '"';
        command[used] = '\0';
    }
    return 0;
}

#define CALDERA_MAX_CHILDREN 32
static HANDLE g_child_handles[CALDERA_MAX_CHILDREN];
static DWORD g_child_pids[CALDERA_MAX_CHILDREN];

int posix_spawnp(pid_t *pid, const char *file, const void *actions, const void *attr, char *const argv[], char *const envp[]) {
    char command[PATH_MAX * 4];
    STARTUPINFOA startup;
    PROCESS_INFORMATION info;
    int slot = -1;
    (void)actions;
    (void)attr;
    (void)envp;
    if (file == NULL || argv == NULL) {
        return -1;
    }
    command[0] = '\0';
    for (int i = 0; argv[i] != NULL; ++i) {
        if (append_arg(command, sizeof command, argv[i], i == 0) != 0) {
            return -1;
        }
    }
    for (int i = 0; i < CALDERA_MAX_CHILDREN; ++i) {
        if (g_child_handles[i] == NULL) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return -1;
    }
    memset(&startup, 0, sizeof startup);
    startup.cb = sizeof startup;
    memset(&info, 0, sizeof info);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &startup, &info)) {
        return -1;
    }
    CloseHandle(info.hThread);
    g_child_handles[slot] = info.hProcess;
    g_child_pids[slot] = info.dwProcessId;
    if (pid != NULL) {
        *pid = (pid_t)info.dwProcessId;
    }
    return 0;
}

int waitpid(pid_t pid, int *status, int options) {
    DWORD code = 1;
    (void)options;
    for (int i = 0; i < CALDERA_MAX_CHILDREN; ++i) {
        if (g_child_handles[i] != NULL && g_child_pids[i] == (DWORD)pid) {
            WaitForSingleObject(g_child_handles[i], INFINITE);
            GetExitCodeProcess(g_child_handles[i], &code);
            CloseHandle(g_child_handles[i]);
            g_child_handles[i] = NULL;
            g_child_pids[i] = 0;
            if (status != NULL) {
                *status = (int)code;
            }
            return pid;
        }
    }
    return -1;
}

int nanosleep(const struct timespec *req, struct timespec *rem) {
    DWORD ms;
    (void)rem;
    if (req == NULL) {
        return -1;
    }
    ms = (DWORD)(req->tv_sec * 1000 + req->tv_nsec / 1000000);
    Sleep(ms);
    return 0;
}

const char *caldera_tmp_dir(void) {
    static char dir[PATH_MAX];
    DWORD n;
    if (dir[0] != '\0') {
        return dir;
    }
    n = GetTempPathA((DWORD)sizeof dir, dir);
    if (n == 0 || n >= sizeof dir) {
        snprintf(dir, sizeof dir, ".");
        return dir;
    }
    while (n > 0 && (dir[n - 1] == '\\' || dir[n - 1] == '/')) {
        dir[--n] = '\0';
    }
    for (DWORD i = 0; i < n; ++i) {
        if (dir[i] == '\\') {
            dir[i] = '/';
        }
    }
    return dir;
}

const char *caldera_home_dir(void) {
    const char *home = getenv("HOME");
    if (home != NULL && home[0] != '\0') {
        return home;
    }
    home = getenv("USERPROFILE");
    if (home != NULL && home[0] != '\0') {
        return home;
    }
    return NULL;
}

#endif
