#include "Playback.h"

#include "Player.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <algorithm>

static Playback *s_instance = nullptr;

Playback::Playback(Player &player, std::function<void(const QString &)> report, QObject *parent)
    : QObject(parent), m_player(player), m_report(std::move(report))
{
    s_instance = this;
    connect(this, &Playback::trackChanged, this, &Playback::applyGain);
    connect(&player, &Player::indexChanged, this, &Playback::moveTo);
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
    const bool moved = base != m_base;
    m_base = base;
    m_player.setAuthHeader("X-Plex-Token", token.toUtf8());
    if (!active() || !moved)
        return;
    if (base.isEmpty()) { // signed out: nothing to play from, and nowhere to report to
        m_player.stop();
        clear();
    } else {
        // The player holds addresses on the old connection; give it the new ones.
        load(m_position, m_paused);
    }
}

// Another track of the queue is the playing one: the player said so, or was just told to.
void Playback::moveTo(int index)
{
    if (index == this->index() || index < 0 || index >= tracks().size())
        return;
    // A track that ran to its end counts as played, whenever the last update was.
    if (active() && m_position >= 0.9 * duration()) {
        m_position = duration();
        sendTimeline("stopped");
    }
    m_queue.setCurrent(index);
    m_position = 0;
    m_playerDuration = 0;
    emit trackChanged();
    emit positionChanged();
    emit durationChanged();
    sendTimeline("playing");
    emit changed();
}

void Playback::go(int row)
{
    if (!m_failed) {
        m_player.jump(row);
        // At once, not when the player confirms: an edit of the queue made in between
        // would be worked out around the track that was playing before.
        moveTo(row);
        return;
    }
    // After a failure the player has let go of the queue: load it again from there.
    m_queue.setCurrent(row);
    load(0, false);
    sendTimeline("playing");
    emit changed();
}

double Playback::duration() const
{
    if (!active())
        return 0;
    // The library's duration is known at once; the player's arrives with the stream.
    return m_playerDuration > 0 ? m_playerDuration : m_queue.currentTrack().durationMs / 1000.0;
}

void Playback::clear()
{
    m_queue.reset({}, -1);
    m_order.clear();
    m_position = 0;
    m_playerDuration = 0;
    emit trackChanged();
    emit positionChanged();
    emit durationChanged();
    emit changed();
}

QList<QUrl> Playback::urls() const
{
    QList<QUrl> urls;
    for (const Track &t : tracks()) {
        QUrl url = m_base;
        url.setPath(t.partKey);
        urls.append(url);
    }
    return urls;
}

void Playback::load(double position, bool paused)
{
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
    m_player.load(urls(), index(), position, paused);
    emit trackChanged();
    emit positionChanged();
    emit durationChanged();
}

void Playback::pushQueue()
{
    m_player.update(urls(), index());
    emit trackChanged(); // the index and what comes next may have changed
    emit changed();
}

void Playback::play(const QList<Track> &tracks, int index, bool shuffle)
{
    if (index < 0 || index >= tracks.size())
        return;
    if (active())
        sendTimeline("stopped");
    m_order.clear();
    for (int i = 0; i < tracks.size(); ++i)
        m_order[tracks[i].id] = i;
    m_queue.reset(tracks, index);
    if (m_shuffled != shuffle) {
        m_shuffled = shuffle;
        emit shuffledChanged();
    }
    if (shuffle) {
        // The picked track first, everything else after it in random order.
        QList<Track> rest = tracks;
        const Track first = rest.takeAt(index);
        std::shuffle(rest.begin(), rest.end(), *QRandomGenerator::global());
        rest.prepend(first);
        m_queue.reset(rest, 0);
    }
    load(0, false);
    sendTimeline("playing");
    emit changed();
}

void Playback::add(const QList<Track> &tracks, bool next)
{
    if (tracks.isEmpty())
        return;
    if (!active()) {
        play(tracks, 0);
        return;
    }
    int place = m_order.size();
    for (const Track &t : tracks)
        m_order.insert(t.id, place++);
    m_queue.insert(next ? index() + 1 : this->tracks().size(), tracks);
    pushQueue();
}

void Playback::playAt(int row)
{
    if (row >= 0 && row < tracks().size() && row != index())
        go(row);
}

void Playback::remove(int row)
{
    if (row < 0 || row >= tracks().size() || row == index())
        return;
    m_queue.remove(row);
    pushQueue();
}

void Playback::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= tracks().size() || to >= tracks().size())
        return;
    m_queue.move(from, to);
    pushQueue();
}

void Playback::setShuffled(bool shuffled)
{
    if (shuffled == m_shuffled)
        return;
    m_shuffled = shuffled;
    emit shuffledChanged();
    if (!active())
        return;
    QList<Track> all = tracks();
    const auto upcoming = all.begin() + index() + 1;
    if (shuffled)
        std::shuffle(upcoming, all.end(), *QRandomGenerator::global());
    else
        std::stable_sort(upcoming, all.end(), [this](const Track &a, const Track &b) {
            return m_order.value(a.id) < m_order.value(b.id);
        });
    m_queue.reset(all, index());
    pushQueue();
}

void Playback::setDevice(const QString &name)
{
    const QString device = name.isEmpty() ? "auto" : name;
    if (device == m_device)
        return;
    m_device = device;
    m_player.setDevice(device);
    emit deviceChanged();
}

void Playback::setLoved(bool loved)
{
    if (!active() || loved == this->loved())
        return;
    m_queue.setLoved(trackId(), loved);
    emit rated(trackId(), loved ? 10 : 0);
    emit trackChanged();
    emit changed(); // kept with the queue
}

void Playback::rateFailed(int trackId, int rating)
{
    m_queue.setLoved(trackId, rating < 10);
    emit trackChanged();
    emit changed();
}

void Playback::refresh(const QList<Track> &fresh)
{
    if (tracks().isEmpty() || fresh.isEmpty())
        return;
    m_queue.refresh(fresh);
    emit trackChanged(); // the heart, the gain and the stream of the current one
    emit changed();
}

void Playback::setLeveling(bool on)
{
    if (on == m_leveling)
        return;
    m_leveling = on;
    applyGain();
    emit levelingChanged();
}

// The gain follows the current track. Within an album it is the album's and does not
// change; between albums it changes as the new track is reported, a moment after the
// seam when the two play gaplessly.
void Playback::applyGain()
{
    const double gain = m_leveling && active() ? levelingGain(m_queue.currentTrack()) : 0;
    if (gain == m_gain)
        return;
    m_gain = gain;
    m_player.setGain(gain);
}

void Playback::setEq(const QString &text, bool enabled, const QString &name)
{
    m_eqText = text;
    m_eqName = text.isEmpty() ? QString() : name;
    m_eq = parseParametricEq(text);
    m_eqEnabled = enabled && !m_eq.isEmpty();
    m_player.setEq(m_eqEnabled ? m_eq : Eq());
    emit eqChanged();
}

void Playback::setEqEnabled(bool enabled)
{
    if (enabled == m_eqEnabled || m_eq.isEmpty())
        return;
    setEq(m_eqText, enabled, m_eqName);
    emit eqEdited();
}

QString Playback::eqSummary() const
{
    if (m_eq.isEmpty())
        return {};
    const int n = m_eq.filters.size();
    const QString preamp = QString::number(m_eq.preamp, 'f', 1);
    return n == 1 ? tr("1 filter, preamp %1 dB").arg(preamp) : tr("%1 filters, preamp %2 dB").arg(n).arg(preamp);
}

QString Playback::importEq(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly))
        return tr("Could not open the file.");
    if (f.size() > 64 * 1024)
        return tr("That is not a ParametricEQ.txt file.");
    const QString text = QString::fromUtf8(f.readAll());
    if (!useEq(text, QFileInfo(f).completeBaseName()))
        return tr("No filters found. Pick the ParametricEQ.txt of your headphones from AutoEq.");
    return {};
}

bool Playback::useEq(const QString &text, const QString &name)
{
    if (parseParametricEq(text).isEmpty())
        return false;
    setEq(text, true, name);
    emit eqEdited();
    return true;
}

void Playback::removeEq()
{
    if (m_eqText.isEmpty())
        return;
    setEq({}, false);
    emit eqEdited();
}

QVariantList Playback::devices() const
{
    QVariantList out;
    for (const AudioDevice &d : m_player.devices())
        out.append(QVariantMap{{"name", d.name}, {"description", d.description}});
    return out;
}

void Playback::setRepeat(int repeat)
{
    if (repeat == m_repeat || repeat < 0 || repeat > 2)
        return;
    m_repeat = repeat;
    m_player.setRepeat(Player::Repeat(repeat));
    emit repeatChanged();
    emit trackChanged(); // whether there is a next track
    emit changed();
}

QByteArray Playback::saved() const
{
    // With shuffle and repeat, and each track's place in the unshuffled queue so that
    // shuffle can still be switched off after a restart.
    return snapshot()();
}

std::function<QByteArray()> Playback::snapshot() const
{
    // The copies are cheap (shared); turning a long queue into JSON is not.
    return [tracks = tracks(), places = m_order, index = index(), position = m_position,
            shuffled = m_shuffled, repeat = m_repeat] {
        QJsonArray order;
        for (const Track &t : tracks)
            order.append(places.value(t.id));
        return tracksToJson(tracks, index, position, {{"shuffled", shuffled}, {"repeat", repeat}, {"order", order}});
    };
}

void Playback::restore(const QByteArray &saved)
{
    int index = 0;
    double position = 0;
    if (!tracksFromJson(saved, &index, &position, nullptr).isEmpty())
        adopt(saved, false, true);
}

void Playback::adopt(const QByteArray &saved, bool keepPlaying, bool paused)
{
    int index = 0;
    double position = 0;
    QJsonObject extra;
    const QList<Track> tracks = tracksFromJson(saved, &index, &position, &extra);
    if (!m_base.isValid())
        return;
    if (tracks.isEmpty()) {
        if (active()) {
            m_player.stop();
            clear();
        }
        return;
    }
    // Going on undisturbed only makes sense around the same track.
    keepPlaying = keepPlaying && active() && tracks[index].id == m_queue.currentTrack().id;
    const QJsonArray order = extra["order"].toArray();
    m_order.clear();
    for (int i = 0; i < tracks.size(); ++i)
        m_order[tracks[i].id] = order.size() == tracks.size() ? order[i].toInt() : i;
    if (m_shuffled != extra["shuffled"].toBool()) {
        m_shuffled = !m_shuffled;
        emit shuffledChanged();
    }
    if (const int repeat = extra["repeat"].toInt(); repeat != m_repeat && repeat >= 0 && repeat <= 2) {
        m_repeat = repeat;
        m_player.setRepeat(Player::Repeat(repeat));
        emit repeatChanged();
    }
    m_queue.reset(tracks, index);
    if (keepPlaying)
        pushQueue();
    else
        load(position, paused);
    emit changed();
}

void Playback::setRemote(bool remote)
{
    if (remote == m_remote || (remote && m_remoteHost.isEmpty()))
        return;
    m_remote = remote;
    emit remoteChanged();
}

void Playback::setRemoteConnected(bool connected)
{
    if (std::exchange(m_remoteConnected, connected) != connected)
        emit remoteChanged();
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
    if (hasNext())
        go((index() + 1) % tracks().size());
}

void Playback::previous()
{
    if (!active())
        return;
    if (m_position > 3 || index() == 0)
        seek(0);
    else
        go(index() - 1);
}

void Playback::seek(double seconds)
{
    if (!active())
        return;
    seconds = qBound(0.0, seconds, duration());
    m_player.seek(seconds);
    m_position = seconds; // at once, not when the player next reports where it is
    emit positionChanged();
    emit seeked(seconds);
}

void Playback::sendTimeline(const char *state)
{
    if (m_remote)
        return; // the player that makes the sound reports it
    const Track &t = m_queue.currentTrack();
    const QString key = QString::fromLatin1(QUrl::toPercentEncoding(QString("/library/metadata/%1").arg(t.id)));
    // One arg() call: the encoded key holds "%2F", which a chained arg() would take for a marker.
    m_report(QString("/:/timeline?ratingKey=%1&key=%2&state=%3&time=%4&duration=%5")
                 .arg(QString::number(t.id), key, QLatin1String(state),
                      QString::number(qint64(m_position * 1000)), QString::number(t.durationMs)));
}
