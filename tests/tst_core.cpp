#include "AlbumsModel.h"
#include "DuplexParse.h"
#include "PlexParse.h"
#include "TracksModel.h"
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
        QCOMPARE(musicLibraryKey(fixture("sections_duplex.json")), "1");
        QVERIFY(musicLibraryTitle(fixture("sections_ghost.json")).isEmpty()); // the ghost PMS
        QVERIFY(musicLibraryTitle("not json").isEmpty());
    }

    void authLink()
    {
        QCOMPARE(authUrl("id-1", "abc", "Simplex").toString(QUrl::FullyEncoded),
                 "https://app.plex.tv/auth#?clientID=id-1&code=abc&context%5Bdevice%5D%5Bproduct%5D=Simplex");
    }

    void albums()
    {
        const auto albums = parseAlbums(fixture("albums.json"));
        QCOMPARE(albums.size(), 5);
        QCOMPARE(albums[0].id, 4728);
        QCOMPARE(albums[0].title, "Massive Cauldron of Chaos");
        QCOMPARE(albums[0].artist, "1349");
        QCOMPARE(albums[0].year, 2014);
        QCOMPARE(albums[0].thumb, "/library/metadata/4728/thumb/1643622417");
        QCOMPARE(albums[4].year, 0); // no date tag
        QVERIFY(parseAlbums("nope").isEmpty());
    }

    void tracks()
    {
        const auto tracks = parseTracks(fixture("album_children.json"));
        QCOMPARE(tracks.size(), 10);
        QCOMPARE(tracks[0].id, 4738);
        QCOMPARE(tracks[0].title, "Cauldron");
        QCOMPARE(tracks[0].artist, "1349");
        QCOMPARE(tracks[0].albumId, 4728);
        QCOMPARE(tracks[0].disc, 1);
        QCOMPARE(tracks[0].index, 1);
        QCOMPARE(tracks[0].durationMs, 261986);
        QCOMPARE(tracks[0].partKey, "/library/parts/4738/1643622417/file.flac");
    }

    void durations()
    {
        QCOMPARE(formatDuration(261986), "4:22");
        QCOMPARE(formatDuration(59499), "0:59");
        QCOMPARE(formatDuration(3723000), "1:02:03");
    }

    void albumSortAndFilter()
    {
        AlbumsModel model;
        model.setAlbums({{1, "Beta", "Zed", 9, 2001, 300, {}}, {2, "alpha", "Abe", 8, 1999, 100, {}},
                         {3, "Gamma", "Abe", 8, 1990, 200, {}}, {4, "Delta", "Mid", 7, 0, 400, {}}});
        const auto ids = [&] {
            QList<int> out;
            for (int i = 0; i < model.rowCount(); ++i)
                out.append(model.at(i).id);
            return out;
        };
        QCOMPARE(ids(), QList<int>({4, 1, 3, 2})); // date added, newest first
        model.setSort(AlbumsModel::Year);
        QCOMPARE(ids(), QList<int>({1, 2, 3, 4})); // newest first, undated last
        model.setSort(AlbumsModel::Artist);
        QCOMPARE(ids(), QList<int>({3, 2, 4, 1})); // artist, then year
        model.setSort(AlbumsModel::Title);
        QCOMPARE(ids(), QList<int>({2, 1, 4, 3})); // case does not matter
        model.setFilter(" ABE ");
        QCOMPARE(ids(), QList<int>({2, 3}));
        model.setFilter("elt");
        QCOMPARE(ids(), QList<int>({4}));
        model.setFilter("");
        QCOMPARE(model.rowCount(), 4);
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
