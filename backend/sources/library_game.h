#ifndef CALDERA_LIBRARY_GAME_H
#define CALDERA_LIBRARY_GAME_H

#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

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

#endif
