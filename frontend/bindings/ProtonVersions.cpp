#include "ProtonVersions.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QtGlobal>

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

namespace {
int compareKeys(const QList<int> &a, const QList<int> &b) {
    const int count = qMax(a.size(), b.size());
    for (int i = 0; i < count; ++i) {
        const int left = i < a.size() ? a.at(i) : 0;
        const int right = i < b.size() ? b.at(i) : 0;
        if (left != right) {
            return left - right;
        }
    }
    return 0;
}
} // namespace

QString ProtonVersions::latest() const {
    QString best;
    QList<int> bestKey;
    int bestRank = -1;
    const QRegularExpression digits(QStringLiteral("(\\d+)"));
    for (const QString &name : m_names) {
        const bool ge = name.contains(QStringLiteral("GE-Proton"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Proton-GE"), Qt::CaseInsensitive);
        const bool experimental = name.contains(QStringLiteral("Experimental"), Qt::CaseInsensitive);
        const int rank = ge ? 2 : experimental ? 1 : 0;
        QList<int> key;
        auto it = digits.globalMatch(name);
        while (it.hasNext()) {
            key.append(it.next().captured(1).toInt());
        }
        const int keyCmp = compareKeys(key, bestKey);
        const bool better = best.isEmpty()
            || rank > bestRank
            || (rank == bestRank && keyCmp > 0)
            || (rank == bestRank && keyCmp == 0
                && name.compare(best, Qt::CaseInsensitive) > 0);
        if (!better) {
            continue;
        }
        best = name;
        bestKey = key;
        bestRank = rank;
    }
    return best;
}

int ProtonVersions::indexOf(const QString &name) const {
    return m_names.indexOf(name);
}

void ProtonVersions::refresh() {
#ifdef Q_OS_WIN
    if (!m_names.isEmpty()) {
        m_names.clear();
        emit versionsChanged();
    }
    return;
#endif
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
