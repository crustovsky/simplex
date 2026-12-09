#include "PlexParse.h"
#include "Settings.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

static QByteArray fixture(const char *name)
{
    QFile f(QStringLiteral(FIXTURES "/") + name);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("missing fixture %s", name);
    return f.readAll();
}

class TestCore : public QObject
{
    Q_OBJECT
private slots:
    void pinPending()
    {
        const auto pin = parsePin(fixture("pin_pending.json"));
        QVERIFY(pin);
        QCOMPARE(pin->id, 410289855);
        QCOMPARE(pin->code, "k3n9x0v4q1w8e7r6t5y4u3i2o");
        QCOMPARE(pin->expiresIn, 1800);
        QVERIFY(pin->authToken.isEmpty());
    }

    void pinAuthorized()
    {
        QCOMPARE(parsePin(fixture("pin_authorized.json"))->authToken, "account-token-example");
    }

    void pinGarbage()
    {
        QVERIFY(!parsePin("{\"errors\":[{\"code\":1020}]}"));
        QVERIFY(!parsePin("<html>"));
    }

    void serversOnly()
    {
        const auto servers = parseServers(fixture("resources.json"));
        QCOMPARE(servers.size(), 2); // the player is left out
        QCOMPARE(servers[0].name, "Duplex");
        QCOMPARE(servers[0].id, "machine-1");
        QCOMPARE(servers[0].accessToken, "server-token-example");
        QCOMPARE(servers[1].name, "Old box");
        QVERIFY(parseServers("{\"errors\":[]}").isEmpty());
    }

    void relayLeftOut()
    {
        const auto connections = parseServers(fixture("resources.json"))[0].connections;
        QCOMPARE(connections.size(), 2);
        QCOMPARE(connections[1], QUrl("https://192-168-1-10.abcdef0123456789.plex.direct:32500"));
    }

    void musicLibrary()
    {
        QCOMPARE(musicLibraryTitle(fixture("sections_duplex.json")), "Music");
        QVERIFY(musicLibraryTitle(fixture("sections_ghost.json")).isEmpty()); // the ghost PMS
        QVERIFY(musicLibraryTitle("not json").isEmpty());
    }

    void authLink()
    {
        QCOMPARE(authUrl("id-1", "abc", "Simplex").toString(QUrl::FullyEncoded),
                 "https://app.plex.tv/auth#?clientID=id-1&code=abc&context%5Bdevice%5D%5Bproduct%5D=Simplex");
    }

    void settingsRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.path() + "/sub/settings.json";
        Settings a(path);
        a.set("accountToken", "secret");
        a.set("serverName", "Duplex");
        QVERIFY(a.save());
        QCOMPARE(QFile::permissions(path) & ~(QFileDevice::ReadUser | QFileDevice::WriteUser),
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner);

        Settings b(path);
        QCOMPARE(b.get("accountToken"), "secret");
        b.set("accountToken", {});
        QVERIFY(b.save());
        QVERIFY(Settings(path).get("accountToken").isEmpty());
        QCOMPARE(Settings(path).get("serverName"), "Duplex");
    }
};

QTEST_APPLESS_MAIN(TestCore)
#include "tst_core.moc"
