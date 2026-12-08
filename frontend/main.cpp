#include "gamepad.h"
#include "grid_model.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;

    GridModel grid;
    Gamepad controller;
    engine.rootContext()->setContextProperty(QStringLiteral("grid"), &grid);
    engine.rootContext()->setContextProperty(QStringLiteral("controller"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Caldera", "HomeLibrary");

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}
