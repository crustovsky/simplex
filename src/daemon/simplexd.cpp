// simplexd: Simplex without a window. It signs in to the music server with the same
// settings file as the app, owns a queue and plays it through mpv, and does what remote
// controls ask over HTTP (see Control.h). Made for a small machine with a sound card
// and no screen.

#include "Control.h"
#include "HttpServer.h"
#include "MpvPlayer.h"
#include "Playback.h"
#include "PlexSession.h"
#include "Settings.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTextStream>
#include <QUuid>
#include <clocale>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("simplex"); // the app's folders: its settings file signs us in
    app.setApplicationVersion(SIMPLEX_VERSION);
    setlocale(LC_NUMERIC, "C"); // mpv insists

    QCommandLineParser args;
    args.setApplicationDescription("Simplex as a headless player, controlled over HTTP (simplexctl).");
    args.addHelpOption();
    args.addVersionOption();
    args.addOption({"port", "Port to listen on (default: controlPort in settings.json, or 32600).", "port"});
    args.addOption({"lan", "Listen on every address, for remote controls on other machines (they need the token)."});
    args.addOption({"null-audio", "Play into nothing (for trying things out)."});
    args.addOption({"print-token", "Print the token remote controls on other machines need, and exit."});
    args.process(app);
    QTextStream out(stdout), err(stderr);

    Settings settings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json");
    if (settings.get("controlToken").isEmpty()) {
        settings.set("controlToken", QUuid::createUuid().toString(QUuid::WithoutBraces));
        settings.save();
    }
    if (args.isSet("print-token")) {
        out << settings.get("controlToken") << '\n';
        return 0;
    }

    PlexSession session(settings);
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QNetworkAccessManager net;
    const auto get = serverGet(net, session);
    QHash<QByteArray, QByteArray> mpvOptions;
    if (args.isSet("null-audio"))
        mpvOptions.insert("ao", "null");
    MpvPlayer player(cacheDir + "/stream-daemon", mpvOptions);
    Playback playback(player, [get](const QString &path) {
        QNetworkReply *reply = get(path);
        QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    });
    playback.setDevice(settings.get("audioDevice"));
    playback.setLeveling(settings.get("leveling") == "1");
    playback.setEq(settings.get("eq:" + playback.device()), settings.get("eqOn:" + playback.device()) == "1",
                   settings.get("eqName:" + playback.device()));
    QObject::connect(&playback, &Playback::levelingChanged, &app, [&] {
        settings.set("leveling", playback.leveling() ? "1" : "");
        settings.save();
    });
    const auto useServer = [&] { playback.setServer(session.serverUrl(), session.serverToken()); };
    QObject::connect(&session, &PlexSession::stateChanged, &playback, useServer);
    useServer();

    // The queue comes back paused where it was. Its own file: the app on the same
    // machine keeps a queue too.
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString queuePath = dataDir + "/daemon-queue.json";
    QDir().mkpath(dataDir);
    if (QFile f(queuePath); f.open(QIODevice::ReadOnly))
        playback.restore(f.readAll());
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

    Control control(playback, get, session);
    HttpServer server(control, settings.get("controlToken"));
    const int port = args.isSet("port") ? args.value("port").toInt()
                   : settings.get("controlPort").isEmpty() ? 32600 : settings.get("controlPort").toInt();
    if (!server.listen(args.isSet("lan") ? QHostAddress::Any : QHostAddress::LocalHost, port)) {
        err << "simplexd: cannot listen on port " << port << ": " << server.errorString() << '\n';
        return 1;
    }
    out << "simplexd " << SIMPLEX_VERSION << " listening on port " << server.serverPort() << '\n';
    out.flush();
    QObject::connect(&session, &PlexSession::stateChanged, &app, [&] {
        if (session.state() == PlexSession::SignedOut) {
            err << "simplexd: not signed in. Sign in with the app and copy its settings.json to "
                << QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) << '\n';
            err.flush();
        }
    });
    session.start();
    return app.exec();
}
