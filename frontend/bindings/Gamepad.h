#ifndef CALDERA_GAMEPAD_H
#define CALDERA_GAMEPAD_H

#include <QObject>

class QSocketNotifier;
class QTimer;
struct caldera_dualsense;

class Gamepad : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit Gamepad(QObject *parent = nullptr);
    ~Gamepad() override;

    bool active() const;
    void setActive(bool active);

signals:
    void activeChanged();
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

private:
    void ensureOpen();
    void closeDevice();
    void readEvents();
    static void onKey(int key, void *user);

    struct caldera_dualsense *m_pad = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_reconnect = nullptr;
    QTimer *m_circleHold = nullptr;
    bool m_active = false;
    static void onCircle(int down, void *user);
};

#endif
