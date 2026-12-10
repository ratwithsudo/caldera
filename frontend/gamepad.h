#ifndef CALDERA_GAMEPAD_H
#define CALDERA_GAMEPAD_H

#include <QObject>

class QSocketNotifier;
class QTimer;

class Gamepad : public QObject {
    Q_OBJECT

public:
    explicit Gamepad(QObject *parent = nullptr);
    ~Gamepad() override;

signals:
    void left();
    void right();
    void triangle();

private:
    void ensureOpen();
    void closeDevice();
    void readEvents();
    void handleHat(int direction, bool initial);
    void handleTriangle(bool down, bool initial);

    int m_fd = -1;
    int m_hatAxis = -1;
    int m_hatX = 0;
    int m_triangleButton = -1;
    bool m_triangleDown = false;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_reconnect = nullptr;
};

#endif
