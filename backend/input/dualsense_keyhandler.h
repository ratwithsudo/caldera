#ifndef CALDERA_DUALSENSE_KEYHANDLER_H
#define CALDERA_DUALSENSE_KEYHANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

enum caldera_dualsense_key {
    CALDERA_DS_LEFT = 0,
    CALDERA_DS_RIGHT,
    CALDERA_DS_UP,
    CALDERA_DS_DOWN,
    CALDERA_DS_TRIANGLE,
    CALDERA_DS_SQUARE,
    CALDERA_DS_CROSS,
    CALDERA_DS_CIRCLE,
    CALDERA_DS_L1,
    CALDERA_DS_R1,
    CALDERA_DS_CREATE
};

struct caldera_dualsense;

struct caldera_dualsense *caldera_dualsense_open(void);
void caldera_dualsense_close(struct caldera_dualsense *pad);
int caldera_dualsense_fd(const struct caldera_dualsense *pad);
int caldera_dualsense_pump(struct caldera_dualsense *pad, void (*on_key)(int key, void *user), void *user);
/* Circle is also reported on press and release so a hold can be timed. */
void caldera_dualsense_watch_circle(struct caldera_dualsense *pad, void (*on_circle)(int down, void *user), void *user);
/* Left stick, raw joystick units. Negative x is left, negative y is up. */
void caldera_dualsense_watch_stick(struct caldera_dualsense *pad, void (*on_stick)(int x, int y, void *user), void *user);

#ifdef __cplusplus
}
#endif

#endif
