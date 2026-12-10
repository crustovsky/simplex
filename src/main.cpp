#include "ArtNetwork.h"
#include "Library.h"
#include "MpvPlayer.h"
#ifdef SIMPLEX_MPRIS
#include "Mpris.h"
#endif
#include "Headphones.h"
#include "Playback.h"
#include "RemotePlayer.h"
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
#include <QLibrary>
#include <QProcess>
#ifdef SIMPLEX_MPRIS
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#endif
#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QFontDatabase>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <clocale>
#include <functional>
#include <cstdlib>

// Developer aid: SIMPLEX_SCREENSHOT=<folder> walks through the screens, saves each as an
// image and exits. Used to review layouts. Run it without QT_QPA_PLATFORM=offscreen to
// get what the GPU really renders.
static void captureScreens(const QString &folder, QQmlApplicationEngine &engine, Library &library, Theme &theme)
{
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window)
        return;
    const auto child = [window](const char *name) { return window->findChild<QObject *>(name); };
    const auto first = [](QAbstractItemModel *model, const char *role) {
        // The first row, or the one SIMPLEX_SCREENSHOT_ROW names (to look at a particular artist).
        int row = qMin(qEnvironmentVariableIntValue("SIMPLEX_SCREENSHOT_ROW"), qMax(0, model->rowCount() - 1));
        // Or the album SIMPLEX_SCREENSHOT_ALBUM names by its id.
        const int albumIdRole = model->roleNames().key("albumId", -1);
        for (int i = 0; albumIdRole >= 0 && i < model->rowCount(); ++i)
            if (model->index(i, 0).data(albumIdRole).toInt() == qEnvironmentVariableIntValue("SIMPLEX_SCREENSHOT_ALBUM"))
                row = i;
        return model->index(row, 0).data(model->roleNames().key(role));
    };
    const auto go = [=](int place) { return [=] { QMetaObject::invokeMethod(window, "go", Q_ARG(QVariant, place)); }; };
    const auto section = [=](const char *name) {
        return [=] {
            QMetaObject::invokeMethod(window, "go", Q_ARG(QVariant, 1));
            QMetaObject::invokeMethod(window, "openSection", Q_ARG(QVariant, QString(name)));
        };
    };
    const auto album = [=, &library] {
        QAbstractItemModel *m = library.albums();
        QMetaObject::invokeMethod(window, "showAlbum", Q_ARG(QVariant, first(m, "albumId")),
                                  Q_ARG(QVariant, first(m, "title")), Q_ARG(QVariant, first(m, "artist")),
                                  Q_ARG(QVariant, first(m, "year")), Q_ARG(QVariant, first(m, "thumb")));
    };
    const int mode = theme.mode();

    struct Step { QString name; std::function<void()> before; };
    auto *steps = new QList<Step>{
        {"home", [] {}},
        {"library", go(1)},
        // SIMPLEX_SCREENSHOT_FILTER narrows the grid for its picture.
        {"albums", [=, &library] { section("albums")(); library.setFilter(qEnvironmentVariable("SIMPLEX_SCREENSHOT_FILTER")); }},
        {"artists", [=, &library] { library.setFilter({}); section("artists")(); }},
        {"playlists", section("playlists")},
        {"search", [=, &library] { go(2)(); library.setQuery("live"); }},
        {"settings", go(3)},
        {"headphones", [=] {
             QMetaObject::invokeMethod(window, "showHeadphones");
             Headphones::create(nullptr, nullptr)->setQuery("hd 600");
         }},
        {"album", [=] { go(0)(); album(); }},
        {"artist", [=, &library] {
             go(0)();
             QAbstractItemModel *m = library.artists();
             QMetaObject::invokeMethod(window, "showArtist", Q_ARG(QVariant, first(m, "artistId")),
                                       Q_ARG(QVariant, first(m, "title")), Q_ARG(QVariant, first(m, "thumb")));
         }},
        {"playlist", [=, &library] {
             go(0)();
             QAbstractItemModel *m = library.playlists();
             QMetaObject::invokeMethod(window, "showPlaylist", Q_ARG(QVariant, first(m, "playlistId")),
                                       Q_ARG(QVariant, first(m, "title")));
         }},
        {"nowplaying", [=] { go(0)(); window->setProperty("queueOpen", true); }},
        {"queue", [=] { child("nowPlaying")->setProperty("showQueue", true); }},
        {"light-queue", [&theme] { theme.setMode(2); }},
        {"light-nowplaying", [=] { child("nowPlaying")->setProperty("showQueue", false); }},
        {"light-home", [=] { window->setProperty("queueOpen", false); }},
        {"light-album", album},
    };
    auto *timer = new QTimer(window);
    timer->setInterval(1800);
    auto *next = new int(-1);
    QObject::connect(timer, &QTimer::timeout, window, [=, &theme] {
        if (*next >= 0)
            window->grabWindow().save(folder + "/" + steps->at(*next).name + ".png");
        if (++*next == steps->size()) {
            theme.setMode(mode);  // as the user had it
            std::_Exit(0);        // not a real session: leave the saved queue alone
        }
        steps->at(*next).before();
    });
    QTimer::singleShot(3500, timer, [timer] { timer->start(); });
}

int main(int argc, char *argv[])
{
    // Ask for 8 bits per colour channel. Left to itself, Qt on Wayland with OpenGL was
    // given a 16-bit (5-6-5) window here, which turns every soft gradient into bands.
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setRedBufferSize(8);
    format.setGreenBufferSize(8);
    format.setBlueBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);

#ifdef Q_OS_LINUX
    // File dialogs come from the desktop portal, in a window of their own. Any other
    // platform theme (qt6ct, or none) has no dialog to offer an app without QtWidgets,
    // and Qt then draws a small one of its own inside our window. Nothing else of the
    // theme is used here: font, colours and icons are our own.
    // The user's own choice goes back into the environment once Qt has read it, for
    // whatever we start (a browser for the sign-in).
    const QByteArray usersTheme = qgetenv("QT_QPA_PLATFORMTHEME");
    qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
#endif
    QGuiApplication app(argc, argv);
#ifdef Q_OS_LINUX
    if (usersTheme.isEmpty())
        qunsetenv("QT_QPA_PLATFORMTHEME");
    else
        qputenv("QT_QPA_PLATFORMTHEME", usersTheme);
#endif
#ifdef Q_OS_LINUX
    // Vulkan where there is one: about 12 MB less than OpenGL here (Mesa, AMD). Left
    // alone when the user chose a renderer through Qt's own variables. Whether it
    // really works shows only when the window is drawn; see the fallback further down.
    const bool tryVulkan = !qEnvironmentVariableIsSet("QSG_RHI_BACKEND") && !qEnvironmentVariableIsSet("QT_QUICK_BACKEND")
                           && QLibrary("vulkan", 1).load();
    if (tryVulkan)
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
#else
    const bool tryVulkan = false;
#endif
    app.setApplicationName("simplex");
    app.setApplicationVersion(SIMPLEX_VERSION);
    app.setDesktopFileName("simplex-player"); // also the window's class; the folders stay "simplex"
    app.setWindowIcon(QIcon(":/simplex.svg"));
    QQuickStyle::setStyle("SimplexStyle"); // qml/style: a few controls of our own
    QQuickStyle::setFallbackStyle("Basic");
    setlocale(LC_NUMERIC, "C"); // libmpv insists; Qt set the user's locale above

    // One instance per data folder (so a run with its own XDG_DATA_HOME stands apart).
    // A second launch tells the first to show its window, and leaves.
    QString instanceName = "simplex-" + QString::fromLatin1(QCryptographicHash::hash(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation).toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
#ifdef Q_OS_LINUX
    // In the user's own runtime folder, where nobody else can listen under our name.
    if (const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation); !runtime.isEmpty())
        instanceName = runtime + '/' + instanceName;
#endif
    {
        QLocalSocket running;
        running.connectToServer(instanceName);
        if (running.waitForConnected(500))
            return 0;
    }
    QLocalServer instance;
    instance.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(instanceName); // what a crashed run left behind
    instance.listen(instanceName);

    Settings settings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json");
    PlexSession session(settings);
    QObject::connect(&session, &PlexSession::openBrowser, &app, [](const QUrl &url) { QDesktopServices::openUrl(url); });

    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    Library library(session, cacheDir);
    ArtNetworkFactory artNetwork(cacheDir + "/art");

    // The sound comes from here, or from a headless player elsewhere ("remoteHost" and
    // "remoteToken" in the settings file; Settings then offers to play on it).
    MpvPlayer mpv(cacheDir + "/stream");
    Playback *playing = nullptr;
    RemotePlayer remotePlayer([&playing] { return playing->saved(); });
    PlayerSwitch player(mpv, remotePlayer);
    Playback playback(player, [&library](const QString &path) {
        QNetworkReply *reply = library.get(path);
        QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    });
    playing = &playback;
    playback.setRemoteHost(settings.get("remoteHost"));
    QObject::connect(&playback, &Playback::remoteChanged, &app, [&] {
        if (playback.remote() == player.remote())
            return;
        player.useRemote(playback.remote());
        if (playback.remote()) {
            remotePlayer.connectTo(settings.get("remoteHost"), settings.get("remoteToken"));
        } else {
            remotePlayer.disconnectFromPlayer();
            playback.adopt(playback.saved(), false, true); // what was playing there waits here, paused
        }
        settings.set("playRemote", playback.remote() ? "1" : "");
        settings.save();
    });
    QObject::connect(&remotePlayer, &RemotePlayer::connectedChanged, &app,
                     [&] { playback.setRemoteConnected(remotePlayer.connected()); });
    QObject::connect(&remotePlayer, &RemotePlayer::adopt, &app,
                     [&](const QByteArray &saved, bool paused) { playback.adopt(saved, false, paused); });
    playback.setDevice(settings.get("audioDevice"));
    playback.setLeveling(settings.get("leveling") == "1");
    QObject::connect(&playback, &Playback::levelingChanged, &app, [&] {
        settings.set("leveling", playback.leveling() ? "1" : "");
        settings.save();
    });
    // Headphone correction is kept per output device: the file's text and whether it is on.
    const auto useEq = [&] {
        playback.setEq(settings.get("eq:" + playback.device()), settings.get("eqOn:" + playback.device()) == "1",
                       settings.get("eqName:" + playback.device()));
    };
    useEq();
    QObject::connect(&playback, &Playback::deviceChanged, &app, [&, useEq] {
        settings.set("audioDevice", playback.device());
        settings.save();
        useEq();
    });
    QObject::connect(&playback, &Playback::eqEdited, &app, [&] {
        settings.set("eq:" + playback.device(), playback.eqText());
        settings.set("eqOn:" + playback.device(), playback.eqEnabled() ? "1" : "");
        settings.set("eqName:" + playback.device(), playback.eqName());
        settings.save();
    });
    // Corrections can also be looked up by headphone model, in AutoEq's published results.
    Headphones headphones(QUrl("https://raw.githubusercontent.com/jaakkopasanen/AutoEq/master/results/"), cacheDir + "/autoeq");
    QObject::connect(&headphones, &Headphones::picked, &playback, &Playback::useEq);
    const auto useServer = [&] { playback.setServer(session.serverUrl(), session.serverToken()); };
    QObject::connect(&session, &PlexSession::stateChanged, &playback, useServer);
    useServer();
    // How the albums are sorted is kept: the key, and the direction when it was chosen.
    if (settings.get("albumSort").length() > 0) {
        library.setSort(settings.get("albumSort").toInt());
        library.setDescending(settings.get("albumSortDescending") == "1");
    }
    library.setSource(settings.get("albumSource").toInt());
    library.setArtistsDescending(settings.get("artistsDescending") == "1");
    QObject::connect(&library, &Library::sortChanged, &app, [&] {
        settings.set("albumSort", QString::number(library.sort()));
        settings.set("albumSortDescending", library.descending() ? "1" : "0");
        settings.set("albumSource", library.source() ? QString::number(library.source()) : QString());
        settings.set("artistsDescending", library.artistsDescending() ? "1" : "");
        settings.save();
    });
    // The heart is a rating on the server (Plex's /:/rate; 10 is five stars, 0 none).
    QObject::connect(&playback, &Playback::rated, &app, [&library, &playback](int trackId, int rating) {
        QNetworkReply *reply = library.send("PUT", QString("/:/rate?key=%1&identifier=com.plexapp.plugins.library&rating=%2")
                                                       .arg(trackId).arg(rating));
        QObject::connect(reply, &QNetworkReply::finished, &playback, [&playback, reply, trackId, rating] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError)
                playback.rateFailed(trackId, rating);
        });
    });
    QObject::connect(&library, &Library::playRequested, &playback, &Playback::play);
    QObject::connect(&library, &Library::queueRequested, &playback, &Playback::add);
    // A new track may have pushed an album to the top of "recently played".
    // (The signal also fires when the queue around the track changes; that needs no request.)
    QObject::connect(&playback, &Playback::trackChanged, &library, [&, last = 0]() mutable {
        if (playback.trackId() != std::exchange(last, playback.trackId()))
            library.refreshRecentlyPlayed();
        library.showLevels(playback.streamId()); // the waveform in the seek bar
    });

    // The queue comes back paused where it was, before anything is asked of the server.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString queuePath = dataDir + "/queue.json";
    QDir().mkpath(dataDir);
    if (QFile f(queuePath); f.open(QIODevice::ReadOnly))
        playback.restore(f.readAll());
    if (settings.get("playRemote") == "1")
        playback.setRemote(true); // as it was left; the player there says what it holds now
    // The restored queue is as old as its file: once there is a connection, ask what the
    // server knows about its tracks now (loved, measured loudness, the stream for the waveform).
    QObject::connect(&library, &Library::tracksFetched, &playback, &Playback::refresh);
    const auto refreshQueue = [&session, &library, &playback] {
        static bool asked = false;
        if (asked || session.state() != PlexSession::Connected)
            return;
        asked = true;
        QList<int> ids;
        for (const Track &t : playback.tracks())
            ids.append(t.id);
        library.fetchTracks(ids);
    };
    QObject::connect(&session, &PlexSession::stateChanged, &app, refreshQueue);
    refreshQueue();
    const auto saveQueue = [queuePath](const QByteArray &json) {
        QSaveFile f(queuePath);
        if (f.open(QIODevice::WriteOnly) && f.write(json) == json.size())
            f.commit();
    };
    QThreadPool saver; // one thread, so saves land in the order they were asked for
    saver.setMaxThreadCount(1);
    QObject::connect(&playback, &Playback::changed, &app, [&] {
        saver.start([saveQueue, json = playback.snapshot()] { saveQueue(json()); });
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&] {
        saver.waitForDone();
        saveQueue(playback.saved());
    });

    // The interface takes its tint from the cover that is playing.
    // The typeface is "font" in the settings file, written out the first time to be
    // found. A family that is not installed (or "system") leaves the system's font.
    if (settings.get("font").isEmpty()) {
        settings.set("font", "Iosevka");
        settings.save();
    }
    if (const QString family = settings.get("font"); QFontDatabase::hasFamily(family)) {
        QFont font = app.font();
        font.setFamily(family);
        font.setStyleName({}); // the system font may name a style ("Regular"), which would rule out bold
        app.setFont(font);
    }

    Theme theme(settings, [&library](const QString &path) { return library.get(path); });
    const auto tint = [&] { theme.setArt(playback.thumb()); };
    QObject::connect(&playback, &Playback::trackChanged, &theme, tint);
    QObject::connect(&session, &PlexSession::stateChanged, &theme, tint); // again once connected
    tint();

    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&artNetwork);
    engine.addImageProvider("backdrop", theme.imageProvider());
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Simplex", "Main");

    // The window's real scale, for loading pictures at the pixels they cover. It is only
    // known once the window is on a screen, and changes when it moves to another one.
    struct RatioWatcher : QObject {
        Theme &theme;
        explicit RatioWatcher(Theme &t) : theme(t) {}
        bool eventFilter(QObject *object, QEvent *event) override
        {
            if (event->type() == QEvent::DevicePixelRatioChange || event->type() == QEvent::Expose)
                theme.setPixelRatio(static_cast<QWindow *>(object)->devicePixelRatio());
            return false;
        }
    } ratioWatcher(theme);
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
        theme.setPixelRatio(window->devicePixelRatio());
        window->installEventFilter(&ratioWatcher);
        // Vulkan was there but could not draw (no usable device): start again on OpenGL.
        // Without this connection Qt ends the program with an error box.
        QObject::connect(window, &QQuickWindow::sceneGraphError, &app, [&](QQuickWindow::SceneGraphError, const QString &message) {
            qWarning("%s", qPrintable(message));
            if (!tryVulkan) { // OpenGL was the second try: give up
                QCoreApplication::exit(1);
                return;
            }
            instance.close(); // or the new run would take this one for the running instance
            QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
            env.insert("QSG_RHI_BACKEND", "opengl");
            QProcess next;
            next.setProgram(QCoreApplication::applicationFilePath());
            next.setArguments(QCoreApplication::arguments().mid(1));
            next.setProcessEnvironment(env);
            next.startDetached();
            std::_Exit(0); // at once: nothing here may save over what the new run reads
        });
    }

    const auto showWindow = [&engine] {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0))) {
            window->show();
            window->raise();
            window->requestActivate();
        }
    };

#ifdef SIMPLEX_MPRIS
    Mpris mpris(playback, cacheDir + "/mpris", [&library](const QString &path) { return library.get(path); });
    QObject::connect(&mpris, &Mpris::quitRequested, &app, &QCoreApplication::quit);
    QObject::connect(&mpris, &Mpris::raiseRequested, &app, showWindow);
#endif

    // With a tray icon, closing the window only hides it and the music goes on.
    // Without a tray host there is no way back to a hidden window, so closing quits.
    Tray tray(playback, app.windowIcon());
    bool trayInUse = false;
    const auto useTray = [&] {
        // The bar may come and go; the tray registers again by itself, the rest is set up once.
        if (!tray.start() || std::exchange(trayInUse, true))
            return;
        app.setQuitOnLastWindowClosed(false);
        QObject::connect(&tray, &Tray::quitRequested, &app, &QCoreApplication::quit);
        QObject::connect(&tray, &Tray::toggleWindowRequested, &app, [&engine, showWindow] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            if (!window)
                return;
            if (window->isVisible())
                window->hide();
            else
                showWindow();
        });
    };
#ifdef SIMPLEX_MPRIS
    // Started together with the desktop, the bar that hosts the tray may not be up yet:
    // wait for it to appear on the bus.
    const QString trayHost = "org.kde.StatusNotifierWatcher";
    QDBusServiceWatcher trayWatcher(trayHost, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForRegistration);
    QObject::connect(&trayWatcher, &QDBusServiceWatcher::serviceRegistered, &app, useTray);
    if (QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface(); bus && bus->isServiceRegistered(trayHost))
        useTray();
#else
    useTray();
#endif
    // A second launch asks this one to show its window.
    QObject::connect(&instance, &QLocalServer::newConnection, &app, [&] {
        while (QLocalSocket *asker = instance.nextPendingConnection())
            asker->deleteLater();
        showWindow();
    });
    session.start();

    if (const QString shots = qEnvironmentVariable("SIMPLEX_SCREENSHOT"); !shots.isEmpty())
        captureScreens(shots, engine, library, theme);
    return app.exec();
}
