#ifndef CALDERA_LAUNCH_H
#define CALDERA_LAUNCH_H

/* Start a Steam game through the Steam client. Steam applies that game's
 * Proton or native runtime. Returns 0 when the client accepted the request. */
/* Start a custom game. An empty proton name runs the executable directly.
 * Otherwise the named Proton tool runs it with the saved arguments.
 * Returns 0 when the process was started. */

#ifdef __cplusplus
extern "C" {
#endif

int caldera_launch_steam(long long appid);
int caldera_launch_custom(const char *executable, const char *proton, const char *arguments, long long appid);
int caldera_game_running(long long appid, const char *executable);
int caldera_game_stop(long long appid, const char *executable);

/* Run a Windows setup file unattended. Inno Setup /SILENT skips every wizard
 * page, which also skips the FitGirl music page. The directory becomes the
 * install target through the prefix's Z: drive. Returns 0 when started. */
int caldera_manual_install(const char *setup, const char *proton, const char *directory, long long appid);
int caldera_manual_install_running(long long appid);
/* Stop the installer's process group once the game is unpacked, so FitGirl's
 * post-install QuickSFV and DirectX helpers do not linger. */
int caldera_manual_install_stop(long long appid);

#ifdef __cplusplus
}
#endif

#endif
