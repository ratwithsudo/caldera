#include "game_search.h"
#include "gamepad.h"
#include "grid_model.h"
#include "library_model.h"
#include "proton_versions.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

#include <cstdio>

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    if (QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GeistMono-Regular.ttf")) < 0
        || QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/GeistMono-Bold.ttf")) < 0) {
        std::fprintf(stderr, "failed to load Geist Mono\n");
    }
    QQmlApplicationEngine engine;

    GridModel grid;
    Gamepad controller;
    LibraryModel steam;
    GameSearch igdb;
    ProtonVersions proton;
    engine.rootContext()->setContextProperty(QStringLiteral("grid"), &grid);
    engine.rootContext()->setContextProperty(QStringLiteral("controller"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("steam"), &steam);
    engine.rootContext()->setContextProperty(QStringLiteral("igdb"), &igdb);
    engine.rootContext()->setContextProperty(QStringLiteral("proton"), &proton);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Caldera", "HomeScreen");

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}
