#include "ArtNetwork.h"
#include "Library.h"
#include "MpvPlayer.h"
#ifdef SIMPLEX_MPRIS
#include "Mpris.h"
#endif
#include "Playback.h"
#include "PlexSession.h"
#include "Settings.h"

#include <QDesktopServices>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QThreadPool>
#include <QQuickWindow>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QNetworkReply>
#include <QStandardPaths>
#include <clocale>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("simplex");
    app.setApplicationVersion(SIMPLEX_VERSION);
    app.setDesktopFileName("simplex");
    QQuickStyle::setStyle("Basic");
    setlocale(LC_NUMERIC, "C"); // libmpv insists; Qt set the user's locale above

    Settings settings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json");
    PlexSession session(settings);
    QObject::connect(&session, &PlexSession::openBrowser, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });

    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    Library library(session, cacheDir);
    ArtNetworkFactory artNetwork(cacheDir + "/art");

    MpvPlayer player(cacheDir + "/stream");
    Playback playback(player, [&library](const QString &path) {
        QNetworkReply *reply = library.get(path);
        QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    });
    playback.setDevice(settings.get("audioDevice"));
    QObject::connect(&playback, &Playback::deviceChanged, &app, [&] {
        settings.set("audioDevice", playback.device());
        settings.save();
    });
    const auto useServer = [&] { playback.setServer(session.serverUrl(), session.serverToken()); };
    QObject::connect(&session, &PlexSession::stateChanged, &playback, useServer);
    useServer();
    QObject::connect(&library, &Library::playRequested, &playback, &Playback::play);
    QObject::connect(&library, &Library::queueRequested, &playback, &Playback::add);
    // A new track may have pushed an album to the top of "recently played".
    QObject::connect(&playback, &Playback::trackChanged, &library, &Library::refreshRecentlyPlayed);

    // The queue comes back paused where it was, before anything is asked of the server.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString queuePath = dataDir + "/queue.json";
    QDir().mkpath(dataDir);
    if (QFile f(queuePath); f.open(QIODevice::ReadOnly))
        playback.restore(f.readAll());
    const auto saveQueue = [queuePath](const QByteArray &json) {
        QSaveFile f(queuePath);
        if (f.open(QIODevice::WriteOnly) && f.write(json) == json.size())
            f.commit();
    };
    QObject::connect(&playback, &Playback::changed, &app, [&] {
        QThreadPool::globalInstance()->start([saveQueue, json = playback.saved()] { saveQueue(json); });
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&] {
        QThreadPool::globalInstance()->waitForDone();
        saveQueue(playback.saved());
    });

    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&artNetwork);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Simplex", "Main");

#ifdef SIMPLEX_MPRIS
    Mpris mpris(playback, cacheDir + "/mpris", [&library](const QString &path) { return library.get(path); });
    QObject::connect(&mpris, &Mpris::quitRequested, &app, &QCoreApplication::quit);
    QObject::connect(&mpris, &Mpris::raiseRequested, &app, [&engine] {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
            window->show();
            window->requestActivate();
        }
    });
#endif
    session.start();
    return app.exec();
}
