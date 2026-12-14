#ifndef CALDERA_GAMEPAD_H
#define CALDERA_GAMEPAD_H

#include <QObject>

class QSocketNotifier;
class QTimer;
struct caldera_dualsense;

class Gamepad : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(qreal stickX READ stickX NOTIFY stickChanged)
    Q_PROPERTY(qreal stickY READ stickY NOTIFY stickChanged)

public:
    explicit Gamepad(QObject *parent = nullptr);
    ~Gamepad() override;

    bool active() const;
    void setActive(bool active);
    qreal stickX() const;
    qreal stickY() const;

signals:
    void activeChanged();
    void stickChanged();
    void left();
    void right();
    void up();
    void down();
    void triangle();
    void square();
    void cross();
    void circle();
    void circleHeld();
    void l1();
    void r1();
    void createPressed();

private:
    void ensureOpen();
    void closeDevice();
    void readEvents();
    static void onKey(int key, void *user);
    static void onStick(int x, int y, void *user);

    struct caldera_dualsense *m_pad = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_reconnect = nullptr;
    QTimer *m_circleHold = nullptr;
    bool m_active = false;
    qreal m_stickX = 0;
    qreal m_stickY = 0;
    static void onCircle(int down, void *user);
};

#endif
