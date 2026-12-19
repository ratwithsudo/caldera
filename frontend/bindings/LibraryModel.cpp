#include "LibraryModel.h"

#include "sources/igdb/igdb_read.h"
#include "sources/launch.h"
#include "sources/manual_add.h"
#include "sources/steam/steam_read.h"

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QProcess>
#include <QTextStream>
#include <QTimer>

#include <limits.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#include <csignal>
#include <cstdio>
#include <thread>

#include <sqlite3.h>

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>

static QString processExeName(const PROCESSENTRY32W &entry) {
    return QString::fromWCharArray(entry.szExeFile);
}

static bool processMatches(const QString &needle) {
    const QString wanted = QFileInfo(needle).fileName().toLower();
    if (wanted.isEmpty()) {
        return false;
    }
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof entry;
    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (processExeName(entry).toLower() == wanted) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

static void killMatching(const QString &needle) {
    const QString wanted = QFileInfo(needle).fileName().toLower();
    if (wanted.isEmpty()) {
        return;
    }
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    PROCESSENTRY32W entry;
    entry.dwSize = sizeof entry;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (processExeName(entry).toLower() != wanted) {
                continue;
            }
            HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, entry.th32ProcessID);
            if (process != nullptr) {
                TerminateProcess(process, 1);
                CloseHandle(process);
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
}
#endif

static bool processNamed(const QString &name) {
#ifdef Q_OS_WIN
    return processMatches(name);
#else
    const QDir proc(QStringLiteral("/proc"));
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    const QByteArray needle = name.toUtf8().toLower();
    for (const QString &pid : pids) {
        bool numeric = false;
        pid.toLongLong(&numeric);
        if (!numeric) {
            continue;
        }
        QFile cmdline(QStringLiteral("/proc/") + pid + QStringLiteral("/cmdline"));
        if (cmdline.open(QIODevice::ReadOnly) && cmdline.readAll().toLower().contains(needle)) {
            return true;
        }
    }
    return false;
#endif
}

/* Every Proton window for a custom game shares the class steam_app_<appid>,
 * including FitGirl's setup and its helper popups. Hide that class while the
 * unpacker runs, then re-enable it so the real game is visible. */
static void setInstallerWindowsHidden(bool hidden) {
    const QString code = hidden
        ? QStringLiteral("caldera_install_hide = hl.window_rule({ name = \"caldera-install-hide\", match = { class = \"^steam_app_-[0-9]+$\" }, opacity = 0.0, no_initial_focus = true, float = true })")
        : QStringLiteral("if caldera_install_hide then caldera_install_hide:set_enabled(false); caldera_install_hide = nil end");
    QProcess::startDetached(QStringLiteral("hyprctl"), {QStringLiteral("eval"), code});
}

static QStringList setupNeedles(const QString &setup) {
    QStringList needles;
    if (setup.isEmpty()) {
        return needles;
    }
    needles.append(setup);
    QString windows = setup;
    windows.replace(QLatin1Char('/'), QLatin1Char('\\'));
    windows.prepend(QStringLiteral("Z:"));
    needles.append(windows);
    return needles;
}

/* The proton wrapper exits as soon as Wine takes over, so the Windows setup
 * process itself is the only reliable "still installing" signal. */
static bool installProcessRunning(const QString &setup) {
    const QStringList needles = setupNeedles(setup);
    if (needles.isEmpty()) {
        return false;
    }
#ifdef Q_OS_WIN
    return processMatches(setup);
#else
    const QDir proc(QStringLiteral("/proc"));
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : pids) {
        bool numeric = false;
        pid.toLongLong(&numeric);
        if (!numeric) {
            continue;
        }
        QFile cmdline(QStringLiteral("/proc/") + pid + QStringLiteral("/cmdline"));
        if (!cmdline.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QString line = QString::fromLocal8Bit(cmdline.readAll()).toLower();
        for (const QString &needle : needles) {
            if (line.contains(needle.toLower())) {
                return true;
            }
        }
    }
    return false;
#endif
}

static void killProcessesForSetup(const QString &setup) {
    const QStringList needles = setupNeedles(setup);
    if (needles.isEmpty()) {
        return;
    }
#ifdef Q_OS_WIN
    killMatching(setup);
#else
    const QDir proc(QStringLiteral("/proc"));
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : pids) {
        bool numeric = false;
        const qint64 value = pid.toLongLong(&numeric);
        if (!numeric) {
            continue;
        }
        QFile cmdline(QStringLiteral("/proc/") + pid + QStringLiteral("/cmdline"));
        if (!cmdline.open(QIODevice::ReadOnly)) {
            continue;
        }
        const QString line = QString::fromLocal8Bit(cmdline.readAll()).toLower();
        for (const QString &needle : needles) {
            if (line.contains(needle.toLower())) {
                ::kill(static_cast<int>(value), SIGTERM);
                break;
            }
        }
    }
#endif
}

static void killProcessesNamed(const QString &name) {
#ifdef Q_OS_WIN
    killMatching(name);
#else
    const QDir proc(QStringLiteral("/proc"));
    const QStringList pids = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    const QByteArray needle = name.toUtf8().toLower();
    for (const QString &pid : pids) {
        bool numeric = false;
        const qint64 value = pid.toLongLong(&numeric);
        if (!numeric) {
            continue;
        }
        QFile cmdline(QStringLiteral("/proc/") + pid + QStringLiteral("/cmdline"));
        if (cmdline.open(QIODevice::ReadOnly) && cmdline.readAll().toLower().contains(needle)) {
            ::kill(static_cast<int>(value), SIGTERM);
        }
    }
#endif
}

static void trimLogo(const QString &path) {
    QImage image(path);
    if (image.isNull()) {
        return;
    }
    const int width = image.width();
    const int height = image.height();
    int minX = width;
    int minY = height;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (qAlpha(image.pixel(x, y)) <= 8) {
                continue;
            }
            minX = qMin(minX, x);
            minY = qMin(minY, y);
            maxX = qMax(maxX, x);
            maxY = qMax(maxY, y);
        }
    }
    if (maxX < minX || (minX == 0 && minY == 0 && maxX == width - 1 && maxY == height - 1)) {
        return;
    }
    image.copy(minX, minY, maxX - minX + 1, maxY - minY + 1).save(path);
}

static const QStringList kImageGlobs = {
    QStringLiteral("*.jpg"),
    QStringLiteral("*.jpeg"),
    QStringLiteral("*.png"),
    QStringLiteral("*.webp"),
    QStringLiteral("*.bmp"),
};

static void appendDirectory(QVector<QString> &out, const QString &directory) {
    const QDir dir(directory);
    const QStringList files = dir.entryList(kImageGlobs, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        const QString path = dir.absoluteFilePath(file);
        if (!out.contains(path)) {
            out.append(path);
        }
    }
}

static void appendCanonical(QVector<QString> &out, const QString &directory, qint64 appid) {
    const QDir dir(directory);
    const QStringList files = dir.entryList({QString::number(appid) + QStringLiteral(".*")}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        const QString path = dir.absoluteFilePath(file);
        if (!out.contains(path)) {
            out.append(path);
        }
    }
}

LibraryModel::LibraryModel(QObject *parent) : QObject(parent) {
    m_artTimer.setInterval(200);
    connect(&m_artTimer, &QTimer::timeout, this, &LibraryModel::ingestArt);
    /* Clear a hide rule left behind by an interrupted unpack. */
    setInstallerWindowsHidden(false);
    if (caldera_steam_sync() != 0) {
        return;
    }
    reload();
}

void LibraryModel::reload() {
    const QString dbPath = QString::fromUtf8(caldera_library_db_path());
    sqlite3 *db = nullptr;
    const QByteArray dbUtf8 = dbPath.toUtf8();
    if (sqlite3_open(dbUtf8.constData(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return;
    }
    sqlite3_stmt *stmt = nullptr;
    const char *columns[] = {"executable", "proton", "arguments"};
    for (const char *column : columns) {
        char alter[96];
        snprintf(alter, sizeof alter, "ALTER TABLE games ADD COLUMN %s TEXT", column);
        char *error = nullptr;
        sqlite3_exec(db, alter, nullptr, nullptr, &error);
        sqlite3_free(error);
    }
    const char *sql = "SELECT appid, name, poster, banner, logo, studio, executable, proton, arguments FROM games ORDER BY name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        sqlite3_close(db);
        return;
    }
    m_games.clear();
    QVector<qint64> missingExecutables;
    const QString backgroundRoot = QFileInfo(dbPath).dir().absoluteFilePath(QStringLiteral("images/backgrounds"));
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Entry entry;
        entry.appid = sqlite3_column_int64(stmt, 0);
        const unsigned char *name = sqlite3_column_text(stmt, 1);
        const unsigned char *poster = sqlite3_column_text(stmt, 2);
        const unsigned char *banner = sqlite3_column_text(stmt, 3);
        const unsigned char *logo = sqlite3_column_text(stmt, 4);
        const unsigned char *studio = sqlite3_column_text(stmt, 5);
        const unsigned char *executable = sqlite3_column_text(stmt, 6);
        const unsigned char *protonName = sqlite3_column_text(stmt, 7);
        const unsigned char *arguments = sqlite3_column_text(stmt, 8);
        entry.name = QString::fromUtf8(reinterpret_cast<const char *>(name));
        if (poster != nullptr) {
            entry.poster = QString::fromUtf8(reinterpret_cast<const char *>(poster));
        }
        if (banner != nullptr) {
            entry.banner = QString::fromUtf8(reinterpret_cast<const char *>(banner));
        }
        if (logo != nullptr) {
            entry.logo = QString::fromUtf8(reinterpret_cast<const char *>(logo));
            trimLogo(entry.logo);
        }
        if (studio != nullptr) {
            entry.studio = QString::fromUtf8(reinterpret_cast<const char *>(studio));
            trimLogo(entry.studio);
        }
        if (executable != nullptr) {
            entry.executable = QString::fromUtf8(reinterpret_cast<const char *>(executable));
            if (!entry.executable.isEmpty() && !QFileInfo::exists(entry.executable)) {
                entry.executable.clear();
                missingExecutables.append(entry.appid);
            }
        }
        if (protonName != nullptr) {
            entry.proton = QString::fromUtf8(reinterpret_cast<const char *>(protonName));
        }
        if (arguments != nullptr) {
            entry.arguments = QString::fromUtf8(reinterpret_cast<const char *>(arguments));
        }
        const QString imagesRoot = QFileInfo(dbPath).dir().absoluteFilePath(QStringLiteral("images"));
        const QString app = QString::number(entry.appid);
        appendDirectory(entry.backgrounds, backgroundRoot + QLatin1Char('/') + app);
        if (!entry.banner.isEmpty() && QFileInfo::exists(entry.banner) && !entry.backgrounds.contains(entry.banner)) {
            entry.backgrounds.append(entry.banner);
        }
        appendCanonical(entry.posters, imagesRoot + QStringLiteral("/posters"), entry.appid);
        appendDirectory(entry.posters, imagesRoot + QStringLiteral("/posters/choices/") + app);
        if (!entry.poster.isEmpty() && QFileInfo::exists(entry.poster) && !entry.posters.contains(entry.poster)) {
            entry.posters.append(entry.poster);
        }
        appendCanonical(entry.logos, imagesRoot + QStringLiteral("/logo"), entry.appid);
        appendDirectory(entry.logos, imagesRoot + QStringLiteral("/logo/choices/") + app);
        if (!entry.logo.isEmpty() && QFileInfo::exists(entry.logo) && !entry.logos.contains(entry.logo)) {
            entry.logos.append(entry.logo);
        }
        m_games.append(entry);
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    if (!missingExecutables.isEmpty()) {
        sqlite3 *fix = nullptr;
        if (sqlite3_open(dbUtf8.constData(), &fix) == SQLITE_OK) {
            sqlite3_stmt *update = nullptr;
            if (sqlite3_prepare_v2(fix, "UPDATE games SET executable=NULL WHERE appid=?", -1, &update, nullptr) == SQLITE_OK) {
                for (qint64 appid : missingExecutables) {
                    sqlite3_bind_int64(update, 1, appid);
                    sqlite3_step(update);
                    sqlite3_reset(update);
                    sqlite3_clear_bindings(update);
                }
            }
            sqlite3_finalize(update);
        }
        sqlite3_close(fix);
    }
    emit libraryChanged();
}

void LibraryModel::prefetchArt(qint64 igdbId) {
    if (igdbId <= 0) {
        return;
    }
    std::thread([igdbId] {
        caldera_igdb_prefetch_art(igdbId);
    }).detach();
}

void LibraryModel::cancelArt() {
    caldera_igdb_cancel_art();
}

int LibraryModel::addManual(const QString &name, const QString &executable, const QString &proton, const QString &arguments, qint64 igdbId) {
    long long appid = 0;
    const QByteArray nameUtf8 = name.trimmed().toUtf8();
    const QByteArray executableUtf8 = executable.trimmed().toUtf8();
    const QByteArray protonUtf8 = proton.trimmed().toUtf8();
    const QByteArray argumentsUtf8 = arguments.trimmed().toUtf8();
    if (nameUtf8.isEmpty()) {
        return -1;
    }
    if (igdbId > 0) {
        caldera_igdb_commit_art();
        prefetchArt(igdbId);
    }
    if (caldera_manual_add(nameUtf8.constData(), executableUtf8.constData(), protonUtf8.constData(), argumentsUtf8.constData(), igdbId, &appid) != 0) {
        return -1;
    }
    reload();
    int added = -1;
    for (int index = 0; index < m_games.size(); ++index) {
        if (m_games.at(index).appid == appid) {
            added = index;
            break;
        }
    }
    if (added >= 0 && igdbId > 0) {
        m_artAppid = appid;
        m_artIgdb = igdbId;
        m_artPosterStamp = QDateTime();
        m_artBannerStamp = QDateTime();
        m_artLogoStamp = QDateTime();
        ingestArt();
        if (m_artAppid != 0) {
            m_artTimer.start();
        }
    }
    return added;
}

static void removeAppImages(qint64 appid) {
    const QString imagesRoot = QFileInfo(QString::fromUtf8(caldera_library_db_path())).dir().absoluteFilePath(QStringLiteral("images"));
    const QString app = QString::number(appid);
    const QString folders[] = {
        QStringLiteral("posters"),
        QStringLiteral("banners"),
        QStringLiteral("logo"),
        QStringLiteral("studio"),
    };
    for (const QString &folder : folders) {
        const QDir dir(imagesRoot + QLatin1Char('/') + folder);
        const QStringList files = dir.entryList({app + QStringLiteral(".*")}, QDir::Files);
        for (const QString &file : files) {
            QFile::remove(dir.absoluteFilePath(file));
        }
    }
    QDir(imagesRoot + QStringLiteral("/backgrounds/") + app).removeRecursively();
    QDir(imagesRoot + QStringLiteral("/posters/choices/") + app).removeRecursively();
    QDir(imagesRoot + QStringLiteral("/logo/choices/") + app).removeRecursively();
}

bool LibraryModel::removeGame(int index) {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return false;
    }
    const qint64 appid = game->appid;
    if (running(index)) {
        stop(index);
    }
    sqlite3 *db = nullptr;
    const QByteArray dbUtf8 = QString::fromUtf8(caldera_library_db_path()).toUtf8();
    if (sqlite3_open(dbUtf8.constData(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return false;
    }
    sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS removed (appid INTEGER PRIMARY KEY)", nullptr, nullptr, nullptr);
    sqlite3_stmt *hide = nullptr;
    sqlite3_stmt *erase = nullptr;
    bool ok = sqlite3_prepare_v2(db, "INSERT OR IGNORE INTO removed(appid) VALUES(?)", -1, &hide, nullptr) == SQLITE_OK
        && sqlite3_prepare_v2(db, "DELETE FROM games WHERE appid=?", -1, &erase, nullptr) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_int64(hide, 1, appid);
        sqlite3_bind_int64(erase, 1, appid);
        ok = sqlite3_step(hide) == SQLITE_DONE && sqlite3_step(erase) == SQLITE_DONE;
    }
    sqlite3_finalize(hide);
    sqlite3_finalize(erase);
    sqlite3_close(db);
    if (!ok) {
        return false;
    }
    if (m_artAppid == appid) {
        m_artTimer.stop();
        m_artAppid = 0;
        m_artIgdb = 0;
    }
    if (m_configEditing && m_configAppid == appid) {
        m_configEditing = false;
        m_configAppid = 0;
        m_configImported.clear();
    }
    m_pending.remove(appid);
    removeAppImages(appid);
    reload();
    return true;
}

void LibraryModel::refreshImages(Entry &game) {
    const QString dbPath = QString::fromUtf8(caldera_library_db_path());
    const QString imagesRoot = QFileInfo(dbPath).dir().absoluteFilePath(QStringLiteral("images"));
    const QString backgroundRoot = imagesRoot + QStringLiteral("/backgrounds");
    const QString app = QString::number(game.appid);
    game.backgrounds.clear();
    game.posters.clear();
    game.logos.clear();
    appendDirectory(game.backgrounds, backgroundRoot + QLatin1Char('/') + app);
    if (!game.banner.isEmpty() && QFileInfo::exists(game.banner) && !game.backgrounds.contains(game.banner)) {
        game.backgrounds.append(game.banner);
    }
    appendCanonical(game.posters, imagesRoot + QStringLiteral("/posters"), game.appid);
    appendDirectory(game.posters, imagesRoot + QStringLiteral("/posters/choices/") + app);
    if (!game.poster.isEmpty() && QFileInfo::exists(game.poster) && !game.posters.contains(game.poster)) {
        game.posters.append(game.poster);
    }
    appendCanonical(game.logos, imagesRoot + QStringLiteral("/logo"), game.appid);
    appendDirectory(game.logos, imagesRoot + QStringLiteral("/logo/choices/") + app);
    if (!game.logo.isEmpty() && QFileInfo::exists(game.logo) && !game.logos.contains(game.logo)) {
        game.logos.append(game.logo);
    }
}

void LibraryModel::ingestArt() {
    if (m_artAppid == 0 || m_artIgdb <= 0) {
        m_artTimer.stop();
        return;
    }
    char poster[PATH_MAX];
    char banner[PATH_MAX];
    char logo[PATH_MAX];
    caldera_manual_apply_art(m_artAppid, m_artIgdb, poster, sizeof poster, banner, sizeof banner, logo, sizeof logo);
    int index = -1;
    for (int i = 0; i < m_games.size(); ++i) {
        if (m_games.at(i).appid == m_artAppid) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        m_artTimer.stop();
        m_artAppid = 0;
        m_artIgdb = 0;
        return;
    }
    Entry &game = m_games[index];
    const int backgrounds = game.backgrounds.size();
    const int posters = game.posters.size();
    const int logos = game.logos.size();
    const QString nextPoster = QString::fromUtf8(poster);
    const QString nextBanner = QString::fromUtf8(banner);
    QString nextLogo = QString::fromUtf8(logo);
    if (!nextPoster.isEmpty()) {
        const QDateTime stamp = QFileInfo(nextPoster).lastModified();
        if (game.poster != nextPoster || stamp != m_artPosterStamp) {
            game.poster = nextPoster;
            m_artPosterStamp = stamp;
            emit posterChanged(index);
        }
    }
    if (!nextBanner.isEmpty()) {
        const QDateTime stamp = QFileInfo(nextBanner).lastModified();
        if (game.banner != nextBanner || stamp != m_artBannerStamp) {
            game.banner = nextBanner;
            m_artBannerStamp = stamp;
            emit bannerChanged(index);
        }
    }
    if (!nextLogo.isEmpty()) {
        const QDateTime stamp = QFileInfo(nextLogo).lastModified();
        if (game.logo != nextLogo || stamp != m_artLogoStamp) {
            trimLogo(nextLogo);
            game.logo = nextLogo;
            m_artLogoStamp = QFileInfo(nextLogo).lastModified();
            emit logoChanged(index);
        }
    }
    refreshImages(game);
    if (game.backgrounds.size() != backgrounds || game.posters.size() != posters || game.logos.size() != logos) {
        emit imagesChanged();
    }
    if (!caldera_igdb_art_busy(m_artIgdb)) {
        m_artTimer.stop();
        m_artAppid = 0;
        m_artIgdb = 0;
    }
}

bool LibraryModel::setExecutable(int index, const QString &path) {
    const Entry *game = entry(index);
    const QByteArray utf8 = path.trimmed().toUtf8();
    if (game == nullptr || game->appid >= 0 || utf8.isEmpty()) {
        return false;
    }
    if (caldera_manual_set_executable(game->appid, utf8.constData()) != 0) {
        return false;
    }
    reload();
    return true;
}

bool LibraryModel::hasExecutable(int index) const {
    const Entry *game = entry(index);
    return game != nullptr && !game->executable.trimmed().isEmpty() && QFileInfo::exists(game->executable);
}

qint64 LibraryModel::appid(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? 0 : game->appid;
}

bool LibraryModel::unpackSetup(int index, const QString &setup, const QString &proton, const QString &directory) {
    const Entry *game = entry(index);
    if (game == nullptr || game->appid >= 0) {
        return false;
    }
    const QByteArray setupUtf8 = setup.trimmed().toUtf8();
#ifdef Q_OS_WIN
    const QByteArray protonUtf8;
    Q_UNUSED(proton);
#else
    const QByteArray protonUtf8 = proton.trimmed().toUtf8();
#endif
    const QByteArray directoryUtf8 = directory.trimmed().toUtf8();
    if (setupUtf8.isEmpty() || directoryUtf8.isEmpty()) {
        return false;
    }
    /* Never let a log from an earlier attempt masquerade as this run. */
    QFile::remove(QString::fromUtf8(directoryUtf8) + QStringLiteral("/install.log"));
    setInstallerWindowsHidden(true);
    if (caldera_manual_install(setupUtf8.constData(), protonUtf8.constData(), directoryUtf8.constData(), game->appid) != 0) {
        setInstallerWindowsHidden(false);
        return false;
    }
    m_pending.insert(game->appid, Pending{
        QString::fromUtf8(directoryUtf8),
        QString::fromUtf8(setupUtf8),
        game->name,
        QDateTime::currentMSecsSinceEpoch(),
        false,
    });
    return true;
}

bool LibraryModel::unpackActive(int index) const {
    const Entry *game = entry(index);
    return game != nullptr && m_pending.contains(game->appid);
}

double LibraryModel::unpackProgress(int index) const {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return -1.0;
    }
    const auto it = m_pending.constFind(game->appid);
    if (it == m_pending.constEnd()) {
        return -1.0;
    }
    /* FitGirl writes a checksum list of every file it will produce before it
     * starts unpacking, so counting those files is real progress. */
    const QString listPath = it->directory + QStringLiteral("/_Redist/fitgirl.md5");
    QFile list(listPath);
    if (!list.open(QIODevice::ReadOnly)) {
        return 0.0;
    }
    int total = 0;
    int done = 0;
    while (!list.atEnd()) {
        const QByteArray line = list.readLine().trimmed();
        const int star = line.indexOf('*');
        if (star < 0 || star + 1 >= line.size()) {
            continue;
        }
        QString relative = QString::fromUtf8(line.mid(star + 1)).trimmed();
        if (relative.isEmpty()) {
            continue;
        }
        relative.replace(QLatin1Char('\\'), QLatin1Char('/'));
        const QString path = QDir::cleanPath(it->directory + QStringLiteral("/_Redist/") + relative);
        ++total;
        if (QFileInfo(path).size() > 0) {
            ++done;
        }
    }
    if (total <= 0) {
        return 0.0;
    }
    if (done >= total) {
        return 1.0;
    }
    return static_cast<double>(done) / total;
}

void LibraryModel::finishInstalls() {
    if (m_pending.isEmpty()) {
        return;
    }
    const QList<qint64> keys = m_pending.keys();
    for (qint64 appid : keys) {
        const auto it = m_pending.constFind(appid);
        if (it == m_pending.constEnd() || it->verifying) {
            continue;
        }
        const bool running = installProcessRunning(it->setup);
        /* Inno's log says "Installation process succeeded" before FitGirl
         * extracts the game payload, so only its post-extract helpers (or the
         * setup exiting) mean the unpack is actually done. */
        const bool helperSeen = processNamed(QStringLiteral("QuickSFV.exe"))
            || processNamed(QStringLiteral("dxwsetup.exe"))
            || processNamed(QStringLiteral("dxwebsetup.exe"));
        /* Give Wine a moment to start the setup before absence means failure. */
        const bool settled = QDateTime::currentMSecsSinceEpoch() - it->startedMs > 15000;
        const bool finished = helperSeen || (!running && settled);
        if (!finished) {
            continue;
        }
        caldera_manual_install_stop(appid);
        killProcessesForSetup(it->setup);
        killProcessesNamed(QStringLiteral("QuickSFV.exe"));
        killProcessesNamed(QStringLiteral("dxwsetup.exe"));
        killProcessesNamed(QStringLiteral("dxwebsetup.exe"));
        /* FitGirl's last [Run] entry opens a cmd.exe terminal running
         * host.cmd (site link). Kill it before it can show up. */
        killProcessesNamed(QStringLiteral("host.cmd"));
        setInstallerWindowsHidden(false);
        beginVerify(appid);
    }
}

void LibraryModel::notify(const QString &title, const QString &body, bool error) {
    QProcess::startDetached(QStringLiteral("notify-send"), {
        QStringLiteral("-a"), QStringLiteral("Caldera"),
        QStringLiteral("-i"), error ? QStringLiteral("dialog-error") : QStringLiteral("dialog-information"),
        title, body,
    });
}

void LibraryModel::beginVerify(qint64 appid) {
    auto it = m_pending.find(appid);
    if (it == m_pending.end() || it->verifying) {
        return;
    }
    it->verifying = true;
    const QString directory = it->directory;
    const QString checkFile = QStringLiteral("/tmp/caldera-verify-%1.md5").arg(appid);
    bool wroteList = false;
    QFile list(directory + QStringLiteral("/_Redist/fitgirl.md5"));
    if (list.open(QIODevice::ReadOnly)) {
        QFile out(checkFile);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream stream(&out);
            while (!list.atEnd()) {
                const QByteArray line = list.readLine().trimmed();
                const int star = line.indexOf('*');
                if (star < 32 || star + 1 >= line.size()) {
                    continue;
                }
                QString relative = QString::fromUtf8(line.mid(star + 1)).trimmed();
                if (relative.isEmpty()) {
                    continue;
                }
                relative.replace(QLatin1Char('\\'), QLatin1Char('/'));
                const QString path = QDir::cleanPath(directory + QStringLiteral("/_Redist/") + relative);
                stream << QString::fromLatin1(line.left(star).trimmed()) << QStringLiteral("  ") << path << QLatin1Char('\n');
            }
            wroteList = stream.status() == QTextStream::Ok;
        }
    }
    if (!wroteList) {
        QFile::remove(checkFile);
        char found[4096];
        const bool hasGame = caldera_find_setup_executable(directory.toUtf8().constData(), found, sizeof found) == 0;
        finishVerify(appid, hasGame, hasGame ? QString() : QStringLiteral("the installer produced no game executable"));
        return;
    }
    QProcess *verify = new QProcess(this);
    connect(verify, &QProcess::finished, this, [this, appid, verify, checkFile](int code, QProcess::ExitStatus status) {
        const QString output = QString::fromLocal8Bit(verify->readAllStandardOutput())
            + QString::fromLocal8Bit(verify->readAllStandardError());
        verify->deleteLater();
        QFile::remove(checkFile);
        finishVerify(appid, status == QProcess::NormalExit && code == 0, output.trimmed());
    });
    connect(verify, &QProcess::errorOccurred, this, [this, appid, verify](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        QFile::remove(QStringLiteral("/tmp/caldera-verify-%1.md5").arg(appid));
        verify->deleteLater();
        finishVerify(appid, false, QStringLiteral("could not start the file checker"));
    });
    verify->start(QStringLiteral("md5sum"), {QStringLiteral("-c"), QStringLiteral("--quiet"), checkFile});
}

void LibraryModel::clearExecutable(qint64 appid) {
    sqlite3 *db = nullptr;
    const QByteArray dbUtf8 = QString::fromUtf8(caldera_library_db_path()).toUtf8();
    if (sqlite3_open(dbUtf8.constData(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return;
    }
    sqlite3_stmt *update = nullptr;
    if (sqlite3_prepare_v2(db, "UPDATE games SET executable=NULL WHERE appid=?", -1, &update, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(update, 1, appid);
        sqlite3_step(update);
    }
    sqlite3_finalize(update);
    sqlite3_close(db);
}

void LibraryModel::finishVerify(qint64 appid, bool ok, const QString &detail) {
    auto it = m_pending.find(appid);
    if (it == m_pending.end()) {
        return;
    }
    const QString directory = it->directory;
    const QString name = it->name;
    char found[4096];
    bool changed = false;
    if (caldera_find_setup_executable(directory.toUtf8().constData(), found, sizeof found) == 0) {
        if (caldera_manual_set_executable(appid, found) == 0) {
            changed = true;
        }
    } else {
        for (const Entry &candidate : m_games) {
            if (candidate.appid == appid && !candidate.executable.isEmpty()) {
                clearExecutable(appid);
                changed = true;
                break;
            }
        }
    }
    m_pending.erase(it);
    if (changed) {
        reload();
    }
    if (ok) {
        notify(QStringLiteral("Unpack complete"), QStringLiteral("%1 unpacked and all files verified.").arg(name), false);
        return;
    }
    int failed = 0;
    const QStringList lines = detail.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (!line.trimmed().isEmpty()) {
            ++failed;
        }
    }
    QString body = QStringLiteral("%1 did not unpack cleanly").arg(name);
    if (failed > 0) {
        body += QStringLiteral(" — %1 file%2 failed the check").arg(failed).arg(failed == 1 ? QString() : QStringLiteral("s"));
    } else if (!detail.isEmpty()) {
        body += QStringLiteral(" — %1").arg(detail);
    }
    notify(QStringLiteral("Unpack failed"), body, true);
}

bool LibraryModel::running(int index) const {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return false;
    }
    const QByteArray executable = game->executable.toUtf8();
    return caldera_game_running(game->appid, executable.constData()) != 0;
}

bool LibraryModel::anyRunning() const {
    for (int index = 0; index < m_games.size(); ++index) {
        if (running(index)) {
            return true;
        }
    }
    return false;
}

bool LibraryModel::stop(int index) {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return false;
    }
    const QByteArray executable = game->executable.toUtf8();
    return caldera_game_stop(game->appid, executable.constData()) == 0;
}

bool LibraryModel::stopRunning() {
    bool stopped = false;
    for (int index = 0; index < m_games.size(); ++index) {
        if (running(index) && stop(index)) {
            stopped = true;
        }
    }
    return stopped;
}

bool LibraryModel::play(int index) {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return false;
    }
    if (anyRunning() && !running(index)) {
        return false;
    }
    if (game->appid > 0) {
        return caldera_launch_steam(game->appid) == 0;
    }
    const qint64 appid = game->appid;
    const QString executable = game->executable;
    if (executable.trimmed().isEmpty() || !QFileInfo::exists(executable)) {
        clearExecutable(appid);
        reload();
        return false;
    }
    const QByteArray executableUtf8 = executable.toUtf8();
#ifdef Q_OS_WIN
    const QByteArray proton;
#else
    const QByteArray proton = game->proton.toUtf8();
#endif
    const QByteArray arguments = game->arguments.toUtf8();
    return caldera_launch_custom(executableUtf8.constData(), proton.constData(), arguments.constData(), appid) == 0;
}

int LibraryModel::count() const {
    return m_games.size();
}

const LibraryModel::Entry *LibraryModel::entry(int index) const {
    if (index < 0 || index >= m_games.size()) {
        return nullptr;
    }
    return &m_games.at(index);
}

LibraryModel::Entry *LibraryModel::mutableEntry(int index) {
    if (index < 0 || index >= m_games.size()) {
        return nullptr;
    }
    return &m_games[index];
}

bool LibraryModel::configEditing(int index) const {
    const Entry *game = entry(index);
    return m_configEditing && game != nullptr && game->appid == m_configAppid;
}

bool LibraryModel::writeGame(const Entry &game) {
    sqlite3 *db = nullptr;
    const QByteArray dbUtf8 = QString::fromUtf8(caldera_library_db_path()).toUtf8();
    if (sqlite3_open(dbUtf8.constData(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return false;
    }
    sqlite3_stmt *update = nullptr;
    bool ok = sqlite3_prepare_v2(db,
                                 "UPDATE games SET name=?, executable=?, proton=?, arguments=?, poster=?, banner=?, logo=? WHERE appid=?",
                                 -1, &update, nullptr) == SQLITE_OK;
    if (ok) {
        const QByteArray name = game.name.toUtf8();
        const QByteArray executable = game.executable.toUtf8();
        const QByteArray proton = game.proton.toUtf8();
        const QByteArray arguments = game.arguments.toUtf8();
        const QByteArray poster = game.poster.toUtf8();
        const QByteArray banner = game.banner.toUtf8();
        const QByteArray logo = game.logo.toUtf8();
        sqlite3_bind_text(update, 1, name.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 2, executable.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 3, proton.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 4, arguments.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 5, poster.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 6, banner.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(update, 7, logo.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(update, 8, game.appid);
        ok = sqlite3_step(update) == SQLITE_DONE;
    }
    sqlite3_finalize(update);
    sqlite3_close(db);
    return ok;
}

QUrl LibraryModel::fileUrl(const QString &path) {
    if (path.isEmpty()) {
        return {};
    }
    return QUrl::fromLocalFile(path);
}

QString LibraryModel::name(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QString() : game->name;
}

QString LibraryModel::executable(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QString() : game->executable;
}

QString LibraryModel::protonName(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QString() : game->proton;
}

QString LibraryModel::arguments(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QString() : game->arguments;
}

void LibraryModel::beginConfigEdit(int index) {
    if (m_configEditing) {
        discardConfigEdit();
    }
    const Entry *game = entry(index);
    if (game == nullptr) {
        return;
    }
    m_configEditing = true;
    m_configAppid = game->appid;
    m_configSnapshot = *game;
    m_configImported.clear();
}

bool LibraryModel::saveConfigEdit() {
    if (!m_configEditing) {
        return false;
    }
    int index = -1;
    for (int i = 0; i < m_games.size(); ++i) {
        if (m_games.at(i).appid == m_configAppid) {
            index = i;
            break;
        }
    }
    const Entry *game = entry(index);
    if (game == nullptr || !writeGame(*game)) {
        return false;
    }
    m_configEditing = false;
    m_configAppid = 0;
    m_configImported.clear();
    reload();
    return true;
}

void LibraryModel::discardConfigEdit() {
    if (!m_configEditing) {
        return;
    }
    for (const QString &path : m_configImported) {
        QFile::remove(path);
    }
    m_configImported.clear();
    for (int i = 0; i < m_games.size(); ++i) {
        if (m_games.at(i).appid != m_configAppid) {
            continue;
        }
        m_games[i] = m_configSnapshot;
        emit bannerChanged(i);
        emit posterChanged(i);
        emit logoChanged(i);
        break;
    }
    m_configEditing = false;
    m_configAppid = 0;
    emit imagesChanged();
    emit libraryChanged();
}

bool LibraryModel::setGameText(int index, const QString &column, const QString &value) {
    Entry *game = mutableEntry(index);
    if (game == nullptr) {
        return false;
    }
    const QByteArray field = column.toUtf8();
    const char *allowed[] = {"name", "executable", "proton", "arguments"};
    bool known = false;
    for (const char *name : allowed) {
        if (field == name) {
            known = true;
            break;
        }
    }
    if (!known) {
        return false;
    }
    if (configEditing(index)) {
        if (column == QLatin1String("name")) {
            game->name = value;
        } else if (column == QLatin1String("executable")) {
            game->executable = value;
        } else if (column == QLatin1String("proton")) {
            game->proton = value;
        } else {
            game->arguments = value;
        }
        emit libraryChanged();
        return true;
    }
    sqlite3 *db = nullptr;
    const QByteArray dbUtf8 = QString::fromUtf8(caldera_library_db_path()).toUtf8();
    if (sqlite3_open(dbUtf8.constData(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return false;
    }
    const QByteArray sql = "UPDATE games SET " + field + "=? WHERE appid=?";
    sqlite3_stmt *update = nullptr;
    bool ok = sqlite3_prepare_v2(db, sql.constData(), -1, &update, nullptr) == SQLITE_OK;
    if (ok) {
        const QByteArray text = value.toUtf8();
        sqlite3_bind_text(update, 1, text.constData(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(update, 2, game->appid);
        ok = sqlite3_step(update) == SQLITE_DONE;
    }
    sqlite3_finalize(update);
    sqlite3_close(db);
    if (!ok) {
        return false;
    }
    reload();
    emit libraryChanged();
    return true;
}

QString LibraryModel::clipboardText() const {
    const QClipboard *clipboard = QGuiApplication::clipboard();
    return clipboard == nullptr ? QString() : clipboard->text();
}

QUrl LibraryModel::poster(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QUrl() : fileUrl(game->poster);
}

QUrl LibraryModel::banner(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QUrl() : fileUrl(game->banner);
}

QUrl LibraryModel::logo(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QUrl() : fileUrl(game->logo);
}

QUrl LibraryModel::studio(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? QUrl() : fileUrl(game->studio);
}

int LibraryModel::backgroundCount(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? 0 : game->backgrounds.size();
}

QUrl LibraryModel::background(int index, int image) const {
    const Entry *game = entry(index);
    if (game == nullptr || image < 0 || image >= game->backgrounds.size()) {
        return {};
    }
    return fileUrl(game->backgrounds.at(image));
}

int LibraryModel::backgroundIndex(int index) const {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return 0;
    }
    for (int image = 0; image < game->backgrounds.size(); ++image) {
        if (game->backgrounds.at(image) == game->banner) {
            return image;
        }
    }
    return 0;
}

bool LibraryModel::selectPath(int index, int image, const QVector<QString> &images, QString Entry::*field, const char *column, void (LibraryModel::*changed)(int)) {
    if (index < 0 || index >= m_games.size() || image < 0 || image >= images.size()) {
        return false;
    }
    Entry &game = m_games[index];
    const QString path = images.at(image);
    if (game.*field == path) {
        return true;
    }
    if (!configEditing(index)) {
        char sql[64];
        snprintf(sql, sizeof sql, "UPDATE games SET %s = ? WHERE appid = ?", column);
        sqlite3 *db = nullptr;
        if (sqlite3_open(caldera_library_db_path(), &db) == SQLITE_OK) {
            sqlite3_stmt *stmt = nullptr;
            if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
                const QByteArray utf8 = path.toUtf8();
                sqlite3_bind_text(stmt, 1, utf8.constData(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(stmt, 2, game.appid);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
            sqlite3_close(db);
        }
    }
    game.*field = path;
    emit (this->*changed)(index);
    return true;
}

void LibraryModel::selectBackground(int index, int image) {
    if (index < 0 || index >= m_games.size()) {
        return;
    }
    selectPath(index, image, m_games[index].backgrounds, &Entry::banner, "banner", &LibraryModel::bannerChanged);
}

QString LibraryModel::importImage(qint64 appid, const QString &folder, const QUrl &url) const {
    const QString source = url.toLocalFile();
    if (source.isEmpty() || !QFileInfo::exists(source)) {
        return {};
    }
    QString extension = QFileInfo(source).suffix().toLower();
    if (extension != QLatin1String("png") && extension != QLatin1String("jpg") && extension != QLatin1String("jpeg") && extension != QLatin1String("webp") && extension != QLatin1String("bmp")) {
        extension = QStringLiteral("png");
    }
    const QString directory = QFileInfo(QString::fromUtf8(caldera_library_db_path())).dir().absoluteFilePath(QStringLiteral("images/") + folder + QLatin1Char('/') + QString::number(appid));
    if (!QDir().mkpath(directory)) {
        return {};
    }
    const QString dest = directory + QStringLiteral("/user-") + QString::number(QDateTime::currentMSecsSinceEpoch()) + QLatin1Char('.') + extension;
    if (!QFile::copy(source, dest)) {
        return {};
    }
    return dest;
}

bool LibraryModel::addBackground(int index, const QUrl &url) {
    if (index < 0 || index >= m_games.size()) {
        return false;
    }
    const QString path = importImage(m_games[index].appid, QStringLiteral("backgrounds"), url);
    if (path.isEmpty()) {
        return false;
    }
    m_games[index].backgrounds.append(path);
    if (configEditing(index)) {
        m_configImported.append(path);
    }
    emit imagesChanged();
    selectBackground(index, m_games[index].backgrounds.size() - 1);
    return true;
}

int LibraryModel::posterCount(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? 0 : game->posters.size();
}

QUrl LibraryModel::posterAt(int index, int image) const {
    const Entry *game = entry(index);
    if (game == nullptr || image < 0 || image >= game->posters.size()) {
        return {};
    }
    return fileUrl(game->posters.at(image));
}

int LibraryModel::posterIndex(int index) const {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return 0;
    }
    for (int image = 0; image < game->posters.size(); ++image) {
        if (game->posters.at(image) == game->poster) {
            return image;
        }
    }
    return 0;
}

void LibraryModel::selectPoster(int index, int image) {
    if (index < 0 || index >= m_games.size()) {
        return;
    }
    selectPath(index, image, m_games[index].posters, &Entry::poster, "poster", &LibraryModel::posterChanged);
}

bool LibraryModel::addPoster(int index, const QUrl &url) {
    if (index < 0 || index >= m_games.size()) {
        return false;
    }
    const QString path = importImage(m_games[index].appid, QStringLiteral("posters/choices"), url);
    if (path.isEmpty()) {
        return false;
    }
    m_games[index].posters.append(path);
    if (configEditing(index)) {
        m_configImported.append(path);
    }
    emit imagesChanged();
    selectPoster(index, m_games[index].posters.size() - 1);
    return true;
}

int LibraryModel::logoCount(int index) const {
    const Entry *game = entry(index);
    return game == nullptr ? 0 : game->logos.size();
}

QUrl LibraryModel::logoAt(int index, int image) const {
    const Entry *game = entry(index);
    if (game == nullptr || image < 0 || image >= game->logos.size()) {
        return {};
    }
    return fileUrl(game->logos.at(image));
}

int LibraryModel::logoIndex(int index) const {
    const Entry *game = entry(index);
    if (game == nullptr) {
        return 0;
    }
    for (int image = 0; image < game->logos.size(); ++image) {
        if (game->logos.at(image) == game->logo) {
            return image;
        }
    }
    return 0;
}

void LibraryModel::selectLogo(int index, int image) {
    if (index < 0 || index >= m_games.size()) {
        return;
    }
    selectPath(index, image, m_games[index].logos, &Entry::logo, "logo", &LibraryModel::logoChanged);
}

bool LibraryModel::addLogo(int index, const QUrl &url) {
    if (index < 0 || index >= m_games.size()) {
        return false;
    }
    const QString path = importImage(m_games[index].appid, QStringLiteral("logo/choices"), url);
    if (path.isEmpty()) {
        return false;
    }
    trimLogo(path);
    m_games[index].logos.append(path);
    if (configEditing(index)) {
        m_configImported.append(path);
    }
    emit imagesChanged();
    selectLogo(index, m_games[index].logos.size() - 1);
    return true;
}

QString LibraryModel::imageResolution(const QUrl &url) const {
    QImageReader reader(url.toLocalFile());
    const QSize size = reader.size();
    if (!size.isValid() || size.width() <= 0 || size.height() <= 0) {
        return {};
    }
    return QStringLiteral("%1×%2").arg(size.width()).arg(size.height());
}
