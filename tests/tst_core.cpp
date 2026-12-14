#include "AlbumsModel.h"
#include "ArtColors.h"
#include "DuplexParse.h"
#include "PlexParse.h"
#include "QueueModel.h"
#include "TracksModel.h"
#include "Eq.h"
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
        QCOMPARE(musicLibraries(fixture("sections_duplex.json")).value(0).title, "Music");
        QCOMPARE(musicLibraries(fixture("sections_duplex.json")).value(0).key, "1");
        QVERIFY(musicLibraries(fixture("sections_ghost.json")).isEmpty()); // the ghost PMS
        QVERIFY(musicLibraries("not json").isEmpty());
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
        QCOMPARE(tracks[0].format, "FLAC 44.1/16");
        QCOMPARE(tracks[0].streamId, 4738);
        QCOMPARE(tracks[0].artist, "1349");
        QCOMPARE(tracks[0].albumId, 4728);
        QCOMPARE(tracks[0].disc, 1);
        QCOMPARE(tracks[0].index, 1);
        QCOMPARE(tracks[0].durationMs, 261986);
        QCOMPARE(tracks[0].partKey, "/library/parts/4738/1643622417/file.flac");
    }

    void artists()
    {
        const auto artists = parseArtists(fixture("artists.json"));
        QCOMPARE(artists.size(), 3);
        QCOMPARE(artists[0].id, 4727);
        QCOMPARE(artists[0].title, "1349");
        QCOMPARE(artists[0].albums, 1);
        QVERIFY(!artists[0].thumb.isEmpty());
    }

    void search()
    {
        const auto hits = parseSearch(fixture("search.json"));
        QCOMPARE(hits.size(), 4); // one artist, one album, two tracks
        QCOMPARE(hits[0].kind, SearchHit::ArtistHit);
        QCOMPARE(hits[0].artist.title, "Alcest");
        QCOMPARE(hits[1].kind, SearchHit::AlbumHit);
        QCOMPARE(hits[1].album.title, "Black Arts & Alchemy");
        QVERIFY(hits[1].album.id > 0);
        QCOMPARE(hits[2].kind, SearchHit::TrackHit);
        QCOMPARE(hits[2].track.title, "Alchemist");
        QVERIFY(hits[2].track.partKey.startsWith("/library/parts/"));
        QVERIFY(parseSearch("{}").isEmpty());
    }

    void albumLimitAndServerOrder()
    {
        AlbumsModel model;
        model.setSort(AlbumsModel::AsGiven);
        model.setAlbums({{3, "C", "x", 1, 0, 1, {}}, {1, "A", "x", 1, 0, 3, {}}, {2, "B", "x", 1, 0, 2, {}}});
        QCOMPARE(model.at(0).id, 3); // as the server sent them
        model.setSort(AlbumsModel::Added);
        model.setLimit(2);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.at(0).id, 1);
    }

    void playlists()
    {
        const auto lists = parsePlaylists(fixture("playlists.json"));
        QCOMPARE(lists.size(), 2);
        QCOMPARE(lists[0].id, 15491);
        QCOMPARE(lists[0].title, "Simplex API check 2");
        QCOMPARE(lists[0].count, 11);
        QVERIFY(lists[0].thumb.startsWith("/playlists/15491/composite/"));
        QVERIFY(lists[1].thumb.isEmpty()); // an empty playlist has no cover

        const auto items = parseTracks(fixture("playlist_items.json"));
        QCOMPARE(items.size(), 3);
        QCOMPARE(items[0].itemId, 8630);
        QCOMPARE(items[0].title, "Cauldron");
    }

    void tracksModelEdits()
    {
        const auto t = [](int id) { return Track{id, "T", "A", "B", 1, 1, 1, 1000, "/p", {}, id * 10}; };
        TracksModel model;
        model.setTracks({t(1), t(2), t(3), t(4)});
        model.move(0, 2); // 2 3 1 4
        model.move(3, 0); // 4 2 3 1
        model.remove(1);  // 4 3 1
        QList<int> ids;
        for (const Track &track : model.tracks())
            ids.append(track.id);
        QCOMPARE(ids, QList<int>({4, 3, 1}));
        QCOMPARE(model.tracks()[0].itemId, 40);
    }

    void coverColors()
    {
        // Mostly dark blue with a patch of orange.
        QImage cover(16, 16, QImage::Format_RGB32);
        cover.fill(QColor(20, 30, 90));
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 5; ++x)
                cover.setPixelColor(x, y, QColor(240, 130, 20));
        const ArtPalette p = pickColors(cover);
        QVERIFY(p.dominant.blue() > p.dominant.red());
        QVERIFY(p.accent.isValid());
        const int hue = p.accent.hslHue();
        QVERIFY2((hue > 200 && hue < 260) || (hue > 15 && hue < 45), qPrintable(QString::number(hue)));

        QImage grey(16, 16, QImage::Format_RGB32);
        grey.fill(QColor(90, 90, 90));
        QVERIFY(!pickColors(grey).accent.isValid()); // nothing vivid to take
        QVERIFY(!pickColors(QImage()).dominant.isValid());
    }

    void backdropIsSmooth()
    {
        // A hard edge: left half black, right half white.
        QImage cover(64, 64, QImage::Format_RGB32);
        cover.fill(Qt::black);
        for (int y = 0; y < 64; ++y)
            for (int x = 32; x < 64; ++x)
                cover.setPixelColor(x, y, Qt::white);
        const QImage blurred = blurredBackdrop(cover, Qt::black, 0);
        QCOMPARE(blurred.size(), QSize(512, 512));
        int steepest = 0;
        for (int x = 1; x < 512; ++x)
            steepest = qMax(steepest, qAbs(qRed(blurred.pixel(x, 256)) - qRed(blurred.pixel(x - 1, 256))));
        QVERIFY2(steepest <= 6, qPrintable(QString::number(steepest))); // the edge became a slope
        QVERIFY(qRed(blurred.pixel(8, 256)) < 60 && qRed(blurred.pixel(503, 256)) > 195);
        QVERIFY(blurredBackdrop(QImage(), Qt::black, 0).isNull());
    }

    void backdropIsDithered()
    {
        // Grey 100 under a black scrim of 0.725 is 27.5: between two 8-bit levels. Plain
        // rounding would give one flat level (and, over a gradient, a band); dithering
        // mixes the two so that the average is right.
        QImage cover(64, 64, QImage::Format_RGB32);
        cover.fill(QColor(100, 100, 100));
        const QImage backdrop = blurredBackdrop(cover, Qt::black, 0.725);
        double sum = 0;
        QSet<int> levels;
        for (int y = 0; y < 512; ++y) {
            for (int x = 0; x < 512; ++x) {
                sum += qRed(backdrop.pixel(x, y));
                levels.insert(qRed(backdrop.pixel(x, y)));
            }
        }
        QVERIFY(levels.contains(27) && levels.contains(28));
        QVERIFY(levels.size() <= 4);
        QVERIFY2(qAbs(sum / (512 * 512) - 27.5) < 0.05, qPrintable(QString::number(sum / (512 * 512))));
    }

    void themeColorsStayReadable()
    {
        const QColor neon(255, 255, 0), nearBlack(5, 0, 10);
        for (const QColor &c : {neon, nearBlack, QColor(200, 30, 30)}) {
            QVERIFY(themeBackground(c, true).lightnessF() < 0.15);
            QVERIFY(themeBackground(c, false).lightnessF() > 0.88);
            QVERIFY(themeAccent(c, true).lightnessF() >= 0.6);  // bright on dark
            QVERIFY(themeAccent(c, false).lightnessF() <= 0.45); // dark on light
        }
        QVERIFY(themeAccent({}, true).isValid()); // a neutral accent without a cover
    }

    void durations()
    {
        QCOMPARE(formatDuration(261986), "4:22");
        QCOMPARE(formatDuration(59499), "0:59");
        QCOMPARE(formatDuration(3723000), "1:02:03");
    }

    void releaseKindsAndSource()
    {
        const QList<Album> albums = parseAlbums(R"({"MediaContainer":{"Metadata":[
            {"ratingKey":"1","title":"Plain"},
            {"ratingKey":"2","title":"Short","year":2001,"Format":[{"tag":"EP"}],"duplexSource":"tidal"},
            {"ratingKey":"3","title":"One","year":2003,"Format":[{"tag":"Single"}],"duplexSource":"local"},
            {"ratingKey":"4","title":"On stage","year":1999,"Format":[{"tag":"Album"}],"Subformat":[{"tag":"Live"}]},
            {"ratingKey":"5","title":"Best of","Format":[{"tag":"Album"}],"Subformat":[{"tag":"Compilation"},{"tag":"Remix"}]},
            {"ratingKey":"6","title":"Long","year":2010,"Format":[{"tag":"Album"}]},
            {"ratingKey":"7","title":"Older","year":1990,"Format":[{"tag":"Album"}]}]}})");
        QCOMPARE(albums[0].kind, Album::Albums);
        QCOMPARE(albums[1].kind, Album::Eps);
        QVERIFY(albums[1].tidal && !albums[2].tidal && !albums[0].tidal);
        QCOMPARE(albums[2].kind, Album::Singles);
        QCOMPARE(albums[3].kind, Album::Live);
        QCOMPARE(albums[4].kind, Album::Compilations);
        // The artist page: by kind, each newest first, the undated last.
        AlbumsModel model;
        model.setSort(AlbumsModel::ByKind);
        model.setAlbums(albums);
        QList<int> ids;
        for (int i = 0; i < model.rowCount(); ++i)
            ids.append(model.at(i).id);
        QCOMPARE(ids, QList<int>({6, 7, 1, 2, 3, 4, 5}));
        QCOMPARE(model.index(3, 0).data(AlbumsModel::KindRole).toInt(), int(Album::Eps));
        QVERIFY(model.index(3, 0).data(AlbumsModel::TidalRole).toBool());
        QVERIFY(parseTracks(R"({"MediaContainer":{"Metadata":[{"ratingKey":"1","duplexSource":"tidal"}]}})")[0].tidal);
        // Only what comes from one source.
        model.setSource(AlbumsModel::TidalOnly);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.at(0).id, 2);
        model.setSource(AlbumsModel::LocalOnly);
        QCOMPARE(model.rowCount(), 6);
        model.setFilter("one"); // together with the text filter
        QCOMPARE(model.rowCount(), 1);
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
        QVERIFY(model.descending());
        model.setDescending(false);
        QCOMPARE(ids(), QList<int>({3, 2, 1, 4})); // oldest first, undated still last
        model.setSort(AlbumsModel::Artist);
        QVERIFY(!model.descending()); // each key starts in the order that suits it
        QCOMPARE(ids(), QList<int>({3, 2, 4, 1})); // artist, then year
        model.setDescending(true);
        QCOMPARE(ids(), QList<int>({1, 4, 3, 2})); // Z to A, an artist's albums still by year
        model.setSort(AlbumsModel::Added);
        model.setDescending(false);
        QCOMPARE(ids(), QList<int>({2, 3, 1, 4})); // oldest additions first
        model.setSort(AlbumsModel::Title);
        QCOMPARE(ids(), QList<int>({2, 1, 4, 3})); // case does not matter
        model.setFilter(" ABE ");
        QCOMPARE(ids(), QList<int>({2, 3}));
        model.setFilter("elt");
        QCOMPARE(ids(), QList<int>({4}));
        model.setFilter("");
        QCOMPARE(model.rowCount(), 4);
    }

    void queueModelKeepsTrackOfTheCurrentRow()
    {
        const auto t = [](int id) { return Track{id, "T", "A", "B", 1, 1, 1, 1000, "/p", {}}; };
        QueueModel q;
        q.reset({t(1), t(2), t(3), t(4)}, 2); // 1 2 [3] 4
        q.insert(1, {t(8), t(9)});            // 1 8 9 2 [3] 4
        QCOMPARE(q.current(), 4);
        q.insert(6, {t(7)});
        QCOMPARE(q.current(), 4);
        q.remove(4); // the current row cannot go
        QCOMPARE(q.rowCount(), 7);
        q.remove(0); // 8 9 2 [3] 4 7
        QCOMPARE(q.current(), 3);
        q.move(5, 0); // 7 8 9 2 [3] 4
        QCOMPARE(q.current(), 4);
        q.move(0, 5); // 8 9 2 [3] 4 7
        QCOMPARE(q.current(), 3);
        q.move(3, 0); // [3] 8 9 2 4 7
        QCOMPARE(q.current(), 0);
        QCOMPARE(q.currentTrack().id, 3);
        QCOMPARE(q.tracks().last().id, 7);
        QCOMPARE(q.data(q.index(0), QueueModel::CurrentRole).toBool(), true);
    }

    void replayGain()
    {
        const auto one = [](const char *stream) {
            return parseTracks(QByteArray(R"({"MediaContainer":{"Metadata":[{"ratingKey":"1","Media":[{"Part":[{"key":"/a","Stream":[{"id":1,)")
                               + stream + "}]}]}]}]}}").value(0);
        };
        // The album's values win over the track's; text and numbers both count.
        const Track both = one(R"("gain":"-7.26","peak":"0.891521","albumGain":"-8.10","albumPeak":"0.99")");
        QVERIFY(both.hasGain);
        QCOMPARE(both.gain, -8.1);
        QCOMPARE(both.peak, 0.99);
        const Track own = one(R"("gain":-3.5,"peak":0.5)");
        QCOMPARE(own.gain, -3.5);
        QCOMPARE(levelingGain(own), -3.5);
        QVERIFY(!one(R"("codec":"flac")").hasGain);
        // The heart is the top rating on the track.
        QVERIFY(parseTracks(R"({"MediaContainer":{"Metadata":[{"ratingKey":"1","userRating":10.0}]}})")[0].loved);
        QVERIFY(!parseTracks(R"({"MediaContainer":{"Metadata":[{"ratingKey":"1","userRating":6.0}]}})")[0].loved);
        QCOMPARE(levelingGain(one(R"("codec":"flac")")), 0.0);
        // Kept with the queue.
        int index = 0;
        double position = 0;
        const QList<Track> back = tracksFromJson(tracksToJson({both}, 0, 0), &index, &position);
        QVERIFY(back[0].hasGain);
        QCOMPARE(back[0].gain, -8.1);
        QCOMPARE(back[0].peak, 0.99);
    }

    void levels()
    {
        QCOMPARE(parseLevels(R"({"MediaContainer":{"size":2,"totalSamples":"9","Level":[{"v":-58.7},{"v":-6.9}]}})"),
                 QList<double>({-58.7, -6.9}));
        QVERIFY(parseLevels(R"({"MediaContainer":{"size":0,"totalSamples":"0"}})").isEmpty());
    }

    void autoEqFile()
    {
        const Eq eq = parseParametricEq("Preamp: -6.2 dB\n"
                                        "Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\r\n"
                                        "Filter 2: ON PK Fc 2000 Hz Gain -3.0 dB Q 1.41\n"
                                        "Filter 3: OFF PK Fc 3000 Hz Gain 2.0 dB Q 1.00\n"
                                        "Filter 4: ON HSC Fc 10000 Hz Gain -2 dB Q 0.70\n"
                                        "Filter 5: ON NO Fc 50 Hz Gain 0 dB Q 30\n");
        QCOMPARE(eq.preamp, -6.2);
        QCOMPARE(eq.filters.size(), 3); // not the one switched off, nor the notch
        QCOMPARE(eq.filters[0], (EqFilter{EqFilter::LowShelf, 105, 5.5, 0.7}));
        QCOMPARE(eq.filters[1], (EqFilter{EqFilter::Peak, 2000, -3, 1.41}));
        QCOMPARE(eq.filters[2], (EqFilter{EqFilter::HighShelf, 10000, -2, 0.7}));
        QVERIFY(parseParametricEq("some other text file\nPreamp: -3 dB\n").isEmpty());
        QVERIFY(parseParametricEq({}).isEmpty());
    }

    void settingsRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.path() + "/sub/settings.json";
        {
            // Numbers typed by hand are read, not reset.
            const QString typed = dir.path() + "/typed.json";
            QFile f(typed);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(R"({"windowWidth": 400})");
            f.close();
            QCOMPARE(Settings(typed).get("windowWidth"), "400");
        }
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
