#include "proton_versions.h"

#include <QDir>
#include <QFile>
#include <QSet>

#include <algorithm>

namespace {

QString steamRoot() {
    const QString home = qEnvironmentVariable("HOME");
    if (home.isEmpty()) {
        return {};
    }
    const char *tails[] = {".steam/steam", ".steam/root", ".local/share/Steam"};
    for (const char *tail : tails) {
        const QString root = home + QLatin1Char('/') + QLatin1String(tail);
        if (QFile::exists(root + QStringLiteral("/steamapps/libraryfolders.vdf"))) {
            return root;
        }
    }
    return {};
}

QStringList libraryPaths(const QString &vdfPath) {
    QStringList paths;
    QFile file(vdfPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return paths;
    }
    const QString text = QString::fromUtf8(file.readAll());
    int from = 0;
    while (from < text.size()) {
        const int key = text.indexOf(QStringLiteral("\"path\""), from);
        if (key < 0) {
            break;
        }
        const int open = text.indexOf(QLatin1Char('"'), key + 6);
        if (open < 0) {
            break;
        }
        const int close = text.indexOf(QLatin1Char('"'), open + 1);
        if (close < 0) {
            break;
        }
        const QString path = text.mid(open + 1, close - open - 1);
        if (!path.isEmpty()) {
            paths.append(path);
        }
        from = close + 1;
    }
    return paths;
}

void collect(const QString &directory, QSet<QString> *names) {
    const QDir dir(directory);
    if (!dir.exists()) {
        return;
    }
    const QStringList entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        if (entry.contains(QStringLiteral("Proton"), Qt::CaseInsensitive)) {
            names->insert(entry);
        }
    }
}

} // namespace

ProtonVersions::ProtonVersions(QObject *parent) : QObject(parent) {}

int ProtonVersions::count() const {
    return m_names.size();
}

QString ProtonVersions::name(int index) const {
    if (index < 0 || index >= m_names.size()) {
        return {};
    }
    return m_names.at(index);
}

void ProtonVersions::refresh() {
    QSet<QString> found;
    const QString root = steamRoot();
    QStringList libraries;
    if (!root.isEmpty()) {
        libraries = libraryPaths(root + QStringLiteral("/steamapps/libraryfolders.vdf"));
        collect(root + QStringLiteral("/compatibilitytools.d"), &found);
    }
    for (const QString &library : libraries) {
        collect(library + QStringLiteral("/steamapps/common"), &found);
        collect(library + QStringLiteral("/compatibilitytools.d"), &found);
    }
    QStringList names(found.begin(), found.end());
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    if (names == m_names) {
        return;
    }
    m_names = names;
    emit versionsChanged();
}
