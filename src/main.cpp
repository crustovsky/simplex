#include "ArtNetwork.h"
#include "Library.h"
#include "PlexSession.h"
#include "Settings.h"

#include <QDesktopServices>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("simplex");
    app.setApplicationVersion(SIMPLEX_VERSION);
    app.setDesktopFileName("simplex");
    QQuickStyle::setStyle("Basic");

    Settings settings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json");
    PlexSession session(settings);
    QObject::connect(&session, &PlexSession::openBrowser, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });

    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    Library library(session, cacheDir);
    ArtNetworkFactory artNetwork(cacheDir + "/art");

    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&artNetwork);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Simplex", "Main");
    session.start();
    return app.exec();
}
