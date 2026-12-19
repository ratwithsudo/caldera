#include "AppSettings.h"
#include "GameSearch.h"
#include "InputControls.h"
#include "GridModel.h"
#include "LibraryModel.h"
#include "ProtonVersions.h"

#include <QDir>
#include <QDirIterator>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlPropertyMap>
#include <QtQml>
#include <QTextStream>
#include <QTimer>

#include <cstdio>
#include <functional>

namespace {

/* A file URL is not a member of the Caldera module, so types like DevGrid vanish.
 * Publish a disk module with no "prefer qrc" line and search it first. */
QString installDiskModule(const QString &sourceRoot) {
    const QString importRoot = QStringLiteral("/tmp/opencode/caldera-qml-import");
    QDir moduleDir(importRoot + QStringLiteral("/Caldera"));
    moduleDir.removeRecursively();
    moduleDir.mkpath(QStringLiteral("."));

    QFile qmldirFile(moduleDir.filePath(QStringLiteral("qmldir")));
    if (!qmldirFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return {};
    }
    QTextStream qmldir(&qmldirFile);
    qmldir << "module Caldera\n";

    QDirIterator it(sourceRoot, {QStringLiteral("*.qml")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString source = QFileInfo(it.next()).absoluteFilePath();
        const QString fileName = QFileInfo(source).fileName();
        const QString typeName = QFileInfo(source).completeBaseName();
        QFile::remove(moduleDir.filePath(fileName));
        if (!QFile::link(source, moduleDir.filePath(fileName))) {
            std::fprintf(stderr, "QML dev mode: could not link %s\n", qPrintable(fileName));
            continue;
        }
        if (typeName == QLatin1String("Config") || typeName == QLatin1String("PromptGlyphs")) {
            qmldir << "singleton " << typeName << " 1.0 " << fileName << "\n";
        } else {
            qmldir << typeName << " 1.0 " << fileName << "\n";
        }
    }
    qmldir << "depends QtQuick\n";
    return importRoot;
}

bool devModeFromConfig() {
    QFile file(QStringLiteral(CALDERA_QML_SOURCE_DIR) + QStringLiteral("/Config.qml"));
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QString text = QString::fromUtf8(file.readAll());
    const int at = text.indexOf(QLatin1String("devMode:"));
    if (at < 0) {
        return false;
    }
    return text.mid(at + 8).trimmed().startsWith(QLatin1String("true"));
}

class DevReload : public QObject {
public:
    DevReload(QQmlApplicationEngine *engine, std::function<void()> load, std::function<void()> refresh, QObject *parent = nullptr)
        : QObject(parent), m_engine(engine), m_load(std::move(load)), m_refresh(std::move(refresh)) {}

    void reload() {
        if (m_loading) {
            return;
        }
        m_loading = true;
        if (m_refresh) {
            m_refresh();
        }
        m_engine->clearComponentCache();
        m_engine->clearSingletons();
        const auto roots = m_engine->rootObjects();
        for (QObject *root : roots) {
            root->deleteLater();
        }
        QTimer::singleShot(0, this, [this] {
            m_load();
            m_loading = false;
            std::fprintf(stderr, "reloaded QML from %s\n", CALDERA_QML_SOURCE_DIR);
        });
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type() == QEvent::KeyPress) {
            const auto *key = static_cast<const QKeyEvent *>(event);
            if (key->key() == Qt::Key_F5 && !key->isAutoRepeat()) {
                reload();
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QQmlApplicationEngine *m_engine = nullptr;
    std::function<void()> m_load;
    std::function<void()> m_refresh;
    bool m_loading = false;
};

} // namespace

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    AppSettings appSettings(QStringLiteral(CALDERA_SETTINGS_DEFAULT));
    if (QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GeistMono-Regular.ttf")) < 0
        || QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GeistMono-Bold.ttf")) < 0) {
        std::fprintf(stderr, "failed to load Geist Mono\n");
    }
    if (QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/promptfont.ttf")) < 0) {
        std::fprintf(stderr, "failed to load PromptFont\n");
    }

    const bool devMode = devModeFromConfig();
    if (devMode) {
        qputenv("QML_DISABLE_DISK_CACHE", "1");
    }

    QQmlApplicationEngine engine;
    if (devMode) {
        const QString importRoot = installDiskModule(QStringLiteral(CALDERA_QML_SOURCE_DIR));
        if (!importRoot.isEmpty()) {
            engine.addImportPath(importRoot);
        }
        std::fprintf(stderr, "QML dev mode: loading from %s (F5 reloads)\n", CALDERA_QML_SOURCE_DIR);
    }

    GridModel grid;
    InputControls controller;
    LibraryModel steam;
    GameSearch igdb;
    ProtonVersions proton;
    auto *buildInfo = new QQmlPropertyMap(&engine);
    buildInfo->insert(QStringLiteral("version"), QStringLiteral(CALDERA_VERSION));
    qmlRegisterSingletonInstance("Caldera", 1, 0, "BuildInfo", buildInfo);
    engine.rootContext()->setContextProperty(QStringLiteral("grid"), &grid);
    engine.rootContext()->setContextProperty(QStringLiteral("controller"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("steam"), &steam);
    engine.rootContext()->setContextProperty(QStringLiteral("igdb"), &igdb);
    engine.rootContext()->setContextProperty(QStringLiteral("proton"), &proton);
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &appSettings);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

    const auto load = [&engine] { engine.loadFromModule("Caldera", "HomeScreen"); };
    const auto refresh = [] { installDiskModule(QStringLiteral(CALDERA_QML_SOURCE_DIR)); };
    DevReload reloader(&engine, load, refresh);
    if (devMode) {
        app.installEventFilter(&reloader);
    }
    load();

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}
