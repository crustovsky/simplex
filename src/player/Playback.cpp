#include "Playback.h"

#include "Player.h"

#include <QQmlEngine>

static Playback *s_instance = nullptr;

Playback::Playback(Player &player, std::function<void(const QString &)> report, QObject *parent)
    : QObject(parent), m_player(player), m_report(std::move(report))
{
    s_instance = this;
    connect(&player, &Player::indexChanged, this, [this](int index) {
        if (index == m_index || index < 0 || index >= m_queue.size())
            return;
        // A track that ran to its end counts as played, whenever the last update was.
        if (active() && m_position >= 0.9 * duration()) {
            m_position = duration();
            sendTimeline("stopped");
        }
        m_index = index;
        m_position = 0;
        m_playerDuration = 0;
        emit trackChanged();
        emit positionChanged();
        emit durationChanged();
        sendTimeline("playing");
        emit changed();
    });
    connect(&player, &Player::positionChanged, this, [this](double seconds) {
        m_position = seconds;
        emit positionChanged();
    });
    connect(&player, &Player::durationChanged, this, [this](double seconds) {
        m_playerDuration = seconds;
        emit durationChanged();
    });
    connect(&player, &Player::pausedChanged, this, [this](bool paused) {
        if (paused == m_paused)
            return;
        m_paused = paused;
        emit pausedChanged();
        if (active())
            sendTimeline(paused ? "paused" : "playing");
        emit changed();
    });
    connect(&player, &Player::bufferingChanged, this, [this](bool buffering) {
        m_buffering = buffering;
        emit bufferingChanged();
    });
    connect(&player, &Player::finished, this, [this] {
        if (!active())
            return;
        // The end of the queue: tell the server the last track played through.
        m_position = duration();
        sendTimeline("stopped");
        clear();
    });
    connect(&player, &Player::failed, this, [this] {
        // Keep the queue and the place; play again retries from there.
        m_failed = true;
        m_paused = true;
        emit failedChanged();
        emit pausedChanged();
    });
    // The server counts a play from these updates (at 90% of the track).
    m_timelineTimer.setInterval(10000);
    connect(&m_timelineTimer, &QTimer::timeout, this, [this] {
        if (active() && !m_paused) {
            sendTimeline("playing");
            emit changed();
        }
    });
    m_timelineTimer.start();
}

Playback *Playback::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void Playback::setServer(const QUrl &base, const QString &token)
{
    m_base = base;
    m_player.setAuthHeader("X-Plex-Token", token.toUtf8());
}

double Playback::duration() const
{
    if (!active())
        return 0;
    // The library's duration is known at once; the player's arrives with the stream.
    return m_playerDuration > 0 ? m_playerDuration : m_queue[m_index].durationMs / 1000.0;
}

void Playback::clear()
{
    m_index = -1;
    m_queue.clear();
    m_position = 0;
    m_playerDuration = 0;
    emit trackChanged();
    emit positionChanged();
    emit durationChanged();
    emit changed();
}

void Playback::load(double position, bool paused)
{
    QList<QUrl> urls;
    for (const Track &t : m_queue) {
        QUrl url = m_base;
        url.setPath(t.partKey);
        urls.append(url);
    }
    m_position = position;
    m_playerDuration = 0;
    if (m_failed) {
        m_failed = false;
        emit failedChanged();
    }
    if (m_paused != paused) {
        m_paused = paused;
        emit pausedChanged();
    }
    m_player.load(urls, m_index, position, paused);
    emit trackChanged();
    emit positionChanged();
    emit durationChanged();
}

void Playback::play(const QList<Track> &tracks, int index)
{
    if (index < 0 || index >= tracks.size())
        return;
    if (active())
        sendTimeline("stopped");
    m_queue = tracks;
    m_index = index;
    load(0, false);
    sendTimeline("playing");
    emit changed();
}

QByteArray Playback::saved() const
{
    return tracksToJson(m_queue, m_index, m_position);
}

void Playback::restore(const QByteArray &saved)
{
    int index = 0;
    double position = 0;
    const QList<Track> tracks = tracksFromJson(saved, &index, &position);
    if (tracks.isEmpty() || !m_base.isValid())
        return;
    m_queue = tracks;
    m_index = index;
    load(position, true);
}

void Playback::setPaused(bool paused)
{
    if (!active())
        return;
    if (m_failed && !paused)
        load(m_position, false); // try the stream again, from where it stopped
    else
        m_player.setPaused(paused);
}

void Playback::stop()
{
    if (!active())
        return;
    sendTimeline("stopped");
    m_player.stop();
    clear();
}

void Playback::toggle()
{
    setPaused(!m_paused);
}

void Playback::next()
{
    if (active() && m_index + 1 < m_queue.size())
        m_player.jump(m_index + 1);
}

void Playback::previous()
{
    if (!active())
        return;
    if (m_position > 3 || m_index == 0)
        m_player.seek(0);
    else
        m_player.jump(m_index - 1);
}

void Playback::seek(double seconds)
{
    if (!active())
        return;
    m_player.seek(qBound(0.0, seconds, duration()));
    emit seeked(seconds);
}

void Playback::sendTimeline(const char *state)
{
    const Track &t = m_queue[m_index];
    const QString key = QString::fromLatin1(QUrl::toPercentEncoding(QString("/library/metadata/%1").arg(t.id)));
    // One arg() call: the encoded key holds "%2F", which a chained arg() would take for a marker.
    m_report(QString("/:/timeline?ratingKey=%1&key=%2&state=%3&time=%4&duration=%5")
                 .arg(QString::number(t.id), key, QLatin1String(state),
                      QString::number(qint64(m_position * 1000)), QString::number(t.durationMs)));
}
