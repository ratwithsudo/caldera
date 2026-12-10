#include "library_model.h"

#include "sources/steam_read.h"

#include <QImage>

#include <sqlite3.h>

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

LibraryModel::LibraryModel(QObject *parent) : QObject(parent) {
    if (caldera_steam_sync() != 0) {
        return;
    }
    sqlite3 *db = nullptr;
    if (sqlite3_open(caldera_library_db_path(), &db) != SQLITE_OK) {
        sqlite3_close(db);
        return;
    }
    sqlite3_stmt *stmt = nullptr;
    const char *sql = "SELECT name, poster, banner, logo, studio FROM games ORDER BY name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        sqlite3_close(db);
        return;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Entry entry;
        const unsigned char *name = sqlite3_column_text(stmt, 0);
        const unsigned char *poster = sqlite3_column_text(stmt, 1);
        const unsigned char *banner = sqlite3_column_text(stmt, 2);
        const unsigned char *logo = sqlite3_column_text(stmt, 3);
        const unsigned char *studio = sqlite3_column_text(stmt, 4);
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
        m_games.append(entry);
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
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
