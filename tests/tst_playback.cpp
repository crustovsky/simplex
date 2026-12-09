#include "MpvPlayer.h"
#include "Playback.h"
#include "Player.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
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
    void setPaused(bool paused) override { calls.append(paused ? "pause" : "resume"); emit pausedChanged(paused); }
    void seek(double s) override { calls.append("seek " + QByteArray::number(s)); emit positionChanged(s); }
    void jump(int index) override { calls.append("jump " + QByteArray::number(index)); emit indexChanged(index); }
    void stop() override { calls.append("stop"); }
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
