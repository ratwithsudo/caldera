#ifndef CALDERA_LIBRARY_MODEL_H
#define CALDERA_LIBRARY_MODEL_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

class LibraryModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count CONSTANT)

public:
    explicit LibraryModel(QObject *parent = nullptr);

    int count() const;
    Q_INVOKABLE QString name(int index) const;
    Q_INVOKABLE QUrl poster(int index) const;
    Q_INVOKABLE QUrl banner(int index) const;
    Q_INVOKABLE QUrl logo(int index) const;
    Q_INVOKABLE QUrl studio(int index) const;

private:
    struct Entry {
        QString name;
        QString poster;
        QString banner;
        QString logo;
        QString studio;
    };

    const Entry *entry(int index) const;
    static QUrl fileUrl(const QString &path);

    QVector<Entry> m_games;
};

#endif
