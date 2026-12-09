#include "ArtNetwork.h"
#include "Library.h"
#include "MpvPlayer.h"
#ifdef SIMPLEX_MPRIS
#include "Mpris.h"
#endif
#include "Playback.h"
#include "PlexSession.h"
#include "Settings.h"
#include "Theme.h"
#include "Tray.h"

#include <QDesktopServices>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QThreadPool>
#include <QTimer>
#include <QQuickWindow>
#include <QGuiApplication>
#include <QIcon>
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
    app.setWindowIcon(QIcon(":/simplex.svg"));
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

    // The interface takes its tint from the cover that is playing.
    Theme theme(settings, [&library](const QString &path) { return library.get(path); });
    const auto tint = [&] { theme.setArt(playback.thumb()); };
    QObject::connect(&playback, &Playback::trackChanged, &theme, tint);
    tint();

    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&artNetwork);
    engine.addImageProvider("backdrop", theme.imageProvider());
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

    // With a tray icon, closing the window only hides it and the music goes on.
    // Without a tray host there is no way back to a hidden window, so closing quits.
    Tray tray(playback, app.windowIcon());
    if (tray.available()) {
        app.setQuitOnLastWindowClosed(false);
        QObject::connect(&tray, &Tray::quitRequested, &app, &QCoreApplication::quit);
        QObject::connect(&tray, &Tray::toggleWindowRequested, &app, [&engine] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            if (!window)
                return;
            if (window->isVisible()) {
                window->hide();
            } else {
                window->show();
                window->requestActivate();
            }
        });
    }
    session.start();

    // Developer aid: SIMPLEX_SCREENSHOT=<folder> saves the library and Now Playing
    // screens as images after a few seconds and quits. Used to review the look.
    if (const QString shots = qEnvironmentVariable("SIMPLEX_SCREENSHOT"); !shots.isEmpty()) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
        QTimer::singleShot(5000, &app, [=] {
            window->grabWindow().save(shots + "/library.png");
            window->setProperty("queueOpen", true);
            QTimer::singleShot(1500, window, [=] {
                window->grabWindow().save(shots + "/nowplaying.png");
                QCoreApplication::quit();
            });
        });
    }
    return app.exec();
}
