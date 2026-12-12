#ifndef CALDERA_IGDB_READ_H
#define CALDERA_IGDB_READ_H

#include "sources/library_game.h"

#include <stddef.h>

/* Replace Steam art paths with IGDB covers, the darkest landscape screenshot,
 * the preferred logo, and the developer (or publisher) studio logo.
 * When backgrounds_root is set, each kept screenshot is also stored at
 * backgrounds_root/<appid>/<image_id>.jpg and banner_src points at the darkest.
 * Slots with no IGDB image keep the path already in the game record.
 * Missing credentials leave every path unchanged. */
void caldera_igdb_fill(struct game *games, size_t count, const char *backgrounds_root);

struct caldera_igdb_title {
    long long id;
    int year;
    char name[192];
    char studio[128];
    char cover[64];
};

#ifdef __cplusplus
extern "C" {
#endif

/* Fuzzy-search IGDB game titles. Writes up to capacity matches.
 * year is 0 when IGDB has no release date. studio and cover may be empty.
 * Returns the number written, 0 when the query is empty, or -1 on failure. */
int caldera_igdb_search_titles(const char *query, struct caldera_igdb_title *out, size_t capacity);

/* Download one IGDB cover into /tmp/caldera-igdb-covers/<image_id>.jpg.
 * Reuses the file when it is already there. Returns 0 and writes dest. */
int caldera_igdb_fetch_cover(const char *image_id, char *dest, size_t dest_len);

/* Download the cover, artworks, darkest landscape screenshot, and every logo for
 * one IGDB game. The preferred logo and cover stay in logo_src and poster_src.
 * Every logo, cover, and artwork is also stored under the library choices
 * folders when backgrounds_root is set. Returns 0 when the game query succeeds,
 * even if an image is missing, or -1 when the query fails. */
int caldera_igdb_fetch_art(long long igdb_id, struct game *game, const char *backgrounds_root);

#ifdef __cplusplus
}
#endif

#endif
