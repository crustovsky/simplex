#include "FakeHttp.h"
#include "Headphones.h"
#include "Library.h"
#include "PlexSession.h"
#include "Settings.h"

#include <QSignalSpy>
#include <QUrlQuery>
#include <QTemporaryDir>
#include <QTest>

// The library against a fake server on localhost, answering with recorded replies.
class TestLibrary : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    FakeHttp server;
    bool hold = false; // keep the album list waiting, as a slow server would

    static int rows(QAbstractItemModel *model) { return model->rowCount(); }
    QList<QByteArray> changes() const
    {
        QList<QByteArray> out;
        for (const QByteArray &line : server.seen)
            if (!line.startsWith("GET "))
                out.append(line);
        return out;
    }

    // A signed-in session and its library, loaded.
    struct Signed {
        Settings settings;
        PlexSession session;
        Library library;
        Signed(const QString &dir, const QString &url)
            : settings(dir + "/settings.json"), session(settings, "http://127.0.0.1:9"), library(session, dir + "/cache")
        {
            session.connectManually(url, "server-token");
        }
    };

private slots:
    void init()
    {
        QFile::remove(dir.path() + "/settings.json");
        QFile::remove(dir.path() + "/cache/albums.json");
        server.seen.clear();
        hold = false;
        server.handler = [this](auto, auto path, auto) -> FakeHttp::Reply {
            if (path == "/library/sections")
                return {200, fixture("sections_duplex.json")};
            if (path.contains("/all?type=9"))
                return {hold ? -1 : 200, fixture("albums.json")};
            if (path.contains("/all?type=8"))
                return {200, fixture("artists.json")};
            if (path.startsWith("/playlists?"))
                return {200, fixture("playlists.json")};
            if (path.contains("/items?X-Plex-Container-Start=0&")) // the first part; it is all there is
                return {200, fixture("playlist_items.json")};
            if (path.startsWith("/hubs/search"))
                return {200, fixture("search.json")};
            return {200, "{}"};
        };
    }

    void loadsTheLibraryOnceConnected()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.albums()) > 0, 5000);
        // Covers are told where the server is, and again when that changes.
        QCOMPARE(s.library.artBase(), server.url());
        QSignalSpy moved(&s.library, &Library::artBaseChanged);
        FakeHttp elsewhere;
        elsewhere.handler = server.handler;
        s.session.connectManually(elsewhere.url(), "server-token");
        QTRY_COMPARE_WITH_TIMEOUT(s.library.artBase(), elsewhere.url(), 5000);
        QCOMPARE(moved.size(), 1);
        QVERIFY(s.library.art("/library/metadata/1/thumb/2", 100).toString().startsWith(elsewhere.url()));
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.artists()) > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.playlists()) > 0, 5000);
        QVERIFY(!s.library.empty());
        // The token travels in a header, never in the address.
        for (const QByteArray &line : server.seen)
            QVERIFY2(!line.contains("server-token"), line.constData());
    }

    // A server with two music libraries: the first is used, the other can be picked and is remembered.
    void anotherLibraryCanBePicked()
    {
        const auto loaded = server.handler;
        server.handler = [loaded](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (path == "/library/sections")
                return {200, "{\"MediaContainer\":{\"Directory\":[{\"key\":\"1\",\"type\":\"artist\",\"title\":\"Music\"},"
                             "{\"key\":\"4\",\"type\":\"movie\",\"title\":\"Films\"},{\"key\":\"7\",\"type\":\"artist\",\"title\":\"Live\"}]}}"};
            if (path.startsWith("/library/sections/7/all?type=9"))
                return {200, "{\"MediaContainer\":{\"Metadata\":[]}}"};
            return loaded(method, path, head);
        };
        {
            Signed s(dir.path(), server.url());
            QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.albums()) > 0, 5000);
            QCOMPARE(s.session.libraries().size(), 2);
            QCOMPARE(s.session.libraryTitle(), "Music");
            s.session.pickLibrary("4"); // not a music library
            QCOMPARE(s.session.libraryKey(), "1");
            s.session.pickLibrary("7");
            QCOMPARE(s.session.libraryTitle(), "Live");
            QCOMPARE(rows(s.library.albums()), 0); // the other library's albums are gone at once
            QTRY_VERIFY_WITH_TIMEOUT(server.seen.contains("GET /library/sections/7/all?type=9"), 5000);
            QTRY_VERIFY_WITH_TIMEOUT(s.library.empty(), 5000);
        }
        Settings settings(dir.path() + "/settings.json");
        PlexSession again(settings, "http://127.0.0.1:9");
        again.start();
        QTRY_COMPARE_WITH_TIMEOUT(again.state(), PlexSession::Connected, 5000);
        QCOMPARE(again.libraryTitle(), "Live");
    }

    void aLibraryWithoutAlbumsSaysSo()
    {
        const auto loaded = server.handler;
        server.handler = [loaded](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (path.contains("/all?type=9"))
                return {200, R"({"MediaContainer":{"size":0,"Metadata":[]}})"};
            return loaded(method, path, head);
        };
        Signed s(dir.path(), server.url());
        QVERIFY(!s.library.empty()); // not known yet
        QTRY_VERIFY_WITH_TIMEOUT(s.library.empty(), 5000);
    }

    void clearingTheSearchKeepsThePlaylists()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.playlists()) > 0, 5000);
        s.library.setQuery("live");
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.results()) > 0, 5000);
        s.library.setQuery("");
        QTRY_COMPARE_WITH_TIMEOUT(rows(s.library.results()), 0, 5000);
        QVERIFY(rows(s.library.playlists()) > 0);
    }

    void aLateAnswerAfterSignOutIsDropped()
    {
        hold = true;
        Signed s(dir.path(), server.url());
        QTRY_COMPARE_WITH_TIMEOUT(s.session.state(), PlexSession::Connected, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!server.held.isEmpty(), 5000); // the album request is waiting
        s.session.signOut();
        server.release(); // the answer comes now, for an account that has left
        QTest::qWait(300);
        QCOMPARE(rows(s.library.albums()), 0);
        QVERIFY(!QFile::exists(dir.path() + "/cache/albums.json"));
    }

    void draggingAPlaylistEntryTellsTheServerOnce()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.playlists()) > 0, 5000);
        s.library.openPlaylist(15491);
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.playlistTracks()) >= 3, 5000);
        // The first entry (8630) is dragged down past two rows, one at a time.
        s.library.movePlaylistItem(0, 1);
        s.library.movePlaylistItem(1, 2);
        QTest::qWait(200);
        QVERIFY(changes().isEmpty()); // nothing yet
        s.library.commitPlaylistMove();
        QTRY_COMPARE_WITH_TIMEOUT(changes().size(), 1, 5000);
        QCOMPARE(changes().first(), "PUT /playlists/15491/items/8630/move?after=8632");
        s.library.commitPlaylistMove(); // a release without a drag sends nothing
        QTest::qWait(200);
        QCOMPARE(changes().size(), 1);
    }

    void aDeletedPlaylistLeavesAtOnce()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.playlists()) > 0, 5000);
        const int before = rows(s.library.playlists());
        const int id = s.library.playlists()->index(0, 0).data(Qt::UserRole + 1).toInt();
        s.library.deletePlaylist(id);
        QCOMPARE(rows(s.library.playlists()), before - 1);
        QTRY_VERIFY_WITH_TIMEOUT(changes().contains("DELETE /playlists/" + QByteArray::number(id)), 5000);
    }

    void anAlbumLeadsToItsArtist()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.albums()) > 0 && rows(s.library.artists()) > 0, 5000);
        QSignalSpy requested(&s.library, &Library::artistRequested);
        s.library.showArtistOfAlbum(-1); // unknown: nothing
        QCOMPARE(requested.size(), 0);
        const QModelIndex album = s.library.albums()->index(0, 0);
        s.library.showArtistOfAlbum(album.data(AlbumsModel::IdRole).toInt());
        QCOMPARE(requested.size(), 1);
        QVERIFY(requested[0][0].toInt() > 0);
        QCOMPARE(requested[0][1].toString(), album.data(AlbumsModel::ArtistRole).toString());
    }

    // A long playlist is read in parts of 500, each added to what is there.
    void aLongPlaylistComesInParts()
    {
        QList<QByteArray> asked;
        const auto loaded = server.handler;
        server.handler = [loaded, &asked](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (!path.startsWith("/playlists/9/items?"))
                return loaded(method, path, head);
            asked.append(path);
            const int start = QUrlQuery(QUrl(QString::fromLatin1(path))).queryItemValue("X-Plex-Container-Start").toInt();
            QByteArray items;
            for (int i = start; i < qMin(start + 500, 1200); ++i)
                items += (items.isEmpty() ? "" : ",") + QByteArray("{\"type\":\"track\",\"ratingKey\":") + QByteArray::number(i + 1) + "}";
            return {200, "{\"MediaContainer\":{\"Metadata\":[" + items + "]}}"};
        };
        Signed s(dir.path(), server.url());
        QTRY_COMPARE_WITH_TIMEOUT(s.session.state(), PlexSession::Connected, 5000);
        s.library.openPlaylist(9);
        QTRY_COMPARE_WITH_TIMEOUT(rows(s.library.playlistTracks()), 1200, 5000);
        QCOMPARE(asked.size(), 3); // 500, 500 and the last 200
        QCOMPARE(s.library.playlistTracks()->index(1199, 0).data(TracksModel::IdRole).toInt(), 1200);
    }

    // Tracks asked for by id come back a hundred to a request.
    void tracksAreFetchedInParts()
    {
        QList<QByteArray> asked;
        const auto loaded = server.handler;
        server.handler = [loaded, &asked](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (path.startsWith("/library/metadata/") && path.contains(',')) {
                asked.append(path);
                return {200, R"({"MediaContainer":{"Metadata":[{"ratingKey":"5","type":"track","userRating":10}]}})"};
            }
            return loaded(method, path, head);
        };
        Signed s(dir.path(), server.url());
        QTRY_COMPARE_WITH_TIMEOUT(s.session.state(), PlexSession::Connected, 5000);
        QSignalSpy fetched(&s.library, &Library::tracksFetched);
        QList<int> ids;
        for (int i = 1; i <= 150; ++i)
            ids.append(i);
        s.library.fetchTracks(ids);
        QTRY_COMPARE_WITH_TIMEOUT(fetched.size(), 2, 5000);
        QCOMPARE(asked.size(), 2);
        QVERIFY(fetched[0][0].value<QList<Track>>()[0].loved);
    }

    // The server works the levels out when first asked: nothing at first, then the values.
    void levelsAreAskedAgainUntilTheyAreThere()
    {
        int asked = 0;
        const auto loaded = server.handler;
        server.handler = [loaded, &asked](auto method, auto path, auto head) -> FakeHttp::Reply {
            if (path.startsWith("/library/streams/77/levels"))
                return {200, ++asked < 2 ? QByteArray(R"({"MediaContainer":{"size":0,"totalSamples":"0"}})")
                                         : QByteArray(R"({"MediaContainer":{"size":3,"Level":[{"v":-42},{"v":-6},{"v":-18}]}})")};
            return loaded(method, path, head);
        };
        Signed s(dir.path(), server.url());
        QTRY_COMPARE_WITH_TIMEOUT(s.session.state(), PlexSession::Connected, 5000);
        QSignalSpy changed(&s.library, &Library::levelsChanged);
        s.library.showLevels(77);
        QVERIFY(s.library.levels().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(s.library.levels().size(), 3, 8000);
        QCOMPARE(asked, 2);
        // Amplitude relative to the loudest: 12 dB less is a quarter of the height.
        QCOMPARE(s.library.levels()[1], 1.0);
        QVERIFY(qAbs(s.library.levels()[2] - 0.251) < 0.001);
        QVERIFY(s.library.levels()[0] < 0.02);
        s.library.showLevels(0); // another track, without any
        QVERIFY(s.library.levels().isEmpty());
        QCOMPARE(changed.size(), 2);
    }

    // Headphone corrections from AutoEq's results, served here by the fake server.
    void headphonesAreFoundAndFetched()
    {
        server.handler = [](auto, auto path, auto) -> FakeHttp::Reply {
            if (path == "/results/INDEX.md")
                return {200, "# Index\nSome words.\n\n"
                             "- [Sennheiser HD 600](./Rtings/over-ear/Sennheiser%20HD%20600) by Rtings\n"
                             "- [Sennheiser HD 600](./crinacle/GRAS%2043AG-7%20over-ear/Sennheiser%20HD%20600) by crinacle on GRAS 43AG-7\n"
                             "- [Sennheiser HD 600](./oratory1990/over-ear/Sennheiser%20HD%20600) by oratory1990\n"
                             "- [Evil](../../../etc/passwd) by nobody\n"
                             "- [Sly](./a/%2e%2e/%2e%2e/secret) by nobody\n"
                             "- [Empty](./nothing/Empty) by somebody\n"
                             "- not an entry at all\n"
                             "- [1MORE Aero (ANC Off)](./HypetheSonics/GRAS%20RA0045%20in-ear/1MORE%20Aero%20(ANC%20Off)) by HypetheSonics on GRAS RA0045\n"};
            if (path == "/results/crinacle/GRAS%2043AG-7%20over-ear/Sennheiser%20HD%20600/Sennheiser%20HD%20600%20ParametricEQ.txt")
                return {200, "Preamp: -6.3 dB\nFilter 1: ON LSC Fc 105 Hz Gain 6.5 dB Q 0.70\n"};
            if (path == "/results/nothing/Empty/Empty%20ParametricEQ.txt")
                return {200, "nothing of use in here\n"};
            return {404, {}};
        };
        Headphones headphones(QUrl(server.url() + "/results/"), dir.path() + "/autoeq");
        QSignalSpy picked(&headphones, &Headphones::picked);
        headphones.load();
        QVERIFY(headphones.loading());
        QTRY_COMPARE_WITH_TIMEOUT(headphones.total(), 5, 5000); // not the ones pointing outside
        // The recommended sources of a model come first.
        headphones.setQuery("hd 600");
        QCOMPARE(headphones.rowCount(), 3);
        QCOMPARE(headphones.index(0).data(Headphones::SourceRole).toString(), "oratory1990");
        QCOMPARE(headphones.index(2).data(Headphones::SourceRole).toString(), "Rtings");
        headphones.setQuery("");
        QCOMPARE(headphones.rowCount(), 0); // nothing typed, nothing listed
        headphones.setQuery("hd 600 crin");
        QCOMPARE(headphones.rowCount(), 1);
        QCOMPARE(headphones.index(0).data(Headphones::SourceRole).toString(), "crinacle on GRAS 43AG-7");
        headphones.pick(0);
        QTRY_COMPARE_WITH_TIMEOUT(picked.size(), 1, 5000);
        QVERIFY(picked[0][0].toString().startsWith("Preamp: -6.3 dB"));
        QCOMPARE(picked[0][1].toString(), "Sennheiser HD 600 (crinacle on GRAS 43AG-7)");
        // A model whose file is missing says so and picks nothing.
        headphones.setQuery("aero");
        QCOMPARE(headphones.rowCount(), 1);
        headphones.pick(0);
        QTRY_VERIFY_WITH_TIMEOUT(!headphones.error().isEmpty(), 5000);
        QCOMPARE(picked.size(), 1);
        QVERIFY(!headphones.loading());
        // A new search forgets the failure.
        headphones.setQuery("empty");
        QVERIFY(headphones.error().isEmpty());
        // A file without filters is not a correction.
        headphones.pick(0);
        QTRY_VERIFY_WITH_TIMEOUT(!headphones.error().isEmpty(), 5000);
        QCOMPARE(picked.size(), 1);
        headphones.cancel();
        QVERIFY(headphones.error().isEmpty() && !headphones.loading());
    }

    void theFilterNarrowsAlbumsAndArtists()
    {
        Signed s(dir.path(), server.url());
        QTRY_VERIFY_WITH_TIMEOUT(rows(s.library.albums()) > 0 && rows(s.library.artists()) > 0, 5000);
        const int all = rows(s.library.albums());
        s.library.setFilter("zzzz no such thing");
        QCOMPARE(rows(s.library.albums()), 0);
        QCOMPARE(rows(s.library.artists()), 0);
        s.library.setFilter("");
        QCOMPARE(rows(s.library.albums()), all);
        // Artists Z to A: the same list, turned round.
        const QVariant first = s.library.artists()->index(0, 0).data(ArtistsModel::TitleRole);
        s.library.setArtistsDescending(true);
        QCOMPARE(s.library.artists()->index(rows(s.library.artists()) - 1, 0).data(ArtistsModel::TitleRole), first);
    }
};

QTEST_GUILESS_MAIN(TestLibrary)
#include "tst_library.moc"
