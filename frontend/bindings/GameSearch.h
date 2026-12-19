#ifndef CALDERA_GAME_SEARCH_H
#define CALDERA_GAME_SEARCH_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

class GameSearch : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY resultsChanged)
    Q_PROPERTY(int focusedIndex READ focusedIndex NOTIFY focusedIndexChanged)
    Q_PROPERTY(int posterRevision READ posterRevision NOTIFY posterRevisionChanged)

public:
    static constexpr int kResultCap = 12;

    explicit GameSearch(QObject *parent = nullptr);

    int count() const;
    int focusedIndex() const;
    int posterRevision() const;
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE qint64 gameId(int index) const;
    Q_INVOKABLE QString title(int index) const;
    Q_INVOKABLE int year(int index) const;
    Q_INVOKABLE QString studio(int index) const;
    Q_INVOKABLE QUrl poster(int index) const;
    Q_INVOKABLE void moveFocus(int delta);
    Q_INVOKABLE void requestPoster(int index);

signals:
    void resultsChanged();
    void focusedIndexChanged();
    void posterRevisionChanged();

private:
    struct Hit {
        qint64 id = 0;
        int year = 0;
        QString name;
        QString studio;
        QString coverId;
        QString poster;
        bool fetching = false;
    };

    void prefetchPosters();
    bool posterBusy() const;

    int m_request = 0;
    int m_focused = 0;
    int m_posterRevision = 0;
    QVector<Hit> m_hits;
};

#endif
