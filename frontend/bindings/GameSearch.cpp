#include "GameSearch.h"

#include "sources/igdb/igdb_read.h"

#include <QMutex>
#include <QMutexLocker>

#include <algorithm>
#include <limits.h>
#include <thread>

namespace {
QMutex g_search_mutex;
}

GameSearch::GameSearch(QObject *parent) : QObject(parent) {}

int GameSearch::count() const {
    return m_hits.size();
}

int GameSearch::focusedIndex() const {
    return m_focused;
}

int GameSearch::posterRevision() const {
    return m_posterRevision;
}

qint64 GameSearch::gameId(int index) const {
    if (index < 0 || index >= m_hits.size()) {
        return 0;
    }
    return m_hits.at(index).id;
}

QString GameSearch::title(int index) const {
    if (index < 0 || index >= m_hits.size()) {
        return {};
    }
    return m_hits.at(index).name;
}

int GameSearch::year(int index) const {
    if (index < 0 || index >= m_hits.size()) {
        return 0;
    }
    return m_hits.at(index).year;
}

QString GameSearch::studio(int index) const {
    if (index < 0 || index >= m_hits.size()) {
        return {};
    }
    return m_hits.at(index).studio;
}

QUrl GameSearch::poster(int index) const {
    if (index < 0 || index >= m_hits.size() || m_hits.at(index).poster.isEmpty()) {
        return {};
    }
    return QUrl::fromLocalFile(m_hits.at(index).poster);
}

void GameSearch::requestPoster(int index) {
    if (index < 0 || index >= m_hits.size() || !m_hits.at(index).poster.isEmpty()) {
        return;
    }
    const QString imageId = m_hits.at(index).coverId;
    if (imageId.isEmpty()) {
        return;
    }
    const int serial = ++m_posterSerial;
    std::thread([this, imageId, index, serial] {
        char path[PATH_MAX];
        int ok = -1;
        {
            QMutexLocker lock(&g_search_mutex);
            ok = caldera_igdb_fetch_cover(imageId.toUtf8().constData(), path, sizeof path);
        }
        const QString poster = ok == 0 ? QString::fromUtf8(path) : QString();
        QMetaObject::invokeMethod(
            this,
            [this, index, serial, imageId, poster] {
                if (serial != m_posterSerial || index < 0 || index >= m_hits.size()) {
                    return;
                }
                if (m_hits[index].coverId != imageId) {
                    return;
                }
                m_hits[index].poster = poster;
                ++m_posterRevision;
                emit posterRevisionChanged();
            },
            Qt::QueuedConnection);
    }).detach();
}

void GameSearch::moveFocus(int delta) {
    const int count = m_hits.size();
    if (count < 1 || delta == 0) {
        return;
    }
    const int next = std::clamp(m_focused + delta, 0, count - 1);
    if (next == m_focused) {
        return;
    }
    m_focused = next;
    emit focusedIndexChanged();
    requestPoster(m_focused);
}

void GameSearch::search(const QString &query) {
    const int request = ++m_request;
    ++m_posterSerial;
    const QString text = query.trimmed();
    if (text.isEmpty()) {
        m_hits.clear();
        m_focused = 0;
        emit resultsChanged();
        emit focusedIndexChanged();
        return;
    }

    std::thread([this, text, request] {
        caldera_igdb_title found[12];
        int count = -1;
        {
            QMutexLocker lock(&g_search_mutex);
            count = caldera_igdb_search_titles(text.toUtf8().constData(), found, 12);
        }
        QVector<Hit> hits;
        if (count > 0) {
            hits.reserve(count);
            for (int i = 0; i < count; ++i) {
                Hit hit;
                hit.id = found[i].id;
                hit.year = found[i].year;
                hit.name = QString::fromUtf8(found[i].name);
                hit.studio = QString::fromUtf8(found[i].studio);
                hit.coverId = QString::fromUtf8(found[i].cover);
                hits.append(hit);
            }
        }
        QMetaObject::invokeMethod(
            this,
            [this, request, hits] {
                if (request != m_request) {
                    return;
                }
                m_hits = hits;
                m_focused = 0;
                emit resultsChanged();
                emit focusedIndexChanged();
                requestPoster(0);
            },
            Qt::QueuedConnection);
    }).detach();
}
