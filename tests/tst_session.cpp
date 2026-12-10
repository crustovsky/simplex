#include "PlexSession.h"
#include "Settings.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <functional>

static QByteArray fixture(const char *name)
{
    QFile f(QStringLiteral(FIXTURES "/") + name);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("missing fixture %s", name);
    return f.readAll();
}

// Just enough HTTP for one request per connection.
class FakeHttp : public QTcpServer
{
public:
    struct Reply { int status; QByteArray body; };
    std::function<Reply(const QByteArray &method, const QByteArray &path, const QByteArray &head)> handler;
    QList<QByteArray> seen; // "METHOD path"

    FakeHttp()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                if (!s->peek(65536).contains("\r\n\r\n"))
                    return;
                const QByteArray head = s->readAll();
                const QList<QByteArray> first = head.left(head.indexOf('\r')).split(' ');
                seen.append(first[0] + ' ' + first[1]);
                const Reply r = handler(first[0], first[1], head);
                s->write("HTTP/1.1 " + QByteArray::number(r.status) + " X\r\nContent-Type: application/json\r\n"
                         "Connection: close\r\nContent-Length: " + QByteArray::number(r.body.size()) + "\r\n\r\n" + r.body);
                s->disconnectFromHost();
            });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }
};

class TestSession : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    FakeHttp duplex, ghost, plexTv;
    int pinPolls = 0;

    QByteArray resources() const
    {
        // The ghost's own address comes first, as plex.tv lists it; the relay comes last.
        const auto conn = [](const QString &uri, bool relay) {
            return QJsonObject{{"uri", uri}, {"local", false}, {"relay", relay}};
        };
        const QJsonObject player{{"name", "Speaker"}, {"provides", "player"}, {"clientIdentifier", "p"}};
        const QJsonObject server{
            {"name", "Duplex"}, {"provides", "server"}, {"clientIdentifier", "machine-1"},
            {"accessToken", "server-token"},
            {"connections", QJsonArray{conn(ghost.url(), false), conn(duplex.url(), false),
                                       conn("http://127.0.0.1:9", true)}}};
        return QJsonDocument(QJsonArray{player, server}).toJson();
    }

private slots:
    void init()
    {
        QFile::remove(dir.path() + "/settings.json");
        pinPolls = 0;
        for (FakeHttp *f : {&duplex, &ghost, &plexTv})
            f->seen.clear();
        duplex.handler = [](auto, auto path, auto head) -> FakeHttp::Reply {
            if (!head.toLower().contains("x-plex-token: server-token"))
                return {401, {}};
            return {path == "/library/sections" ? 200 : 404, fixture("sections_duplex.json")};
        };
        ghost.handler = [](auto, auto, auto) -> FakeHttp::Reply { return {200, fixture("sections_ghost.json")}; };
        plexTv.handler = [this](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (method == "POST" && path == "/pins?strong=true")
                return {201, fixture("pin_pending.json")};
            if (path == "/pins/410289855")
                return {200, fixture(++pinPolls < 2 ? "pin_pending.json" : "pin_authorized.json")};
            if (path == "/resources?includeHttps=1")
                return head.toLower().contains("x-plex-token: account-token-example")
                           ? FakeHttp::Reply{200, resources()} : FakeHttp::Reply{401, {}};
            return {404, {}};
        };
    }

    void signInFindsDuplexNotTheGhost()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, plexTv.url());
        QList<QUrl> opened;
        connect(&session, &PlexSession::openBrowser, this, [&](const QUrl &u) { opened.append(u); });

        session.signIn();
        QCOMPARE(session.state(), PlexSession::WaitingForSignIn);
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Connected, 10000);

        QCOMPARE(opened.size(), 1);
        QVERIFY(opened[0].toString(QUrl::FullyEncoded).contains("code=k3n9x0v4q1w8e7r6t5y4u3i2o"));
        QCOMPARE(pinPolls, 2);
        QCOMPARE(session.serverUrl(), QUrl(duplex.url()));
        QCOMPARE(session.serverToken(), "server-token");
        QCOMPARE(session.serverName(), "Duplex");
        QCOMPARE(session.libraryTitle(), "Music");
        QVERIFY(session.error().isEmpty());

        // Everything needed for the next launch is on disk.
        Settings saved(dir.path() + "/settings.json");
        QCOMPARE(saved.get("accountToken"), "account-token-example");
        QCOMPARE(saved.get("serverId"), "machine-1");
    }

    void rememberedServerNeedsNoPlexTv()
    {
        Settings settings(dir.path() + "/settings.json");
        settings.set("serverUrl", duplex.url());
        settings.set("serverToken", "server-token");
        settings.set("accountToken", "account-token-example");
        PlexSession session(settings, plexTv.url());
        session.start();
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Connected, 5000);
        QVERIFY(plexTv.seen.isEmpty());
    }

    void movedServerIsFoundAgain()
    {
        Settings settings(dir.path() + "/settings.json");
        settings.set("serverUrl", "http://127.0.0.1:9"); // nothing listens there
        settings.set("serverToken", "server-token");
        settings.set("serverId", "machine-1");
        settings.set("accountToken", "account-token-example");
        PlexSession session(settings, plexTv.url());
        session.start();
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Connected, 10000);
        QCOMPARE(session.serverUrl(), QUrl(duplex.url()));
    }

    void manualEntryWorksWithoutPlexTv()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, "http://127.0.0.1:9");
        session.connectManually(duplex.url(), " server-token ");
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Connected, 5000);
        QCOMPARE(session.serverToken(), "server-token");
    }

    void manualEntryNeverSendsTheTokenInTheClear()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, "http://127.0.0.1:9");
        session.connectManually("http://192-168-1-5.abc.plex.direct:32400", "server-token");
        QCOMPARE(session.state(), PlexSession::SignedOut);
        QVERIFY2(session.error().contains("https://"), qPrintable(session.error()));
        // Without a scheme it is taken as https, so it gets as far as trying.
        session.connectManually("127.0.0.1:9", "server-token");
        QCOMPARE(session.state(), PlexSession::Connecting);
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Unreachable, 8000);
        QVERIFY2(session.error().contains("https://127.0.0.1:9"), qPrintable(session.error()));
    }

    void aRevokedSignInLeavesNoServerToken()
    {
        Settings settings(dir.path() + "/settings.json");
        settings.set("accountToken", "revoked");
        settings.set("serverToken", "old");
        PlexSession session(settings, plexTv.url());
        session.start();
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::SignedOut, 5000);
        QVERIFY(!session.error().isEmpty());
        QVERIFY(Settings(dir.path() + "/settings.json").get("serverToken").isEmpty());
    }

    void manualEntryRejectsTheGhost()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, plexTv.url());
        session.connectManually(ghost.url(), "server-token");
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Unreachable, 5000);
        QVERIFY2(session.error().contains("no music library"), qPrintable(session.error()));
        QVERIFY(settings.get("serverUrl").isEmpty());
    }

    void wrongTokenIsNamed()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, plexTv.url());
        session.connectManually(duplex.url(), "wrong");
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Unreachable, 5000);
        QVERIFY2(session.error().contains("does not accept this token"), qPrintable(session.error()));
    }

    void revokedAccountSignsOut()
    {
        Settings settings(dir.path() + "/settings.json");
        settings.set("accountToken", "revoked");
        PlexSession session(settings, plexTv.url());
        session.start();
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::SignedOut, 5000);
        QVERIFY(!session.error().isEmpty());
        QVERIFY(settings.get("accountToken").isEmpty());
    }

    void cancelStopsPolling()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, plexTv.url());
        session.signIn();
        QTRY_VERIFY_WITH_TIMEOUT(!session.authUrl().isEmpty(), 5000);
        session.cancel();
        QCOMPARE(session.state(), PlexSession::SignedOut);
        QTest::qWait(2500);
        QCOMPARE(pinPolls, 0);
    }

    void signOutForgetsEverythingButTheClientId()
    {
        Settings settings(dir.path() + "/settings.json");
        PlexSession session(settings, plexTv.url());
        session.connectManually(duplex.url(), "server-token");
        QTRY_COMPARE_WITH_TIMEOUT(session.state(), PlexSession::Connected, 5000);
        session.signOut();
        Settings saved(dir.path() + "/settings.json");
        QVERIFY(saved.get("serverToken").isEmpty() && saved.get("serverUrl").isEmpty());
        QVERIFY(!saved.get("clientId").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSession)
#include "tst_session.moc"
