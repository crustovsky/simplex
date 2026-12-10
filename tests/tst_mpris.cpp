#include "Mpris.h"
#include "Playback.h"
#include "Player.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class FakePlayer : public Player
{
public:
    void setAuthHeader(const QByteArray &, const QByteArray &) override {}
    void load(const QList<QUrl> &, int, double, bool) override {}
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

// Talks to the service over the real session bus, under a name of its own.
class TestMpris : public QObject
{
    Q_OBJECT
    const QString service = "org.mpris.MediaPlayer2.simplex_test";
    const QString path = "/org/mpris/MediaPlayer2";

    QVariant get(const QString &name)
    {
        QDBusInterface props(service, path, "org.freedesktop.DBus.Properties");
        QDBusReply<QDBusVariant> reply = props.call("Get", "org.mpris.MediaPlayer2.Player", name);
        return reply.isValid() ? reply.value().variant() : QVariant();
    }

private slots:
    void initTestCase()
    {
        if (!QDBusConnection::sessionBus().isConnected())
            QSKIP("no session bus");
    }

    void controlsAndMetadata()
    {
        QTemporaryDir dir;
        FakePlayer player;
        Playback playback(player, [](const QString &) {});
        playback.setServer(QUrl("https://server.example:32500"), "token");
        Mpris mpris(playback, dir.path(), [](const QString &) -> QNetworkReply * { return nullptr; }, "simplex_test");

        QCOMPARE(get("PlaybackStatus").toString(), "Stopped");
        QCOMPARE(get("CanPlay").toBool(), false);

        QList<Track> tracks;
        for (int i = 1; i <= 2; ++i)
            tracks.append({100 + i, QString("Track %1").arg(i), "Artist", "Album", 100, 1, i, 200000, "/part", {}});
        playback.play(tracks, 0);

        QCOMPARE(get("PlaybackStatus").toString(), "Playing");
        QCOMPARE(get("CanGoNext").toBool(), true);
        QDBusInterface props(service, path, "org.freedesktop.DBus.Properties");
        QDBusReply<QVariantMap> all = props.call("GetAll", "org.mpris.MediaPlayer2.Player");
        QVERIFY(all.isValid());
        const QVariantMap meta = qdbus_cast<QVariantMap>(all.value()["Metadata"]);
        QCOMPARE(meta["xesam:title"].toString(), "Track 1");
        QCOMPARE(meta["xesam:album"].toString(), "Album");
        QCOMPARE(meta["xesam:artist"].toStringList(), QStringList{"Artist"});
        QCOMPARE(meta["mpris:length"].toLongLong(), 200000000ll);
        QVERIFY(!meta.contains("mpris:artUrl")); // no cover, so no address at all

        QDBusInterface control(service, path, "org.mpris.MediaPlayer2.Player");
        control.call("PlayPause");
        QCOMPARE(get("PlaybackStatus").toString(), "Paused");
        control.call("Play");
        QCOMPARE(get("PlaybackStatus").toString(), "Playing");
        control.call("Next");
        QCOMPARE(playback.title(), "Track 2");
        QCOMPARE(get("CanGoNext").toBool(), false);
        control.call("Seek", qlonglong(30000000));
        QCOMPARE(get("Position").toLongLong(), 30000000ll);
        control.call("SetPosition", QVariant::fromValue(QDBusObjectPath("/simplex/track/101")), qlonglong(5000000));
        QCOMPARE(get("Position").toLongLong(), 30000000ll); // not the playing track: ignored
        control.call("SetPosition", QVariant::fromValue(QDBusObjectPath("/simplex/track/102")), qlonglong(5000000));
        QCOMPARE(get("Position").toLongLong(), 5000000ll);
        control.call("Stop");
        QCOMPARE(get("PlaybackStatus").toString(), "Stopped");

        QDBusInterface root(service, path, "org.mpris.MediaPlayer2");
        QCOMPARE(root.property("Identity").toString(), "Simplex");
        QCOMPARE(root.property("DesktopEntry").toString(), "simplex-player");
    }
};

QTEST_GUILESS_MAIN(TestMpris)
#include "tst_mpris.moc"
