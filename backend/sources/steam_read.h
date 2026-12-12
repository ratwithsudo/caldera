#ifndef CALDERA_STEAM_READ_H
#define CALDERA_STEAM_READ_H

#ifdef __cplusplus
extern "C" {
#endif

/* Scan the Steam libraries on this machine into
 * $XDG_CONFIG_HOME/caldera/library (or ~/.config/caldera/library):
 * library.db plus images/posters, images/banners, images/logo, images/studio,
 * and images/backgrounds/<appid>/<image_id>.jpg.
 * Posters, banners, logos, and studio logos come from IGDB (IGDB_read.c) when
 * IGDB_CLIENT_ID and IGDB_CLIENT_SECRET are set, or /home/bark/CODESPACE/caldera/.env
 * contains them. The banner behind the grid is the darkest landscape IGDB screenshot,
 * unless a previous choice under images/backgrounds still exists.
 * The studio image is the developer company logo, or the publisher logo
 * when the developer has none.
 * Missing credentials or a missing image keep the Steam library cache
 * for that slot.
 * Returns 0 on success. */
int caldera_steam_sync(void);

/* Absolute path of library.db. Valid after caldera_steam_sync. */
const char *caldera_library_db_path(void);

#ifdef __cplusplus
}
#endif

#endif
