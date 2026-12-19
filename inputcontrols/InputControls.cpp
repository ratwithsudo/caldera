#include "InputControls.h"

#include <SDL.h>
#include <SDL_gamecontroller.h>

#include <QTimer>

#include <algorithm>
#include <cmath>

InputControls::InputControls(QObject *parent) : QObject(parent) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
    m_ready = SDL_Init(SDL_INIT_GAMECONTROLLER) == 0;

    m_circleHold = new QTimer(this);
    m_circleHold->setSingleShot(true);
    m_circleHold->setInterval(3000);
    connect(m_circleHold, &QTimer::timeout, this, [this] { emit circleHeld(); });

    m_poll = new QTimer(this);
    m_poll->setInterval(8);
    connect(m_poll, &QTimer::timeout, this, &InputControls::poll);
    if (m_ready) {
        openFirst();
        m_poll->start();
    }
}

InputControls::~InputControls() {
    closePad();
    if (m_ready) {
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    }
}

bool InputControls::active() const {
    return m_active;
}

qreal InputControls::stickX() const {
    return m_stickX;
}

qreal InputControls::stickY() const {
    return m_stickY;
}

bool InputControls::l1Held() const {
    return m_l1Held;
}

qreal InputControls::battery() const {
    return m_battery;
}

void InputControls::setActive(bool active) {
    if (m_active == active) {
        return;
    }
    m_active = active;
    if (!m_active && m_circleHold != nullptr) {
        m_circleHold->stop();
    }
    emit activeChanged();
}

void InputControls::openFirst() {
    if (m_pad != nullptr) {
        return;
    }
    const int count = SDL_NumJoysticks();
    for (int index = 0; index < count; ++index) {
        if (!SDL_IsGameController(index)) {
            continue;
        }
        SDL_GameController *pad = SDL_GameControllerOpen(index);
        if (pad == nullptr) {
            continue;
        }
        m_pad = pad;
        m_instance = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
        m_batteryTick = 125;
        return;
    }
}

void InputControls::closePad() {
    if (m_circleHold != nullptr) {
        m_circleHold->stop();
    }
    if (m_pad != nullptr) {
        SDL_GameControllerClose(m_pad);
        m_pad = nullptr;
    }
    m_instance = -1;
    m_rawX = 0;
    m_rawY = 0;
    m_r2Down = false;
    if (m_stickX != 0 || m_stickY != 0) {
        m_stickX = 0;
        m_stickY = 0;
        emit stickChanged();
    }
    if (m_battery != 0) {
        m_battery = 0;
        emit batteryChanged();
    }
}

void InputControls::updateBattery() {
    qreal next = 0;
    if (m_pad != nullptr) {
        switch (SDL_JoystickCurrentPowerLevel(SDL_GameControllerGetJoystick(m_pad))) {
        case SDL_JOYSTICK_POWER_EMPTY:
            next = 0.05;
            break;
        case SDL_JOYSTICK_POWER_LOW:
            next = 0.25;
            break;
        case SDL_JOYSTICK_POWER_MEDIUM:
            next = 0.5;
            break;
        case SDL_JOYSTICK_POWER_FULL:
        case SDL_JOYSTICK_POWER_WIRED:
            next = 1.0;
            break;
        default:
            next = 0;
            break;
        }
    }
    if (std::abs(next - m_battery) < 0.001) {
        return;
    }
    m_battery = next;
    emit batteryChanged();
}

void InputControls::poll() {
    if (!m_ready) {
        return;
    }
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_CONTROLLERDEVICEADDED:
            if (m_pad == nullptr) {
                openFirst();
            }
            break;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (event.cdevice.which == m_instance) {
                closePad();
            }
            break;
        case SDL_CONTROLLERBUTTONDOWN:
            if (event.cbutton.which == m_instance) {
                button(event.cbutton.button, true);
            }
            break;
        case SDL_CONTROLLERBUTTONUP:
            if (event.cbutton.which == m_instance) {
                button(event.cbutton.button, false);
            }
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (event.caxis.which == m_instance) {
                axis(event.caxis.axis, event.caxis.value);
            }
            break;
        default:
            break;
        }
    }
    if (m_pad == nullptr) {
        openFirst();
    }
    if (++m_batteryTick >= 125) {
        m_batteryTick = 0;
        updateBattery();
    }
}

void InputControls::button(int id, bool pressed) {
    if (id == SDL_CONTROLLER_BUTTON_B) {
        if (m_active) {
            if (pressed) {
                m_circleHold->start();
            } else {
                m_circleHold->stop();
            }
        } else {
            m_circleHold->stop();
        }
    }
    if (id == SDL_CONTROLLER_BUTTON_LEFTSHOULDER && m_l1Held != pressed) {
        m_l1Held = pressed;
        emit l1HeldChanged();
    }
    if (!pressed) {
        return;
    }
    switch (id) {
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
        emit left();
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        emit right();
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
        emit up();
        break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
        emit down();
        break;
    case SDL_CONTROLLER_BUTTON_Y:
        emit triangle();
        break;
    case SDL_CONTROLLER_BUTTON_X:
        emit square();
        break;
    case SDL_CONTROLLER_BUTTON_A:
        emit cross();
        break;
    case SDL_CONTROLLER_BUTTON_B:
        emit circle();
        break;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        emit l1();
        break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
        emit r1();
        break;
    case SDL_CONTROLLER_BUTTON_BACK:
        emit createPressed();
        break;
    case SDL_CONTROLLER_BUTTON_START:
        emit optionsPressed();
        break;
    default:
        break;
    }
}

void InputControls::axis(int id, int value) {
    if (id == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        const bool down = value > 16000;
        if (down && !m_r2Down) {
            emit r2();
        }
        m_r2Down = down;
        return;
    }
    if (id == SDL_CONTROLLER_AXIS_LEFTX) {
        m_rawX = value;
    } else if (id == SDL_CONTROLLER_AXIS_LEFTY) {
        m_rawY = value;
    } else {
        return;
    }
    const qreal nx = std::clamp(m_rawX / 32767.0, -1.0, 1.0);
    const qreal ny = std::clamp(m_rawY / 32767.0, -1.0, 1.0);
    if (std::abs(nx - m_stickX) < 0.001 && std::abs(ny - m_stickY) < 0.001) {
        return;
    }
    m_stickX = nx;
    m_stickY = ny;
    emit stickChanged();
}
