#ifndef CALDERA_INPUTCONTROLS_H
#define CALDERA_INPUTCONTROLS_H

#include <QFont>
#include <QObject>
#include <QString>

class QTimer;
struct _SDL_GameController;
typedef struct _SDL_GameController SDL_GameController;

class InputControls : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(qreal stickX READ stickX NOTIFY stickChanged)
    Q_PROPERTY(qreal stickY READ stickY NOTIFY stickChanged)
    Q_PROPERTY(bool l1Held READ l1Held NOTIFY l1HeldChanged)
    Q_PROPERTY(qreal battery READ battery NOTIFY batteryChanged)
    Q_PROPERTY(QString pad READ pad NOTIFY padChanged)
    Q_PROPERTY(bool keyboard READ keyboard NOTIFY keyboardChanged)

public:
    explicit InputControls(QObject *parent = nullptr);
    ~InputControls() override;

    bool active() const;
    void setActive(bool active);
    qreal stickX() const;
    qreal stickY() const;
    bool l1Held() const;
    qreal battery() const;
    QString pad() const;
    bool keyboard() const;
    Q_INVOKABLE QFont iconFont(int pixelSize) const;

signals:
    void activeChanged();
    void stickChanged();
    void l1HeldChanged();
    void batteryChanged();
    void padChanged();
    void keyboardChanged();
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
    void r2();
    void createPressed();
    void optionsPressed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void poll();
    void openFirst();
    void closePad();
    void button(int button, bool pressed);
    void axis(int axis, int value);
    void updateBattery();
    void setKind(const QString &kind);
    void setKeyboard(bool keyboard);
    bool textHasFocus() const;

    SDL_GameController *m_pad = nullptr;
    int m_instance = -1;
    QTimer *m_poll = nullptr;
    QTimer *m_circleHold = nullptr;
    bool m_ready = false;
    bool m_active = false;
    int m_rawX = 0;
    int m_rawY = 0;
    qreal m_stickX = 0;
    qreal m_stickY = 0;
    bool m_l1Held = false;
    bool m_r2Down = false;
    qreal m_battery = 0;
    int m_batteryTick = 0;
    QString m_kind;
    bool m_keyboard = true;
    bool m_cursorHidden = false;
};

#endif
