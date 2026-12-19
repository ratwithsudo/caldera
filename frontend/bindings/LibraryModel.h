#ifndef CALDERA_LIBRARY_MODEL_H
#define CALDERA_LIBRARY_MODEL_H

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVector>

class LibraryModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY libraryChanged)

public:
    explicit LibraryModel(QObject *parent = nullptr);

    int count() const;
    Q_INVOKABLE QString name(int index) const;
    Q_INVOKABLE QString executable(int index) const;
    Q_INVOKABLE QString protonName(int index) const;
    Q_INVOKABLE QString arguments(int index) const;
    Q_INVOKABLE bool setGameText(int index, const QString &column, const QString &value);
    Q_INVOKABLE void beginConfigEdit(int index);
    Q_INVOKABLE bool saveConfigEdit();
    Q_INVOKABLE void discardConfigEdit();
    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE QUrl poster(int index) const;
    Q_INVOKABLE QUrl banner(int index) const;
    Q_INVOKABLE QUrl logo(int index) const;
    Q_INVOKABLE QUrl studio(int index) const;
    Q_INVOKABLE int backgroundCount(int index) const;
    Q_INVOKABLE QUrl background(int index, int image) const;
    Q_INVOKABLE int backgroundIndex(int index) const;
    Q_INVOKABLE void selectBackground(int index, int image);
    Q_INVOKABLE bool addBackground(int index, const QUrl &url);
    Q_INVOKABLE int posterCount(int index) const;
    Q_INVOKABLE QUrl posterAt(int index, int image) const;
    Q_INVOKABLE int posterIndex(int index) const;
    Q_INVOKABLE void selectPoster(int index, int image);
    Q_INVOKABLE bool addPoster(int index, const QUrl &url);
    Q_INVOKABLE int logoCount(int index) const;
    Q_INVOKABLE QUrl logoAt(int index, int image) const;
    Q_INVOKABLE int logoIndex(int index) const;
    Q_INVOKABLE void selectLogo(int index, int image);
    Q_INVOKABLE bool addLogo(int index, const QUrl &url);
    Q_INVOKABLE QString imageResolution(const QUrl &url) const;
    Q_INVOKABLE void prefetchArt(qint64 igdbId);
    Q_INVOKABLE void cancelArt();
    Q_INVOKABLE int addManual(const QString &name, const QString &executable, const QString &proton, const QString &arguments, qint64 igdbId);
    Q_INVOKABLE bool removeGame(int index);
    Q_INVOKABLE bool hasExecutable(int index) const;
    Q_INVOKABLE bool setExecutable(int index, const QString &path);
    Q_INVOKABLE qint64 appid(int index) const;
    Q_INVOKABLE bool unpackSetup(int index, const QString &setup, const QString &proton, const QString &directory);
    Q_INVOKABLE bool unpackActive(int index) const;
    Q_INVOKABLE double unpackProgress(int index) const;
    Q_INVOKABLE void finishInstalls();
    Q_INVOKABLE bool play(int index);
    Q_INVOKABLE bool running(int index) const;
    Q_INVOKABLE bool anyRunning() const;
    Q_INVOKABLE bool stop(int index);
    Q_INVOKABLE bool stopRunning();

signals:
    void libraryChanged();
    void bannerChanged(int index);
    void posterChanged(int index);
    void logoChanged(int index);
    void imagesChanged();

private:
    struct Entry {
        qint64 appid = 0;
        QString name;
        QString poster;
        QString banner;
        QString logo;
        QString studio;
        QString executable;
        QString proton;
        QString arguments;
        QVector<QString> backgrounds;
        QVector<QString> posters;
        QVector<QString> logos;
    };

    void reload();
    bool selectPath(int index, int image, const QVector<QString> &images, QString Entry::*field, const char *column, void (LibraryModel::*changed)(int));
    QString importImage(qint64 appid, const QString &folder, const QUrl &url) const;

    const Entry *entry(int index) const;
    Entry *mutableEntry(int index);
    bool configEditing(int index) const;
    bool writeGame(const Entry &game);
    static QUrl fileUrl(const QString &path);

    void beginVerify(qint64 appid);
    void finishVerify(qint64 appid, bool ok, const QString &detail);
    void clearExecutable(qint64 appid);
    static void notify(const QString &title, const QString &body, bool error);
    void ingestArt();
    void refreshImages(Entry &game);

    struct Pending {
        QString directory;
        QString setup;
        QString name;
        qint64 startedMs = 0;
        bool verifying = false;
    };

    QVector<Entry> m_games;
    QHash<qint64, Pending> m_pending;
    bool m_configEditing = false;
    qint64 m_configAppid = 0;
    Entry m_configSnapshot;
    QStringList m_configImported;
    QTimer m_artTimer;
    qint64 m_artAppid = 0;
    qint64 m_artIgdb = 0;
    QDateTime m_artPosterStamp;
    QDateTime m_artBannerStamp;
    QDateTime m_artLogoStamp;
};

#endif
