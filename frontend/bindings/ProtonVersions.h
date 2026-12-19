#ifndef CALDERA_PROTON_VERSIONS_H
#define CALDERA_PROTON_VERSIONS_H

#include <QObject>
#include <QString>
#include <QStringList>

class ProtonVersions : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY versionsChanged)

public:
    explicit ProtonVersions(QObject *parent = nullptr);

    int count() const;
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString name(int index) const;
    Q_INVOKABLE QString latest() const;
    Q_INVOKABLE int indexOf(const QString &name) const;

signals:
    void versionsChanged();

private:
    QStringList m_names;
};

#endif
