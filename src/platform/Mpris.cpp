#include "Mpris.h"

#include "Playback.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QUrl>

namespace {
const char Path[] = "/org/mpris/MediaPlayer2";
qlonglong us(double seconds) { return qlonglong(seconds * 1e6); }
}

MprisPlayer::MprisPlayer(Playback &playback, QObject *parent) : QDBusAbstractAdaptor(parent), m_playback(playback)
{
    connect(&playback, &Playback::trackChanged, this,
            [this] { announce({"Metadata", "PlaybackStatus", "CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"}); });
    connect(&playback, &Playback::pausedChanged, this, [this] { announce({"PlaybackStatus"}); });
    connect(&playback, &Playback::seeked, this, [this](double s) { emit Seeked(us(s)); });
}

bool MprisPlayer::active() const { return m_playback.active(); }
bool MprisPlayer::canGoNext() const { return m_playback.hasNext(); }
qlonglong MprisPlayer::position() const { return us(m_playback.position()); }

QString MprisPlayer::playbackStatus() const
{
    return !m_playback.active() ? "Stopped" : m_playback.paused() ? "Paused" : "Playing";
}

QVariantMap MprisPlayer::metadata() const
{
    if (!m_playback.active())
        return {{"mpris:trackid", QVariant::fromValue(QDBusObjectPath("/org/mpris/MediaPlayer2/TrackList/NoTrack"))}};
    QVariantMap m{
        {"mpris:trackid", QVariant::fromValue(QDBusObjectPath(QString("/simplex/track/%1").arg(m_playback.trackId())))},
        {"mpris:length", us(m_playback.duration())},
        {"xesam:title", m_playback.title()},
        {"xesam:album", m_playback.album()},
        {"xesam:artist", QStringList{m_playback.artist()}},
    };
    if (!m_artFile.isEmpty())
        m["mpris:artUrl"] = QUrl::fromLocalFile(m_artFile).toString();
    return m;
}

void MprisPlayer::setArtFile(const QString &path)
{
    m_artFile = path;
    announce({"Metadata"});
}

// Adaptors do not send PropertiesChanged by themselves.
void MprisPlayer::announce(const QStringList &properties)
{
    QVariantMap changed;
    for (const QString &name : properties)
        changed[name] = property(name.toLatin1());
    QDBusMessage signal = QDBusMessage::createSignal(Path, "org.freedesktop.DBus.Properties", "PropertiesChanged");
    signal << "org.mpris.MediaPlayer2.Player" << changed << QStringList();
    QDBusConnection::sessionBus().send(signal);
}

void MprisPlayer::Next() { m_playback.next(); }
void MprisPlayer::Previous() { m_playback.previous(); }
void MprisPlayer::Pause() { m_playback.setPaused(true); }
void MprisPlayer::Play() { m_playback.setPaused(false); }
void MprisPlayer::PlayPause() { m_playback.toggle(); }
void MprisPlayer::Stop() { m_playback.stop(); }
void MprisPlayer::Seek(qlonglong offset) { m_playback.seek(m_playback.position() + offset / 1e6); }

void MprisPlayer::SetPosition(const QDBusObjectPath &track, qlonglong position)
{
    // Only for the track that is playing, as the specification asks.
    if (track.path() == QString("/simplex/track/%1").arg(m_playback.trackId()))
        m_playback.seek(position / 1e6);
}

Mpris::Mpris(Playback &playback, const QString &artDir, std::function<QNetworkReply *(const QString &)> fetch,
             const QString &name, QObject *parent)
    : QObject(parent), m_playback(playback), m_artDir(artDir), m_fetch(std::move(fetch)),
      m_service("org.mpris.MediaPlayer2." + name)
{
    auto *root = new MprisRoot(this);
    m_player = new MprisPlayer(playback, this);
    connect(root, &MprisRoot::raiseRequested, this, &Mpris::raiseRequested);
    connect(root, &MprisRoot::quitRequested, this, &Mpris::quitRequested);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject(Path, this) || !bus.registerService(m_service))
        qWarning("MPRIS: could not register %s on the session bus", qPrintable(m_service));
    connect(&playback, &Playback::trackChanged, this, &Mpris::updateArt);
    updateArt();
}

Mpris::~Mpris()
{
    QDBusConnection::sessionBus().unregisterService(m_service);
}

void Mpris::updateArt()
{
    const QString thumb = m_playback.thumb();
    if (thumb == m_thumb)
        return; // same album, same cover
    m_thumb = thumb;
    m_player->setArtFile({});
    if (thumb.isEmpty())
        return;
    QNetworkReply *reply = m_fetch("/photo/:/transcode?width=640&height=640&format=jpeg&url="
                                   + QString::fromLatin1(QUrl::toPercentEncoding(thumb)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, thumb] {
        reply->deleteLater();
        if (thumb != m_thumb)
            return;
        if (reply->error() != QNetworkReply::NoError) {
            m_thumb.clear(); // so that the next change of track asks again
            return;
        }
        // A new name per cover, so programs that cache by address notice the change.
        QDir dir(m_artDir);
        dir.mkpath(".");
        for (const QString &old : dir.entryList({"cover-*.jpg"}))
            dir.remove(old);
        const QString path = dir.filePath(QString("cover-%1.jpg").arg(qHash(thumb), 0, 16));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly) && f.write(reply->readAll()) > 0) {
            f.close();
            m_player->setArtFile(path);
        }
    });
}
