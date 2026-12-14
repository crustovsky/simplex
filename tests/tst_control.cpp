#include "Control.h"
#include "FakeHttp.h"
#include "HttpServer.h"
#include "Playback.h"
#include "Player.h"
#include "PlexSession.h"
#include "RemotePlayer.h"
#include "DuplexParse.h"
#include "Settings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTemporaryDir>
#include <QTest>

class FakePlayer : public Player
{
public:
    void setAuthHeader(const QByteArray &, const QByteArray &) override {}
    void load(const QList<QUrl> &, int index, double, bool paused) override { emit indexChanged(index); emit pausedChanged(paused); }
    void update(const QList<QUrl> &, int) override {}
    void setRepeat(Repeat) override {}
    void setPaused(bool paused) override { emit pausedChanged(paused); }
    void seek(double s) override { emit positionChanged(s); }
    void jump(int index) override { emit indexChanged(index); }
    void stop() override {}
    QList<AudioDevice> devices() const override { return {}; }
    void setDevice(const QString &) override {}
    void setEq(const Eq &) override {}
    void setGain(double) override {}
};

// The remote control's requests against a fake player and a fake music server.
class TestControl : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    FakeHttp music;

    struct Rig {
        Settings settings;
        PlexSession session;
        QNetworkAccessManager net;
        FakePlayer player;
        Playback playback;
        Control control;
        Rig(const QString &dir, const QString &url)
            : settings(dir + "/settings.json"), session(settings, "http://127.0.0.1:9"),
              playback(player, [](const QString &) {}), control(playback, serverGet(net, session), session)
        {
            session.connectManually(url, "server-token");
            playback.setServer(QUrl(url), "server-token");
        }
        // One request, waited for.
        QPair<int, QJsonObject> ask(const QByteArray &method, const QString &address)
        {
            const QUrl url(address);
            int status = 0;
            QJsonObject body;
            control.handle(method, url.path(), QUrlQuery(url), {}, [&](int s, const QJsonObject &b) { status = s; body = b; });
            (void)QTest::qWaitFor([&] { return status != 0; }, 3000);
            return {status, body};
        }
    };
    QString url() const { return QString("http://127.0.0.1:%1").arg(music.serverPort()); }

private slots:
    void init()
    {
        QFile::remove(dir.path() + "/settings.json");
        music.seen.clear();
        music.handler = [](auto, auto path, auto) -> FakeHttp::Reply {
            if (path == "/library/sections")
                return {200, fixture("sections_duplex.json")};
            if (path == "/library/metadata/42/children")
                return {200, fixture("album_children.json")};
            if (path == "/library/metadata/7/children")
                return {404, "{}"};
            if (path.startsWith("/hubs/search"))
                return {200, fixture("search.json")};
            return {200, "{}"};
        };
    }

    void playsAnAlbumAndFollowsCommands()
    {
        Rig r(dir.path(), url());
        QTRY_COMPARE(r.session.state(), PlexSession::Connected);
        QCOMPARE(r.ask("GET", "/status").second["state"].toString(), "stopped");

        auto [status, now] = r.ask("POST", "/play?album=42&index=1");
        QCOMPARE(status, 200);
        QCOMPARE(now["state"].toString(), "playing");
        QCOMPARE(now["index"].toInt(), 1);
        const int length = now["length"].toInt();
        QVERIFY(length > 2);
        QVERIFY(!now["track"].toObject()["title"].toString().isEmpty());

        QCOMPARE(r.ask("POST", "/pause").second["state"].toString(), "paused");
        QCOMPARE(r.ask("POST", "/pause").second["state"].toString(), "paused"); // nothing changes: still an answer
        QCOMPARE(r.ask("POST", "/toggle").second["state"].toString(), "playing");
        QCOMPARE(r.ask("POST", "/seek?position=30").second["position"].toDouble(), 30.0);
        QCOMPARE(r.ask("POST", "/seek?by=-10").second["position"].toDouble(), 20.0);
        QCOMPARE(r.ask("POST", "/next").second["index"].toInt(), 2);
        QCOMPARE(r.ask("POST", "/jump?index=0").second["index"].toInt(), 0);
        QCOMPARE(r.ask("POST", "/repeat?mode=one").second["repeat"].toString(), "one");
        QCOMPARE(r.ask("POST", "/shuffle?on=1").second["shuffle"].toBool(), true);
        QCOMPARE(r.ask("POST", "/remove?index=1").second["length"].toInt(), length - 1);
        QCOMPARE(r.ask("POST", "/add?album=42").second["length"].toInt(), 2 * length - 1);
        QCOMPARE(r.ask("GET", "/queue").second["tracks"].toArray().size(), 2 * length - 1);
        QCOMPARE(r.ask("POST", "/stop").second["state"].toString(), "stopped");
    }

    void refusesWhatMakesNoSense()
    {
        Rig r(dir.path(), url());
        QTRY_COMPARE(r.session.state(), PlexSession::Connected);
        QCOMPARE(r.ask("POST", "/play").first, 400);
        QCOMPARE(r.ask("POST", "/play?album=../../identity").first, 400); // ids are numbers
        QCOMPARE(r.ask("POST", "/play?track=1,x").first, 400);
        QCOMPARE(r.ask("POST", "/play?album=7").first, 404);
        QCOMPARE(r.ask("POST", "/jump?index=3").first, 400);
        QCOMPARE(r.ask("POST", "/seek").first, 400);
        QCOMPARE(r.ask("POST", "/repeat?mode=twice").first, 400);
        QCOMPARE(r.ask("POST", "/dance").first, 404);
        QCOMPARE(r.ask("GET", "/search").first, 400);
        QVERIFY(!r.ask("POST", "/dance").second["error"].toString().isEmpty());
    }

    void searchGivesIds()
    {
        Rig r(dir.path(), url());
        QTRY_COMPARE(r.session.state(), PlexSession::Connected);
        const auto [status, found] = r.ask("GET", "/search?q=some%20thing");
        QCOMPARE(status, 200);
        const int hits = found["artists"].toArray().size() + found["albums"].toArray().size() + found["tracks"].toArray().size();
        QVERIFY(hits > 0);
        QVERIFY(music.seen.last().contains("query=some%20thing"));

        // An artist's albums, newest first.
        music.handler = [](auto, auto path, auto) -> FakeHttp::Reply {
            if (path == "/library/metadata/5/children")
                return {200, R"({"MediaContainer":{"Metadata":[
                    {"ratingKey":"1","title":"First","parentTitle":"Them","year":1994},
                    {"ratingKey":"2","title":"Second","parentTitle":"Them","year":1997}]}})"};
            return {404, "{}"};
        };
        const QJsonArray albums = r.ask("GET", "/albums?artist=5").second["albums"].toArray();
        QCOMPARE(albums.size(), 2);
        QCOMPARE(albums[0].toObject()["title"].toString(), "Second");
        QCOMPARE(albums[0].toObject()["id"].toInt(), 2);
        QCOMPARE(r.ask("GET", "/albums?artist=6").first, 404);
        QCOMPARE(r.ask("GET", "/albums?artist=../5").first, 400);
    }

    // Over HTTP, with what to do in a form body as Qt and curl -d send it.
    void overHttp()
    {
        Rig r(dir.path(), url());
        QTRY_COMPARE(r.session.state(), PlexSession::Connected);
        HttpServer http(r.control, "secret");
        QVERIFY(http.listen(QHostAddress::LocalHost));
        const QString base = QString("http://127.0.0.1:%1").arg(http.serverPort());
        QNetworkAccessManager net;
        const auto send = [&](const QByteArray &verb, const QString &path, const QByteArray &body = {}) {
            QNetworkRequest request{QUrl(base + path)};
            if (!body.isEmpty())
                request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
            QNetworkReply *reply = net.sendCustomRequest(request, verb, body);
            (void)QTest::qWaitFor([reply] { return reply->isFinished(); }, 3000);
            reply->deleteLater();
            return qMakePair(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                             QJsonDocument::fromJson(reply->readAll()).object());
        };
        QCOMPARE(send("POST", "/play", "album=42").second["state"].toString(), "playing");
        QCOMPARE(send("POST", "/seek", "position=12").second["position"].toDouble(), 12.0);
        QCOMPARE(send("GET", "/status").first, 200);
        QCOMPARE(send("POST", "/nothing").first, 404);
    }

    // What a browser needs: the page for anyone, everything else for those with the token,
    // the cover through the player, and the queue in parts.
    void servesABrowser()
    {
        Rig r(dir.path(), url());
        QTRY_COMPARE(r.session.state(), PlexSession::Connected);
        const auto handler = music.handler;
        music.handler = [handler](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (path.startsWith("/photo/:/transcode"))
                return {200, "a picture"};
            return handler(method, path, head);
        };
        HttpServer http(r.control, "secret");
        QVERIFY(http.listen(QHostAddress::LocalHost));
        const QByteArray here = "127.0.0.1:" + QByteArray::number(http.serverPort());
        QNetworkAccessManager net;
        struct Got { int status; QByteArray type, body; };
        const auto send = [&](const QByteArray &verb, const QString &path, const QList<QPair<QByteArray, QByteArray>> &headers = {}) {
            QNetworkRequest request{QUrl("http://" + here + path)};
            for (const auto &[name, value] : headers)
                request.setRawHeader(name, value);
            QNetworkReply *reply = net.sendCustomRequest(request, verb);
            (void)QTest::qWaitFor([reply] { return reply->isFinished(); }, 3000);
            reply->deleteLater();
            return Got{reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                       reply->header(QNetworkRequest::ContentTypeHeader).toByteArray(), reply->readAll()};
        };
        const QPair<QByteArray, QByteArray> elsewhere{"Host", "player.lan:32600"}, token{"Authorization", "Bearer secret"};

        // The page goes to anyone; what it then asks needs the token.
        const Got page = send("GET", "/", {elsewhere});
        QCOMPARE(page.status, 200);
        QVERIFY(page.type.startsWith("text/html"));
        QVERIFY(page.body.contains("<title>Simplex</title>"));
        QCOMPARE(send("GET", "/status", {elsewhere}).status, 401);
        QCOMPARE(send("GET", "/status", {elsewhere, token}).status, 200);
        QCOMPARE(send("GET", "/cover", {elsewhere}).status, 401);

        // Opened on this machine, our own page needs none; a page from elsewhere does.
        QCOMPARE(send("POST", "/pause", {{"Origin", "http://" + here}}).status, 200);
        QCOMPARE(send("POST", "/pause", {{"Origin", "http://example.com"}}).status, 401);
        QCOMPARE(send("POST", "/pause", {elsewhere, {"Origin", "http://player.lan:32600"}}).status, 401);

        QCOMPARE(send("GET", "/cover").status, 404); // nothing playing
        QCOMPARE(send("POST", "/play?album=42").status, 200);
        const int album = r.playback.tracks()[0].albumId;
        QCOMPARE(send("GET", QString("/cover?album=%1").arg(album + 1)).status, 404); // not the one playing
        const Got cover = send("GET", QString("/cover?album=%1&size=300").arg(album));
        QCOMPARE(cover.status, 200);
        QCOMPARE(cover.type, "image/jpeg");
        QCOMPARE(cover.body, "a picture");
        QVERIFY(music.seen.last().contains("width=300&height=300"));
        QVERIFY(music.seen.last().contains("%2Flibrary%2Fmetadata%2F"));

        const QJsonObject part = QJsonDocument::fromJson(send("GET", "/queue?from=1&count=2").body).object();
        QCOMPARE(part["from"].toInt(), 1);
        QCOMPARE(part["tracks"].toArray().size(), 2);
        QCOMPARE(part["tracks"].toArray()[0].toObject()["id"], r.playback.tracks()[1].id);
    }

    // The app as a remote control: its own Playback over a RemotePlayer, against the daemon.
    void theAppPlaysOnTheDaemon()
    {
        Rig daemon(dir.path(), url());
        QTRY_COMPARE(daemon.session.state(), PlexSession::Connected);
        HttpServer http(daemon.control, "secret");
        QVERIFY(http.listen(QHostAddress::LocalHost));

        FakePlayer local;
        Playback *app = nullptr;
        RemotePlayer remote([&app] { return app->saved(); });
        PlayerSwitch both(local, remote);
        Playback playback(both, [](const QString &) {});
        app = &playback;
        playback.setServer(QUrl(url()), "server-token");
        connect(&remote, &RemotePlayer::adopt, &playback,
                [&](const QByteArray &saved, bool paused) { playback.adopt(saved, false, paused); });
        both.useRemote(true);
        remote.connectTo(QString("127.0.0.1:%1").arg(http.serverPort()), {});
        QTRY_VERIFY(remote.connected());

        // What is played here plays there.
        const QList<Track> album = parseTracks(fixture("album_children.json"));
        playback.play(album, 1);
        QTRY_COMPARE(daemon.playback.tracks().size(), album.size());
        QTRY_COMPARE(daemon.playback.index(), 1);
        QTRY_VERIFY(!daemon.playback.paused());
        QTRY_VERIFY(!playback.paused());

        // Commands go across, and what the daemon then does comes back.
        playback.next();
        QTRY_COMPARE(daemon.playback.index(), 2);
        QTRY_COMPARE(playback.index(), 2);
        playback.setPaused(true);
        QTRY_VERIFY(daemon.playback.paused());
        QTRY_VERIFY(playback.paused());
        playback.seek(42);
        QTRY_COMPARE(daemon.playback.position(), 42.0);
        playback.remove(0);
        QTRY_COMPARE(daemon.playback.tracks().size(), album.size() - 1);
        QCOMPARE(daemon.playback.index(), 1); // still the same track

        // Another remote control moves on and then replaces the queue: the app follows.
        daemon.ask("POST", "/jump?index=0");
        QTRY_COMPARE(playback.index(), 0);
        daemon.playback.play(album.mid(0, 2), 1);
        QTRY_COMPARE(playback.tracks().size(), 2);
        QTRY_COMPARE(playback.index(), 1);
        daemon.ask("POST", "/stop");
        QTRY_VERIFY(!playback.active());
    }
};

QTEST_GUILESS_MAIN(TestControl)
#include "tst_control.moc"
