#include "Gamepad.h"

#include "input/dualsense_keyhandler.h"

#include <QSocketNotifier>
#include <QTimer>

#include <algorithm>
#include <cmath>

Gamepad::Gamepad(QObject *parent) : QObject(parent) {
    m_reconnect = new QTimer(this);
    m_reconnect->setInterval(1000);
    connect(m_reconnect, &QTimer::timeout, this, &Gamepad::ensureOpen);
    m_reconnect->start();
    m_circleHold = new QTimer(this);
    m_circleHold->setSingleShot(true);
    m_circleHold->setInterval(3000);
    connect(m_circleHold, &QTimer::timeout, this, [this] { emit circleHeld(); });
    ensureOpen();
}

Gamepad::~Gamepad() {
    closeDevice();
}

bool Gamepad::active() const {
    return m_active;
}

qreal Gamepad::stickX() const {
    return m_stickX;
}

qreal Gamepad::stickY() const {
    return m_stickY;
}

void Gamepad::setActive(bool active) {
    if (m_active == active) {
        return;
    }
    m_active = active;
    if (!m_active && m_circleHold != nullptr) {
        m_circleHold->stop();
    }
    emit activeChanged();
}

void Gamepad::ensureOpen() {
    if (m_pad != nullptr) {
        return;
    }
    m_pad = caldera_dualsense_open();
    if (m_pad == nullptr) {
        return;
    }
    caldera_dualsense_watch_circle(m_pad, &Gamepad::onCircle, this);
    caldera_dualsense_watch_stick(m_pad, &Gamepad::onStick, this);
    m_notifier = new QSocketNotifier(caldera_dualsense_fd(m_pad), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this] { readEvents(); });
}

void Gamepad::closeDevice() {
    delete m_notifier;
    m_notifier = nullptr;
    caldera_dualsense_close(m_pad);
    m_pad = nullptr;
}

void Gamepad::readEvents() {
    if (caldera_dualsense_pump(m_pad, &Gamepad::onKey, this) < 0) {
        closeDevice();
    }
}

void Gamepad::onStick(int x, int y, void *user) {
    auto *self = static_cast<Gamepad *>(user);
    const qreal nx = std::clamp(x / 32767.0, -1.0, 1.0);
    const qreal ny = std::clamp(y / 32767.0, -1.0, 1.0);
    if (std::abs(nx - self->m_stickX) < 0.001 && std::abs(ny - self->m_stickY) < 0.001) {
        return;
    }
    self->m_stickX = nx;
    self->m_stickY = ny;
    emit self->stickChanged();
}

void Gamepad::onCircle(int down, void *user) {
    auto *self = static_cast<Gamepad *>(user);
    if (!self->m_active) {
        self->m_circleHold->stop();
        return;
    }
    if (down) {
        self->m_circleHold->start();
    } else {
        self->m_circleHold->stop();
    }
}

void Gamepad::onKey(int key, void *user) {
    auto *self = static_cast<Gamepad *>(user);
    switch (key) {
    case CALDERA_DS_LEFT:
        emit self->left();
        break;
    case CALDERA_DS_RIGHT:
        emit self->right();
        break;
    case CALDERA_DS_UP:
        emit self->up();
        break;
    case CALDERA_DS_DOWN:
        emit self->down();
        break;
    case CALDERA_DS_TRIANGLE:
        emit self->triangle();
        break;
    case CALDERA_DS_SQUARE:
        emit self->square();
        break;
    case CALDERA_DS_CROSS:
        emit self->cross();
        break;
    case CALDERA_DS_CIRCLE:
        emit self->circle();
        break;
    case CALDERA_DS_L1:
        emit self->l1();
        break;
    case CALDERA_DS_R1:
        emit self->r1();
        break;
    case CALDERA_DS_CREATE:
        emit self->createPressed();
        break;
    default:
        break;
    }
}
