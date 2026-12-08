#include "gamepad.h"

#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include <fcntl.h>
#include <linux/input.h>
#include <linux/joystick.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {
constexpr int kHatThreshold = 16000;

int hatDirection(int16_t value) {
    if (value < -kHatThreshold) {
        return -1;
    }
    if (value > kHatThreshold) {
        return 1;
    }
    return 0;
}
}

Gamepad::Gamepad(QObject *parent) : QObject(parent) {
    m_reconnect = new QTimer(this);
    m_reconnect->setInterval(1000);
    connect(m_reconnect, &QTimer::timeout, this, &Gamepad::ensureOpen);
    m_reconnect->start();
    ensureOpen();
}

Gamepad::~Gamepad() {
    closeDevice();
}

void Gamepad::ensureOpen() {
    if (m_fd >= 0) {
        return;
    }

    for (int index = 0; index < 32; ++index) {
        const QByteArray path = QStringLiteral("/dev/input/js%1").arg(index).toUtf8();
        const int fd = ::open(path.constData(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }

        char name[128] = {};
        if (ioctl(fd, JSIOCGNAME(sizeof name), name) < 0 || std::strstr(name, "DualSense") == nullptr) {
            ::close(fd);
            continue;
        }

        uint8_t axes = 0;
        uint8_t map[ABS_CNT] = {};
        if (ioctl(fd, JSIOCGAXES, &axes) < 0 || ioctl(fd, JSIOCGAXMAP, map) < 0) {
            ::close(fd);
            continue;
        }

        int hatAxis = -1;
        for (uint8_t axis = 0; axis < axes; ++axis) {
            if (map[axis] == ABS_HAT0X) {
                hatAxis = axis;
                break;
            }
        }
        if (hatAxis < 0) {
            ::close(fd);
            continue;
        }

        m_fd = fd;
        m_hatAxis = hatAxis;
        m_hatX = 0;
        m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this] { readEvents(); });
        return;
    }
}

void Gamepad::closeDevice() {
    delete m_notifier;
    m_notifier = nullptr;
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
    m_hatAxis = -1;
    m_hatX = 0;
}

void Gamepad::readEvents() {
    while (m_fd >= 0) {
        js_event event{};
        const ssize_t readCount = ::read(m_fd, &event, sizeof event);
        if (readCount == sizeof event) {
            const bool initial = (event.type & JS_EVENT_INIT) != 0;
            const uint8_t type = event.type & ~JS_EVENT_INIT;
            if (type == JS_EVENT_AXIS && event.number == m_hatAxis) {
                handleHat(hatDirection(event.value), initial);
            }
            continue;
        }
        if (readCount < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return;
        }
        closeDevice();
        return;
    }
}

void Gamepad::handleHat(int direction, bool initial) {
    if (!initial && direction != m_hatX) {
        if (direction < 0) {
            emit left();
        } else if (direction > 0) {
            emit right();
        }
    }
    m_hatX = direction;
}
