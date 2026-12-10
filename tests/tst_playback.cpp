#include "MpvPlayer.h"
#include "Playback.h"
#include "Player.h"

#include <QFile>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QtEndian>
#include <clocale>

class FakePlayer : public Player
{
public:
    QList<QUrl> urls;
    QList<QByteArray> calls;
    QByteArray header;

    void setAuthHeader(const QByteArray &name, const QByteArray &value) override { header = name + ": " + value; }
    void load(const QList<QUrl> &u, int index, double, bool) override
    {
        urls = u;
        calls.append("load " + QByteArray::number(index));
    }
    void update(const QList<QUrl> &u, int index) override
    {
        urls = u;
        calls.append("update " + QByteArray::number(index));
    }
    void setRepeat(Repeat repeat) override { calls.append("repeat " + QByteArray::number(repeat)); }
    void setPaused(bool paused) override { calls.append(paused ? "pause" : "resume"); emit pausedChanged(paused); }
    void seek(double s) override { calls.append("seek " + QByteArray::number(s)); emit positionChanged(s); }
    bool late = false; // like a real player: a jump is confirmed later, not within the call
    void jump(int index) override
    {
        calls.append("jump " + QByteArray::number(index));
        if (!late)
            emit indexChanged(index);
    }
    void stop() override { calls.append("stop"); }
    QList<AudioDevice> devices() const override { return {{"auto", "Autoselect device"}, {"pipewire/dac", "USB DAC"}}; }
    void setDevice(const QString &name) override { calls.append("device " + name.toUtf8()); }
    Eq eq;
    void setEq(const Eq &e) override { eq = e; calls.append("eq " + QByteArray::number(e.filters.size())); }
    double gain = 0;
    void setGain(double decibels) override { gain = decibels; }
};

static QList<Track> album()
{
    QList<Track> tracks;
    for (int i = 1; i <= 3; ++i)
        tracks.append({100 + i, QString("Track %1").arg(i), "Artist", "Album", 100, 1, i, 200000,
                       QString("/library/parts/%1/1/file.flac").arg(100 + i), "/thumb"});
    return tracks;
}

// A short silent WAV file.
static QString wav(const QString &path, int ms)
{
    const quint32 rate = 8000, bytes = rate * 2 * ms / 1000;
    QByteArray h(44, 0);
    memcpy(h.data(), "RIFF", 4); qToLittleEndian<quint32>(36 + bytes, h.data() + 4);
    memcpy(h.data() + 8, "WAVEfmt ", 8); qToLittleEndian<quint32>(16, h.data() + 16);
    qToLittleEndian<quint16>(1, h.data() + 20); qToLittleEndian<quint16>(1, h.data() + 22);
    qToLittleEndian<quint32>(rate, h.data() + 24); qToLittleEndian<quint32>(rate * 2, h.data() + 28);
    qToLittleEndian<quint16>(2, h.data() + 32); qToLittleEndian<quint16>(16, h.data() + 34);
    memcpy(h.data() + 36, "data", 4); qToLittleEndian<quint32>(bytes, h.data() + 40);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(h + QByteArray(bytes, 0));
    return path;
}

class TestPlayback : public QObject
{
    Q_OBJECT
    FakePlayer player;
    QStringList reports;
    Playback *playback = nullptr;

private slots:
    void init()
    {
        delete playback;
        player.calls.clear();
        reports.clear();
        playback = new Playback(player, [this](const QString &path) { reports.append(path); });
        playback->setServer(QUrl("https://server.example:32500"), "token");
    }

    void playStartsAtThePickedTrack()
    {
        playback->play(album(), 1);
        QCOMPARE(player.header, "X-Plex-Token: token");
        QCOMPARE(player.calls, QList<QByteArray>({"load 1"}));
        QCOMPARE(player.urls.size(), 3);
        QCOMPARE(player.urls[1], QUrl("https://server.example:32500/library/parts/102/1/file.flac"));
        QVERIFY(playback->active());
        QCOMPARE(playback->title(), "Track 2");
        QCOMPARE(playback->duration(), 200.0); // from the library until the player knows better
        QCOMPARE(reports, QStringList({"/:/timeline?ratingKey=102&key=%2Flibrary%2Fmetadata%2F102&state=playing&time=0&duration=200000"}));
    }

    void nextAndPreviousStayInsideTheQueue()
    {
        playback->play(album(), 2);
        playback->next(); // already the last track
        QCOMPARE(player.calls.last(), "load 2");
        playback->previous();
        QCOMPARE(player.calls.last(), "jump 1");
        QCOMPARE(playback->title(), "Track 2");
        emit player.positionChanged(42);
        playback->previous(); // well into the track: start it again
        QCOMPARE(player.calls.last(), "seek 0");
        playback->previous();
        QCOMPARE(player.calls.last(), "jump 0");
        playback->previous(); // first track: nothing before it
        QCOMPARE(player.calls.last(), "seek 0");
    }

    void pauseIsReported()
    {
        playback->play(album(), 0);
        emit player.positionChanged(12.5);
        playback->toggle();
        QVERIFY(playback->paused());
        QVERIFY(reports.last().contains("state=paused&time=12500"));
        playback->toggle();
        QVERIFY(reports.last().contains("state=playing"));
    }

    void aTrackThatRanToItsEndCounts()
    {
        playback->play(album(), 0);
        emit player.positionChanged(199.7);
        emit player.indexChanged(1); // gapless advance
        QVERIFY(reports.contains("/:/timeline?ratingKey=101&key=%2Flibrary%2Fmetadata%2F101&state=stopped&time=200000&duration=200000"));
        QVERIFY(reports.last().contains("ratingKey=102") && reports.last().contains("state=playing&time=0"));
        QCOMPARE(playback->position(), 0.0);
    }

    void skippingDoesNotCount()
    {
        playback->play(album(), 0);
        emit player.positionChanged(20);
        playback->next();
        for (const QString &r : reports)
            QVERIFY2(!(r.contains("ratingKey=101") && r.contains("state=stopped")), qPrintable(r));
    }

    void endOfQueueClears()
    {
        playback->play(album(), 2);
        emit player.finished();
        QVERIFY(!playback->active());
        QVERIFY(reports.last().contains("ratingKey=103") && reports.last().contains("state=stopped&time=200000"));
        playback->toggle(); // nothing to control now
        QCOMPARE(player.calls.size(), 1);
    }

    QList<int> ids() const
    {
        QList<int> out;
        for (const Track &t : playback->tracks())
            out.append(t.id);
        return out;
    }

    void playNextAndAddToQueue()
    {
        playback->play(album(), 1); // 101 [102] 103
        const Track extra{201, "Extra", "Other", "Else", 200, 1, 1, 1000, "/library/parts/201/1/file.flac", {}};
        const Track last{202, "Last", "Other", "Else", 200, 1, 2, 1000, "/library/parts/202/1/file.flac", {}};
        playback->add({extra}, true);
        playback->add({last}, false);
        QCOMPARE(ids(), QList<int>({101, 102, 201, 103, 202}));
        QCOMPARE(playback->index(), 1);
        QCOMPARE(player.calls.last(), "update 1"); // the player hears about it, playback goes on
        QCOMPARE(player.urls.size(), 5);
        QCOMPARE(player.urls[2].path(), "/library/parts/201/1/file.flac");
    }

    void addingToAnEmptyQueueStartsIt()
    {
        playback->add(album(), false);
        QCOMPARE(player.calls, QList<QByteArray>({"load 0"}));
        QCOMPARE(playback->title(), "Track 1");
    }

    void removeAndMoveKeepTheCurrentTrack()
    {
        playback->play(album(), 1); // 101 [102] 103
        playback->remove(1);        // the playing track stays
        QCOMPARE(ids(), QList<int>({101, 102, 103}));
        playback->remove(0);
        QCOMPARE(ids(), QList<int>({102, 103}));
        QCOMPARE(playback->index(), 0);
        QCOMPARE(player.calls.last(), "update 0");
        playback->move(0, 1); // drag the playing track down
        QCOMPARE(ids(), QList<int>({103, 102}));
        QCOMPARE(playback->index(), 1);
        QCOMPARE(playback->title(), "Track 2");
        QCOMPARE(player.calls.last(), "update 1");
    }

    void playAtJumps()
    {
        playback->play(album(), 0);
        playback->playAt(2);
        QCOMPARE(player.calls.last(), "jump 2");
        QCOMPARE(playback->title(), "Track 3");
    }

    void shuffleTouchesOnlyWhatIsToCome()
    {
        QList<Track> many;
        for (int i = 0; i < 40; ++i)
            many.append({300 + i, "T", "A", "B", 1, 1, i, 1000, "/p", {}});
        playback->play(many, 5);
        const QList<int> before = ids();
        playback->setShuffled(true);
        QCOMPARE(ids().mid(0, 6), before.mid(0, 6)); // played and playing: untouched
        QVERIFY(ids() != before);
        QCOMPARE(playback->index(), 5);
        QCOMPARE(player.calls.last(), "update 5");
        playback->setShuffled(false);
        QCOMPARE(ids(), before); // back in album order
    }

    void shufflePlayStartsWithThePickedTrack()
    {
        playback->play(album(), 2, true);
        QCOMPARE(playback->title(), "Track 3");
        QCOMPARE(playback->index(), 0);
        QVERIFY(playback->shuffled());
        QCOMPARE(ids().size(), 3);
    }

    void repeatAllWrapsAround()
    {
        playback->play(album(), 2);
        playback->setRepeat(1);
        QCOMPARE(player.calls.last(), "repeat 1");
        QVERIFY(playback->hasNext());
        playback->next();
        QCOMPARE(player.calls.last(), "jump 0");
    }

    // The real engine: the queue changes around the playing file without disturbing it.
    // The player confirms a jump a moment later. An edit made in between must be worked
    // out around the track jumped to, not the one that was playing.
    void anEditRightAfterAJump()
    {
        playback->play(album(), 0);
        player.late = true;
        playback->next();
        QCOMPARE(playback->trackId(), 102); // at once
        playback->remove(0);                // the track just left, which is no longer the playing one
        player.late = false;
        QCOMPARE(playback->tracks().size(), 2);
        QCOMPARE(playback->trackId(), 102);
        QCOMPARE(playback->index(), 0);
        QCOMPARE(player.calls.last(), "update 0");
        QCOMPARE(player.urls.size(), 2);
        emit player.indexChanged(0); // the late confirmation changes nothing
        QCOMPARE(playback->trackId(), 102);
    }

    // mpv went on to the next track and we have not heard yet (nothing was read from it):
    // an update built around the old track must leave the new one playing, undisturbed.
    void mpvMovedOnBeforeAnUpdate()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        const QUrl a = QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 400));
        const QUrl b = QUrl::fromLocalFile(wav(dir.path() + "/b.wav", 2000));
        const QUrl c = QUrl::fromLocalFile(wav(dir.path() + "/c.wav", 700));
        QSignalSpy index(&mpv, &Player::indexChanged), finished(&mpv, &Player::finished);
        QSignalSpy duration(&mpv, &Player::durationChanged), position(&mpv, &Player::positionChanged);
        mpv.load({a, b}, 0, 0, false);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000); // a plays
        QThread::msleep(1000); // a ends and b starts; none of it reaches us meanwhile
        index.clear();
        duration.clear();
        mpv.update({c, a, b}, 1); // as the caller sees it: c put in front of a, which plays
        QTRY_VERIFY_WITH_TIMEOUT(finished.size() == 1, 8000);
        QString said;
        for (const auto &args : index)
            said += QString::number(args[0].toInt()) + ' ';
        QVERIFY2(!index.isEmpty() && index.last()[0].toInt() == 2, qPrintable("positions reported: " + said));
        for (const auto &args : index)
            QVERIFY2(args[0].toInt() == 2, qPrintable("positions reported: " + said)); // b, where it now is
        for (const auto &args : duration) // neither a again nor c
            QVERIFY(args[0].toDouble() == 0 || qAbs(args[0].toDouble() - 2.0) < 0.05);
    }

    void mpvQueueUpdate()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        const QUrl a = QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 500));
        const QUrl b = QUrl::fromLocalFile(wav(dir.path() + "/b.wav", 1500));
        const QUrl c = QUrl::fromLocalFile(wav(dir.path() + "/c.wav", 700));
        QSignalSpy index(&mpv, &Player::indexChanged), finished(&mpv, &Player::finished);
        QSignalSpy duration(&mpv, &Player::durationChanged);
        QSignalSpy position(&mpv, &Player::positionChanged);
        mpv.load({a, b}, 1, 0, false); // playing b, the last one
        QTRY_VERIFY_WITH_TIMEOUT(!index.isEmpty(), 5000);
        // Wait until b really plays. Right after its first event mpv applies the start
        // index once more, and an update sent before that made it play another file.
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        index.clear();
        duration.clear();
        mpv.update({c, a, b, c}, 2); // b is now third, c follows it
        QTRY_VERIFY_WITH_TIMEOUT(finished.size() == 1, 8000);
        QList<int> played;
        // mpv may report a position more than once (seen on a busy machine); saying the
        // same again is harmless, so only the changes count.
        for (const auto &args : index)
            if (played.isEmpty() || played.last() != args[0].toInt())
                played.append(args[0].toInt());
        played.removeAll(2); // where b now is; reporting it again is harmless
        QString said; // shown when it fails: this has failed on CI runners only
        for (const auto &args : index)
            said += QString::number(args[0].toInt()) + ' ';
        QVERIFY2(played == QList<int>({3}), qPrintable("positions reported: " + said));
        bool sawC = false;
        for (const auto &args : duration)
            sawC |= qAbs(args[0].toDouble() - 0.7) < 0.05;
        QVERIFY(sawC);
    }

    void outputDevice()
    {
        QCOMPARE(playback->device(), "auto");
        const QVariantList devices = playback->devices();
        QCOMPARE(devices.size(), 2);
        QCOMPARE(devices[1].toMap()["description"].toString(), "USB DAC");
        QSignalSpy changed(playback, &Playback::deviceChanged);
        playback->setDevice("pipewire/dac");
        QCOMPARE(player.calls.last(), "device pipewire/dac");
        playback->setDevice("pipewire/dac"); // no change, no call
        QCOMPARE(changed.size(), 1);
        playback->setDevice("");
        QCOMPARE(playback->device(), "auto");
    }

    void mpvListsDevices()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        const auto devices = mpv.devices();
        QVERIFY(!devices.isEmpty());
        QCOMPARE(devices.first().name, "auto");
        QVERIFY(!devices.first().description.isEmpty());
        // One audio system only, not every device once per system.
        QSet<QString> drivers;
        for (const AudioDevice &d : devices.mid(1))
            drivers.insert(d.name.section('/', 0, 0));
        QVERIFY2(drivers.size() <= 1, qPrintable(QStringList(drivers.values()).join(' ')));
        QVERIFY(devices.size() < 20);
        mpv.setDevice("auto");
    }

    void queueSurvivesARestart()
    {
        playback->play(album(), 1);
        emit player.positionChanged(77.5);
        const QByteArray saved = playback->saved();

        init(); // a new run
        playback->restore(saved);
        QCOMPARE(player.calls, QList<QByteArray>({"load 1"}));
        QCOMPARE(playback->title(), "Track 2");
        QCOMPARE(playback->position(), 77.5);
        QVERIFY(playback->paused());
        QVERIFY(reports.isEmpty()); // nothing is playing yet
        playback->restore("garbage"); // changes nothing
        QCOMPARE(playback->title(), "Track 2");
    }

    void shuffleAndRepeatSurviveARestart()
    {
        playback->play(album(), 0, true);
        playback->setRepeat(1);
        const QByteArray saved = playback->saved();

        init(); // a new run
        playback->restore(saved);
        QVERIFY(playback->shuffled());
        QCOMPARE(playback->repeat(), 1);
        playback->setShuffled(false); // the album's own order is still known
        QStringList titles;
        for (const Track &t : playback->tracks())
            titles.append(t.title);
        QCOMPARE(titles, QStringList({"Track 1", "Track 2", "Track 3"}));
    }

    void aFailedStreamKeepsTheQueue()
    {
        playback->play(album(), 1);
        emit player.positionChanged(30);
        emit player.failed();
        QVERIFY(playback->failed() && playback->paused() && playback->active());
        playback->toggle(); // try again from the same place
        QCOMPARE(player.calls.last(), "load 1");
        QVERIFY(!playback->failed());
        QCOMPARE(playback->position(), 30.0);
    }

    void nextAfterAFailureLoadsTheQueueAgain()
    {
        playback->play(album(), 0);
        emit player.failed(); // the player has dropped its queue by now
        playback->next();
        QCOMPARE(player.calls.last(), "load 1");
        QCOMPARE(playback->title(), "Track 2");
        QVERIFY(!playback->failed() && !playback->paused());
    }

    void signOutStopsPlayback()
    {
        playback->play(album(), 0);
        playback->setServer({}, {});
        QVERIFY(!playback->active());
        QCOMPARE(player.calls.last(), "stop");
    }

    void aNewAddressReachesThePlayer()
    {
        playback->play(album(), 1);
        emit player.positionChanged(12);
        playback->setServer(QUrl("https://server.example:32500"), "token"); // the same: nothing to do
        QCOMPARE(player.calls.count("load 1"), 1);
        playback->setServer(QUrl("https://other.example:32500"), "token");
        QCOMPARE(player.calls.count("load 1"), 2);
        QCOMPARE(player.urls[1].host(), "other.example");
        QCOMPARE(playback->position(), 12.0);
    }

    // The real engine: a queue longer than mpv's limit of unanswered commands.
    void mpvTakesALongQueue()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        const QUrl a = QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 800));
        const QUrl b = QUrl::fromLocalFile(wav(dir.path() + "/b.wav", 300));
        QSignalSpy index(&mpv, &Player::indexChanged), position(&mpv, &Player::positionChanged);
        mpv.load({a}, 0, 0, false);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        index.clear();
        QList<QUrl> queue(1500, b);
        queue[700] = a; // the playing one, in the middle
        mpv.update(queue, 700);
        // It goes on to the next entry, which shows the position events got through.
        QTRY_VERIFY_WITH_TIMEOUT(index.size() > 0 && index.last()[0].toInt() == 701, 8000);
    }

    void headphoneCorrection()
    {
        QTemporaryDir dir;
        QFile f(dir.path() + "/ParametricEQ.txt");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("Preamp: -4 dB\nFilter 1: ON PK Fc 100 Hz Gain 4 dB Q 1.0\nFilter 2: ON HSC Fc 8000 Hz Gain -2 dB Q 0.7\n");
        f.close();
        QSignalSpy edited(playback, &Playback::eqEdited);
        QVERIFY(!playback->hasEq());
        QVERIFY(!playback->importEq(QUrl::fromLocalFile(dir.path() + "/missing.txt")).isEmpty());
        QCOMPARE(playback->importEq(QUrl::fromLocalFile(f.fileName())), QString());
        QVERIFY(playback->hasEq() && playback->eqEnabled());
        QCOMPARE(player.eq.filters.size(), 2);
        QCOMPARE(player.eq.preamp, -4.0);
        playback->setEqEnabled(false); // kept, but not applied
        QVERIFY(playback->hasEq() && player.eq.isEmpty());
        QCOMPARE(edited.size(), 2);
        // Another device comes with what was stored for it.
        playback->setEq(playback->eqText(), true);
        QCOMPARE(player.eq.filters.size(), 2);
        playback->removeEq();
        QVERIFY(!playback->hasEq() && player.eq.isEmpty());
    }

    // The heart marks the current track, tells the server and is kept with the queue.
    void theHeart()
    {
        QSignalSpy rated(playback, &Playback::rated);
        playback->setLoved(true); // nothing playing: nothing to love
        QCOMPARE(rated.size(), 0);
        playback->play(album(), 1);
        QVERIFY(!playback->loved());
        playback->setLoved(true);
        QVERIFY(playback->loved());
        QCOMPARE(rated.size(), 1);
        QCOMPARE(rated[0][0].toInt(), playback->trackId());
        QCOMPARE(rated[0][1].toInt(), 10);
        playback->next();
        QVERIFY(!playback->loved());
        playback->previous();
        QVERIFY(playback->loved());
        playback->setLoved(false);
        QCOMPARE(rated[1][1].toInt(), 0);
        // The server turning a rating down puts the heart back, and asks nothing more.
        playback->setLoved(true);
        playback->rateFailed(playback->trackId(), 10);
        QVERIFY(!playback->loved());
        QCOMPARE(rated.size(), 3);
        // Kept with the queue.
        playback->setLoved(true);
        int index = 0;
        double position = 0;
        QVERIFY(tracksFromJson(playback->saved(), &index, &position)[index].loved);
    }

    // After a restart the server's word replaces what the saved queue knew.
    void theQueueIsBroughtUpToDate()
    {
        playback->play(album(), 0);
        playback->setLeveling(true);
        QList<Track> fresh = album();
        fresh[0].loved = true;
        fresh[0].hasGain = true;
        fresh[0].gain = -9;
        fresh[0].streamId = 77;
        fresh[0].title = "Renamed"; // not taken: rows do not change under the user
        playback->refresh({fresh[0]});
        QVERIFY(playback->loved());
        QCOMPARE(playback->streamId(), 77);
        QCOMPARE(player.gain, -9.0);
        QVERIFY(playback->title() != "Renamed");
        playback->next();
        QVERIFY(!playback->loved());
    }

    // Leveling gives the player the current track's gain, and nothing when it is off.
    void loudnessLeveling()
    {
        QList<Track> tracks = album();
        tracks[0].hasGain = true;
        tracks[0].gain = -7.5;
        tracks[1].hasGain = true; // a quiet track whose gain would clip it: held at its headroom
        tracks[1].gain = 9;
        tracks[1].peak = 0.5;
        playback->play(tracks, 0);
        QCOMPARE(player.gain, 0.0);
        playback->setLeveling(true);
        QCOMPARE(player.gain, -7.5);
        playback->next();
        QVERIFY(qAbs(player.gain - 6.0206) < 0.001);
        playback->next(); // not measured
        QCOMPARE(player.gain, 0.0);
        playback->previous();
        playback->setLeveling(false);
        QCOMPARE(player.gain, 0.0);
    }

    // The real engine takes the filter chain and a leveling gain, and still plays.
    void mpvAppliesAnEqualizer()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        QTest::failOnWarning(QRegularExpression("equalizer|gain")); // mpv turning either down
        mpv.setGain(-7.5);
        mpv.setEq(parseParametricEq("Preamp: -4 dB\nFilter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\n"
                                    "Filter 2: ON PK Fc 2000 Hz Gain -3.0 dB Q 1.41\nFilter 3: ON HSC Fc 10000 Hz Gain -2 dB Q 0.70\n"));
        QSignalSpy finished(&mpv, &Player::finished), failed(&mpv, &Player::failed);
        mpv.load({QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 400))}, 0, 0, false);
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
        QCOMPARE(failed.size(), 0);
        mpv.setEq({}); // and off again
    }

    void stopEmptiesTheQueue()
    {
        playback->play(album(), 0);
        playback->stop();
        QVERIFY(!playback->active());
        QCOMPARE(player.calls.last(), "stop");
        QVERIFY(reports.last().contains("state=stopped"));
    }

    void mpvReportsAMissingFile()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        QSignalSpy failed(&mpv, &Player::failed), finished(&mpv, &Player::finished);
        mpv.load({QUrl::fromLocalFile(dir.path() + "/missing.wav"),
                  QUrl::fromLocalFile(wav(dir.path() + "/b.wav", 300))}, 0, 0, false);
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 5000);
        QTest::qWait(600);
        QCOMPARE(finished.size(), 0); // it did not move on to the next file
    }

    // The real engine: two short files play one after the other, then the queue ends.
    void mpvPlaysAQueue()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        QSignalSpy index(&mpv, &Player::indexChanged), finished(&mpv, &Player::finished);
        QSignalSpy duration(&mpv, &Player::durationChanged), position(&mpv, &Player::positionChanged);
        mpv.load({QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 600)),
                  QUrl::fromLocalFile(wav(dir.path() + "/b.wav", 600)),
                  QUrl::fromLocalFile(wav(dir.path() + "/c.wav", 900))}, 1, 0, false);
        QTRY_VERIFY_WITH_TIMEOUT(finished.size() == 1, 8000);
        QList<int> played;
        for (const auto &args : index)
            played.append(args[0].toInt());
        QCOMPARE(played, QList<int>({1, 2})); // started at the second file
        QVERIFY(position.size() >= 2);
        bool sawLength = false;
        for (const auto &args : duration)
            sawLength |= qAbs(args[0].toDouble() - 0.9) < 0.05;
        QVERIFY(sawLength);
    }

    void mpvStartsPausedAtAPosition()
    {
        setlocale(LC_NUMERIC, "C");
        QTemporaryDir dir;
        MpvPlayer mpv(dir.path() + "/cache", {{"ao", "null"}});
        QSignalSpy position(&mpv, &Player::positionChanged), paused(&mpv, &Player::pausedChanged);
        mpv.load({QUrl::fromLocalFile(wav(dir.path() + "/a.wav", 3000))}, 0, 1.5, true);
        QTRY_VERIFY_WITH_TIMEOUT(!position.isEmpty(), 5000);
        QVERIFY(qAbs(position.first()[0].toDouble() - 1.5) < 0.1);
        QVERIFY(!paused.isEmpty() && paused.last()[0].toBool());
    }
};

QTEST_GUILESS_MAIN(TestPlayback)
#include "tst_playback.moc"
