#ifndef CALDERA_MANUAL_ADD_H
#define CALDERA_MANUAL_ADD_H

#include <stddef.h>

/* Insert one custom game into library.db.
 * The next Steam sync deletes every games row, including this one.
 * Name is required. Executable, proton, and arguments may be empty.
 * igdb_id 0 skips art. A positive id stores whatever IGDB art is already staged.
 * Returns 0 and writes a negative appid, or -1 when the row is not written. */

#ifdef __cplusplus
extern "C" {
#endif

int caldera_manual_add(const char *name, const char *executable, const char *proton, const char *arguments, long long igdb_id, long long *appid_out);

/* Copy newly staged IGDB art into the library and update the game row.
 * Empty poster, banner, or logo outputs mean that file is not ready yet. */
int caldera_manual_apply_art(long long appid, long long igdb_id, char *poster, size_t poster_len, char *banner, size_t banner_len, char *logo, size_t logo_len);

/* Pick the largest game executable under a fresh install directory, skipping
 * setup, uninstall, and redistributable helpers. Returns 0 and writes out. */
int caldera_find_setup_executable(const char *directory, char *out, size_t out_len);

/* Point an existing custom game at an executable. Returns 0 on success. */
int caldera_manual_set_executable(long long appid, const char *executable);

#ifdef __cplusplus
}
#endif

#endif
