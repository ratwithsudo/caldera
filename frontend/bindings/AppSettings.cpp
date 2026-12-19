#include "AppSettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTextStream>

namespace {
int clampStep(int value, int from, int to, int step) {
    if (value < from) {
        value = from;
    } else if (value > to) {
        value = to;
    }
    const int offset = value - from;
    value = from + ((offset + step / 2) / step) * step;
    if (value > to) {
        value = to;
    }
    return value;
}

QString envFileValue(const QString &path, const QString &name) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq < 1 || line.left(eq).trimmed() != name) {
            continue;
        }
        QString value = line.mid(eq + 1).trimmed();
        if (value.size() >= 2
            && ((value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
                || (value.startsWith(QLatin1Char('\'')) && value.endsWith(QLatin1Char('\''))))) {
            value = value.mid(1, value.size() - 2);
        }
        return value;
    }
    return {};
}

QString igdbEnvValue(const QString &name, const QString &defaultsPath) {
    const QByteArray env = qgetenv(name.toUtf8().constData());
    if (!env.isEmpty()) {
        return QString::fromUtf8(env).trimmed();
    }
    const QString besideDefaults = QFileInfo(defaultsPath).dir().absoluteFilePath(QStringLiteral("../.env"));
    const QString fromFile = envFileValue(QDir::cleanPath(besideDefaults), name);
    if (!fromFile.isEmpty()) {
        return fromFile;
    }
    return envFileValue(QStringLiteral("/home/bark/CODESPACE/caldera/.env"), name);
}

QString calderaConfigDir() {
    const QByteArray xdg = qgetenv("XDG_CONFIG_HOME");
    if (!xdg.isEmpty()) {
        return QString::fromLocal8Bit(xdg) + QStringLiteral("/caldera");
    }
    const QByteArray home = qgetenv("HOME");
    if (!home.isEmpty()) {
        return QString::fromLocal8Bit(home) + QStringLiteral("/.config/caldera");
    }
#ifdef Q_OS_WIN
    const QByteArray profile = qgetenv("USERPROFILE");
    if (!profile.isEmpty()) {
        return QString::fromLocal8Bit(profile) + QStringLiteral("/.config/caldera");
    }
#endif
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/caldera");
}
} // namespace

AppSettings::AppSettings(QString defaultsPath, QObject *parent)
    : QObject(parent), m_defaultsPath(std::move(defaultsPath)) {
    m_userPath = calderaConfigDir() + QStringLiteral("/settings.json");
    load();
}

bool AppSettings::fullscreen() const {
    return m_fullscreen;
}

void AppSettings::setFullscreen(bool fullscreen) {
    if (m_fullscreen == fullscreen) {
        return;
    }
    QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    display.insert(QStringLiteral("fullscreen"), fullscreen);
    m_values.insert(QStringLiteral("display"), display);
    m_fullscreen = fullscreen;
    emit fullscreenChanged();
}

int AppSettings::gridSize() const {
    return m_gridSize;
}

void AppSettings::setGridSize(int gridSize) {
    gridSize = clampStep(gridSize, 10, 500, 1);
    if (m_gridSize == gridSize) {
        return;
    }
    QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    display.insert(QStringLiteral("gridSize"), gridSize);
    m_values.insert(QStringLiteral("display"), display);
    m_gridSize = gridSize;
    emit gridSizeChanged();
}

int AppSettings::fontSize() const {
    return m_fontSize;
}

void AppSettings::setFontSize(int fontSize) {
    fontSize = clampStep(fontSize, 8, 25, 1);
    if (m_fontSize == fontSize) {
        return;
    }
    QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    display.insert(QStringLiteral("fontSize"), fontSize);
    m_values.insert(QStringLiteral("display"), display);
    m_fontSize = fontSize;
    emit fontSizeChanged();
}

int AppSettings::animationDuration() const {
    return m_animationDuration;
}

void AppSettings::setAnimationDuration(int animationDuration) {
    animationDuration = clampStep(animationDuration, 50, 1000, 10);
    if (m_animationDuration == animationDuration) {
        return;
    }
    QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    display.insert(QStringLiteral("animationDuration"), animationDuration);
    m_values.insert(QStringLiteral("display"), display);
    m_animationDuration = animationDuration;
    emit animationDurationChanged();
}

int AppSettings::animationDelay() const {
    return m_animationDelay;
}

void AppSettings::setAnimationDelay(int animationDelay) {
    animationDelay = clampStep(animationDelay, 50, 1000, 10);
    if (m_animationDelay == animationDelay) {
        return;
    }
    QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    display.insert(QStringLiteral("animationDelay"), animationDelay);
    m_values.insert(QStringLiteral("display"), display);
    m_animationDelay = animationDelay;
    emit animationDelayChanged();
}

QString AppSettings::gameFolder() const {
    return m_gameFolder;
}

void AppSettings::setGameFolder(const QString &gameFolder) {
    if (m_gameFolder == gameFolder) {
        return;
    }
    QJsonObject defaults = m_values.value(QStringLiteral("defaults")).toObject();
    defaults.insert(QStringLiteral("gameFolder"), gameFolder);
    m_values.insert(QStringLiteral("defaults"), defaults);
    m_gameFolder = gameFolder;
    emit gameFolderChanged();
}

QString AppSettings::proton() const {
    return m_proton;
}

void AppSettings::setProton(const QString &proton) {
    if (m_proton == proton) {
        return;
    }
    QJsonObject defaults = m_values.value(QStringLiteral("defaults")).toObject();
    defaults.insert(QStringLiteral("proton"), proton);
    m_values.insert(QStringLiteral("defaults"), defaults);
    m_proton = proton;
    emit protonChanged();
}

QString AppSettings::igdbClientId() const {
    return m_igdbClientId;
}

void AppSettings::setIgdbClientId(const QString &igdbClientId) {
    if (m_igdbClientId == igdbClientId) {
        return;
    }
    QJsonObject igdb = m_values.value(QStringLiteral("igdb")).toObject();
    igdb.insert(QStringLiteral("clientId"), igdbClientId);
    m_values.insert(QStringLiteral("igdb"), igdb);
    m_igdbClientId = igdbClientId;
    emit igdbClientIdChanged();
}

QString AppSettings::igdbClientSecret() const {
    return m_igdbClientSecret;
}

void AppSettings::setIgdbClientSecret(const QString &igdbClientSecret) {
    if (m_igdbClientSecret == igdbClientSecret) {
        return;
    }
    QJsonObject igdb = m_values.value(QStringLiteral("igdb")).toObject();
    igdb.insert(QStringLiteral("clientSecret"), igdbClientSecret);
    m_values.insert(QStringLiteral("igdb"), igdb);
    m_igdbClientSecret = igdbClientSecret;
    emit igdbClientSecretChanged();
}

bool AppSettings::devGrid() const {
    return m_devGrid;
}

void AppSettings::setDevGrid(bool devGrid) {
    if (m_devGrid == devGrid) {
        return;
    }
    QJsonObject beta = m_values.value(QStringLiteral("beta")).toObject();
    beta.insert(QStringLiteral("devGrid"), devGrid);
    m_values.insert(QStringLiteral("beta"), beta);
    m_devGrid = devGrid;
    emit devGridChanged();
}

void AppSettings::beginEdit() {
    m_committed = m_values;
    m_committedFullscreen = m_fullscreen;
    m_committedGridSize = m_gridSize;
    m_committedFontSize = m_fontSize;
    m_committedAnimationDuration = m_animationDuration;
    m_committedAnimationDelay = m_animationDelay;
    m_committedGameFolder = m_gameFolder;
    m_committedProton = m_proton;
    m_committedIgdbClientId = m_igdbClientId;
    m_committedIgdbClientSecret = m_igdbClientSecret;
    m_committedDevGrid = m_devGrid;
}

void AppSettings::save() {
    writeFile();
    beginEdit();
}

void AppSettings::discard() {
    const bool fullscreenChangedNow = m_fullscreen != m_committedFullscreen;
    const bool gridSizeChangedNow = m_gridSize != m_committedGridSize;
    const bool fontSizeChangedNow = m_fontSize != m_committedFontSize;
    const bool durationChangedNow = m_animationDuration != m_committedAnimationDuration;
    const bool delayChangedNow = m_animationDelay != m_committedAnimationDelay;
    const bool folderChangedNow = m_gameFolder != m_committedGameFolder;
    const bool protonChangedNow = m_proton != m_committedProton;
    const bool clientIdChangedNow = m_igdbClientId != m_committedIgdbClientId;
    const bool clientSecretChangedNow = m_igdbClientSecret != m_committedIgdbClientSecret;
    const bool devGridChangedNow = m_devGrid != m_committedDevGrid;
    m_values = m_committed;
    m_fullscreen = m_committedFullscreen;
    m_gridSize = m_committedGridSize;
    m_fontSize = m_committedFontSize;
    m_animationDuration = m_committedAnimationDuration;
    m_animationDelay = m_committedAnimationDelay;
    m_gameFolder = m_committedGameFolder;
    m_proton = m_committedProton;
    m_igdbClientId = m_committedIgdbClientId;
    m_igdbClientSecret = m_committedIgdbClientSecret;
    m_devGrid = m_committedDevGrid;
    if (fullscreenChangedNow) {
        emit fullscreenChanged();
    }
    if (gridSizeChangedNow) {
        emit gridSizeChanged();
    }
    if (fontSizeChangedNow) {
        emit fontSizeChanged();
    }
    if (durationChangedNow) {
        emit animationDurationChanged();
    }
    if (delayChangedNow) {
        emit animationDelayChanged();
    }
    if (folderChangedNow) {
        emit gameFolderChanged();
    }
    if (protonChangedNow) {
        emit protonChanged();
    }
    if (clientIdChangedNow) {
        emit igdbClientIdChanged();
    }
    if (clientSecretChangedNow) {
        emit igdbClientSecretChanged();
    }
    if (devGridChangedNow) {
        emit devGridChanged();
    }
}

void AppSettings::applyValues(const QJsonObject &values) {
    m_values = values;
    const QJsonObject display = m_values.value(QStringLiteral("display")).toObject();
    m_fullscreen = display.value(QStringLiteral("fullscreen")).toBool(false);
    m_gridSize = clampStep(display.value(QStringLiteral("gridSize")).toInt(50), 10, 500, 1);
    m_fontSize = clampStep(display.value(QStringLiteral("fontSize")).toInt(14), 8, 25, 1);
    m_animationDuration = clampStep(display.value(QStringLiteral("animationDuration")).toInt(400), 50, 1000, 10);
    m_animationDelay = clampStep(display.value(QStringLiteral("animationDelay")).toInt(500), 50, 1000, 10);
    const QJsonObject defaults = m_values.value(QStringLiteral("defaults")).toObject();
    m_gameFolder = defaults.value(QStringLiteral("gameFolder")).toString();
    m_proton = defaults.value(QStringLiteral("proton")).toString();
    const QJsonObject igdb = m_values.value(QStringLiteral("igdb")).toObject();
    m_igdbClientId = igdb.value(QStringLiteral("clientId")).toString();
    m_igdbClientSecret = igdb.value(QStringLiteral("clientSecret")).toString();
    const QJsonObject beta = m_values.value(QStringLiteral("beta")).toObject();
    m_devGrid = beta.value(QStringLiteral("devGrid")).toBool(true);
}

QJsonObject AppSettings::readObject(const QString &path) const {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    return doc.isObject() ? doc.object() : QJsonObject{};
}

QJsonObject AppSettings::merge(const QJsonObject &defaults, const QJsonObject &saved) const {
    QJsonObject out = saved;
    for (auto it = defaults.begin(); it != defaults.end(); ++it) {
        if (!out.contains(it.key())) {
            out.insert(it.key(), it.value());
            continue;
        }
        if (it.value().isObject() && out.value(it.key()).isObject()) {
            out.insert(it.key(), merge(it.value().toObject(), out.value(it.key()).toObject()));
        }
    }
    return out;
}

void AppSettings::load() {
    QJsonObject defaults = readObject(m_defaultsPath);
    if (defaults.isEmpty()) {
        defaults = readObject(QStringLiteral(":/settings.json"));
    }
    if (defaults.isEmpty()) {
        defaults = readObject(QStringLiteral(":/frontend/settings.json"));
    }
    const QJsonObject saved = QFile::exists(m_userPath) ? readObject(m_userPath) : QJsonObject{};
    applyValues(merge(defaults, saved));
    QJsonObject next = m_values.value(QStringLiteral("display")).toObject();
    bool rewritten = false;
    if (next.value(QStringLiteral("gridSize")).toInt(50) != m_gridSize) {
        next.insert(QStringLiteral("gridSize"), m_gridSize);
        rewritten = true;
    }
    if (next.value(QStringLiteral("fontSize")).toInt(14) != m_fontSize) {
        next.insert(QStringLiteral("fontSize"), m_fontSize);
        rewritten = true;
    }
    if (next.value(QStringLiteral("animationDuration")).toInt(400) != m_animationDuration) {
        next.insert(QStringLiteral("animationDuration"), m_animationDuration);
        rewritten = true;
    }
    if (next.value(QStringLiteral("animationDelay")).toInt(500) != m_animationDelay) {
        next.insert(QStringLiteral("animationDelay"), m_animationDelay);
        rewritten = true;
    }
    if (rewritten) {
        m_values.insert(QStringLiteral("display"), next);
    }
    QJsonObject igdb = m_values.value(QStringLiteral("igdb")).toObject();
    if (m_igdbClientId.isEmpty()) {
        m_igdbClientId = igdbEnvValue(QStringLiteral("IGDB_CLIENT_ID"), m_defaultsPath);
        igdb.insert(QStringLiteral("clientId"), m_igdbClientId);
    }
    if (m_igdbClientSecret.isEmpty()) {
        m_igdbClientSecret = igdbEnvValue(QStringLiteral("IGDB_CLIENT_SECRET"), m_defaultsPath);
        igdb.insert(QStringLiteral("clientSecret"), m_igdbClientSecret);
    }
    m_values.insert(QStringLiteral("igdb"), igdb);
    writeFile();
    beginEdit();
}

void AppSettings::writeFile() {
    QDir().mkpath(QFileInfo(m_userPath).absolutePath());
    QFile file(m_userPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }
    file.write(QJsonDocument(m_values).toJson(QJsonDocument::Indented));
}
