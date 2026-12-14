#include "input/dualsense_keyhandler.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct caldera_dualsense {
    int fd;
    int hat_x_axis;
    int hat_y_axis;
    int hat_x;
    int hat_y;
    int stick_x_axis;
    int stick_y_axis;
    int stick_x;
    int stick_y;
    void (*on_stick)(int x, int y, void *user);
    void *stick_user;
    int triangle;
    int square;
    int cross;
    int circle;
    int l1;
    int r1;
    int create;
    int triangle_down;
    int square_down;
    int cross_down;
    int circle_down;
    int l1_down;
    int r1_down;
    int create_down;
    void (*on_circle)(int down, void *user);
    void *circle_user;
};

static const int k_hat_threshold = 16000;

static int hat_direction(int16_t value) {
    if (value < -k_hat_threshold) {
        return -1;
    }
    if (value > k_hat_threshold) {
        return 1;
    }
    return 0;
}

static void emit_edge(void (*on_key)(int key, void *user), void *user, int key) {
    if (on_key != NULL) {
        on_key(key, user);
    }
}

static void handle_hat(struct caldera_dualsense *pad, int axis, int direction, int initial, void (*on_key)(int key, void *user), void *user) {
    int *current = axis == pad->hat_x_axis ? &pad->hat_x : &pad->hat_y;
    if (!initial && direction != *current) {
        if (axis == pad->hat_x_axis && direction < 0) {
            emit_edge(on_key, user, CALDERA_DS_LEFT);
        } else if (axis == pad->hat_x_axis && direction > 0) {
            emit_edge(on_key, user, CALDERA_DS_RIGHT);
        } else if (axis == pad->hat_y_axis && direction < 0) {
            emit_edge(on_key, user, CALDERA_DS_UP);
        } else if (axis == pad->hat_y_axis && direction > 0) {
            emit_edge(on_key, user, CALDERA_DS_DOWN);
        }
    }
    *current = direction;
}

static void handle_button(int down, int initial, int *was_down, int key, void (*on_key)(int key, void *user), void *user) {
    if (!initial && down && !*was_down) {
        emit_edge(on_key, user, key);
    }
    *was_down = down;
}

struct caldera_dualsense *caldera_dualsense_open(void) {
    for (int index = 0; index < 32; index++) {
        char path[64];
        snprintf(path, sizeof path, "/dev/input/js%d", index);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }

        char name[128] = {0};
        if (ioctl(fd, JSIOCGNAME(sizeof name), name) < 0 || strstr(name, "DualSense") == NULL) {
            close(fd);
            continue;
        }

        uint8_t axes = 0;
        uint8_t map[ABS_CNT] = {0};
        if (ioctl(fd, JSIOCGAXES, &axes) < 0 || ioctl(fd, JSIOCGAXMAP, map) < 0) {
            close(fd);
            continue;
        }

        int hat_x = -1;
        int hat_y = -1;
        int stick_x = -1;
        int stick_y = -1;
        for (uint8_t axis = 0; axis < axes; axis++) {
            if (map[axis] == ABS_HAT0X) {
                hat_x = axis;
            } else if (map[axis] == ABS_HAT0Y) {
                hat_y = axis;
            } else if (map[axis] == ABS_X) {
                stick_x = axis;
            } else if (map[axis] == ABS_Y) {
                stick_y = axis;
            }
        }
        if (hat_x < 0 || hat_y < 0) {
            close(fd);
            continue;
        }

        int triangle = -1;
        int square = -1;
        int cross = -1;
        int circle = -1;
        int l1 = -1;
        int r1 = -1;
        int create = -1;
        uint8_t button_count = 0;
        uint16_t button_map[KEY_MAX - BTN_MISC + 1] = {0};
        if (ioctl(fd, JSIOCGBUTTONS, &button_count) >= 0 && ioctl(fd, JSIOCGBTNMAP, button_map) >= 0) {
            for (uint8_t button = 0; button < button_count; button++) {
                if (button_map[button] == BTN_NORTH) {
                    triangle = button;
                } else if (button_map[button] == BTN_WEST) {
                    square = button;
                } else if (button_map[button] == BTN_SOUTH) {
                    cross = button;
                } else if (button_map[button] == BTN_EAST) {
                    circle = button;
                } else if (button_map[button] == BTN_TL) {
                    l1 = button;
                } else if (button_map[button] == BTN_TR) {
                    r1 = button;
                } else if (button_map[button] == BTN_SELECT) {
                    create = button;
                }
            }
        }

        struct caldera_dualsense *pad = calloc(1, sizeof *pad);
        if (pad == NULL) {
            close(fd);
            return NULL;
        }
        pad->fd = fd;
        pad->hat_x_axis = hat_x;
        pad->hat_y_axis = hat_y;
        pad->stick_x_axis = stick_x;
        pad->stick_y_axis = stick_y;
        pad->triangle = triangle;
        pad->square = square;
        pad->cross = cross;
        pad->circle = circle;
        pad->l1 = l1;
        pad->r1 = r1;
        pad->create = create;
        return pad;
    }
    return NULL;
}

void caldera_dualsense_close(struct caldera_dualsense *pad) {
    if (pad == NULL) {
        return;
    }
    if (pad->fd >= 0) {
        close(pad->fd);
    }
    free(pad);
}

int caldera_dualsense_fd(const struct caldera_dualsense *pad) {
    return pad == NULL ? -1 : pad->fd;
}

void caldera_dualsense_watch_stick(struct caldera_dualsense *pad, void (*on_stick)(int x, int y, void *user), void *user) {
    if (pad == NULL) {
        return;
    }
    pad->on_stick = on_stick;
    pad->stick_user = user;
}

void caldera_dualsense_watch_circle(struct caldera_dualsense *pad, void (*on_circle)(int down, void *user), void *user) {
    if (pad == NULL) {
        return;
    }
    pad->on_circle = on_circle;
    pad->circle_user = user;
}

int caldera_dualsense_pump(struct caldera_dualsense *pad, void (*on_key)(int key, void *user), void *user) {
    if (pad == NULL || pad->fd < 0) {
        return -1;
    }

    for (;;) {
        struct js_event event;
        ssize_t read_count = read(pad->fd, &event, sizeof event);
        if (read_count == (ssize_t)sizeof event) {
            int initial = (event.type & JS_EVENT_INIT) != 0;
            uint8_t type = event.type & ~JS_EVENT_INIT;
            if (type == JS_EVENT_AXIS && (event.number == pad->stick_x_axis || event.number == pad->stick_y_axis)) {
                if (event.number == pad->stick_x_axis) {
                    pad->stick_x = event.value;
                } else {
                    pad->stick_y = event.value;
                }
                if (pad->on_stick != NULL) {
                    pad->on_stick(pad->stick_x, pad->stick_y, pad->stick_user);
                }
            } else if (type == JS_EVENT_AXIS && (event.number == pad->hat_x_axis || event.number == pad->hat_y_axis)) {
                handle_hat(pad, event.number, hat_direction(event.value), initial, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->triangle) {
                handle_button(event.value != 0, initial, &pad->triangle_down, CALDERA_DS_TRIANGLE, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->square) {
                handle_button(event.value != 0, initial, &pad->square_down, CALDERA_DS_SQUARE, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->cross) {
                handle_button(event.value != 0, initial, &pad->cross_down, CALDERA_DS_CROSS, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->l1) {
                handle_button(event.value != 0, initial, &pad->l1_down, CALDERA_DS_L1, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->r1) {
                handle_button(event.value != 0, initial, &pad->r1_down, CALDERA_DS_R1, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->create) {
                handle_button(event.value != 0, initial, &pad->create_down, CALDERA_DS_CREATE, on_key, user);
            } else if (type == JS_EVENT_BUTTON && event.number == pad->circle) {
                int down = event.value != 0;
                int was = pad->circle_down;
                handle_button(down, initial, &pad->circle_down, CALDERA_DS_CIRCLE, on_key, user);
                if (!initial && down != was && pad->on_circle != NULL) {
                    pad->on_circle(down, pad->circle_user);
                }
            }
            continue;
        }
        if (read_count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return 0;
        }
        return -1;
    }
}
