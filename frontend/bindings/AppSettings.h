#ifndef CALDERA_APP_SETTINGS_H
#define CALDERA_APP_SETTINGS_H

#include <QJsonObject>
#include <QObject>
#include <QString>

class AppSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(int gridSize READ gridSize WRITE setGridSize NOTIFY gridSizeChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY fontSizeChanged)
    Q_PROPERTY(int animationDuration READ animationDuration WRITE setAnimationDuration NOTIFY animationDurationChanged)
    Q_PROPERTY(int animationDelay READ animationDelay WRITE setAnimationDelay NOTIFY animationDelayChanged)
    Q_PROPERTY(QString gameFolder READ gameFolder WRITE setGameFolder NOTIFY gameFolderChanged)
    Q_PROPERTY(QString proton READ proton WRITE setProton NOTIFY protonChanged)
    Q_PROPERTY(QString igdbClientId READ igdbClientId WRITE setIgdbClientId NOTIFY igdbClientIdChanged)
    Q_PROPERTY(QString igdbClientSecret READ igdbClientSecret WRITE setIgdbClientSecret NOTIFY igdbClientSecretChanged)
    Q_PROPERTY(bool devGrid READ devGrid WRITE setDevGrid NOTIFY devGridChanged)

public:
    explicit AppSettings(QString defaultsPath, QObject *parent = nullptr);

    bool fullscreen() const;
    void setFullscreen(bool fullscreen);
    int gridSize() const;
    void setGridSize(int gridSize);
    int fontSize() const;
    void setFontSize(int fontSize);
    int animationDuration() const;
    void setAnimationDuration(int animationDuration);
    int animationDelay() const;
    void setAnimationDelay(int animationDelay);
    QString gameFolder() const;
    void setGameFolder(const QString &gameFolder);
    QString proton() const;
    void setProton(const QString &proton);
    QString igdbClientId() const;
    void setIgdbClientId(const QString &igdbClientId);
    QString igdbClientSecret() const;
    void setIgdbClientSecret(const QString &igdbClientSecret);
    bool devGrid() const;
    void setDevGrid(bool devGrid);
    Q_INVOKABLE void beginEdit();
    Q_INVOKABLE void save();
    Q_INVOKABLE void discard();

signals:
    void fullscreenChanged();
    void gridSizeChanged();
    void fontSizeChanged();
    void animationDurationChanged();
    void animationDelayChanged();
    void gameFolderChanged();
    void protonChanged();
    void igdbClientIdChanged();
    void igdbClientSecretChanged();
    void devGridChanged();

private:
    QJsonObject readObject(const QString &path) const;
    QJsonObject merge(const QJsonObject &defaults, const QJsonObject &saved) const;
    void load();
    void writeFile();
    void applyValues(const QJsonObject &values);

    QString m_defaultsPath;
    QString m_userPath;
    QJsonObject m_values;
    QJsonObject m_committed;
    bool m_fullscreen = false;
    int m_gridSize = 50;
    int m_fontSize = 14;
    int m_animationDuration = 400;
    int m_animationDelay = 500;
    QString m_gameFolder;
    QString m_proton;
    QString m_igdbClientId;
    QString m_igdbClientSecret;
    bool m_devGrid = true;
    bool m_committedFullscreen = false;
    int m_committedGridSize = 50;
    int m_committedFontSize = 14;
    int m_committedAnimationDuration = 400;
    int m_committedAnimationDelay = 500;
    QString m_committedGameFolder;
    QString m_committedProton;
    QString m_committedIgdbClientId;
    QString m_committedIgdbClientSecret;
    bool m_committedDevGrid = true;
};

#endif
