#include "MpvPlayer.h"

#include <QDir>
#include <QList>
#include <cmath>
#include <mpv/client.h>

MpvPlayer::MpvPlayer(const QString &cacheDir, const QHash<QByteArray, QByteArray> &extraOptions, QObject *parent)
    : Player(parent)
{
    m_mpv = mpv_create();
    if (!m_mpv)
        qFatal("mpv_create failed (is LC_NUMERIC \"C\"?)");
    QDir().mkpath(cacheDir);

    QHash<QByteArray, QByteArray> options{
        // Audio only, nothing from the user's own mpv setup.
        {"config", "no"}, {"vid", "no"}, {"audio-display", "no"}, {"terminal", "no"},
        {"load-scripts", "no"}, {"ytdl", "no"}, {"input-default-bindings", "no"},
        {"idle", "yes"}, {"audio-client-name", "Simplex"},
        // Gapless when the format matches; the next track is opened ahead of time.
        {"gapless-audio", "weak"}, {"prefetch-playlist", "yes"},
        // Buffer whole tracks, on disk so it does not count towards memory.
        {"cache", "yes"}, {"cache-on-disk", "yes"}, {"demuxer-cache-dir", cacheDir.toUtf8()},
        {"demuxer-max-bytes", "512MiB"}, {"demuxer-max-back-bytes", "64MiB"},
        // The first play of a Tidal track waits while the server downloads it.
        {"network-timeout", "120"},
    };
    options.insert(extraOptions);
    for (auto it = options.cbegin(); it != options.cend(); ++it) {
        if (mpv_set_option_string(m_mpv, it.key(), it.value()) < 0)
            qWarning("mpv: option %s=%s not accepted", it.key().constData(), it.value().constData());
    }
    if (mpv_initialize(m_mpv) < 0)
        qFatal("mpv_initialize failed");

    mpv_observe_property(m_mpv, 0, "playlist-pos", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "idle-active", MPV_FORMAT_FLAG);
    // mpv calls this from its own threads: hop to ours and read the events there.
    mpv_set_wakeup_callback(m_mpv, [](void *self) {
        QMetaObject::invokeMethod(static_cast<MpvPlayer *>(self), "drain", Qt::QueuedConnection);
    }, this);
}

MpvPlayer::~MpvPlayer()
{
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
    mpv_terminate_destroy(m_mpv);
}

void MpvPlayer::command(std::initializer_list<QByteArray> args, quint64 reply)
{
    QList<const char *> argv;
    for (const QByteArray &a : args)
        argv.append(a.constData());
    argv.append(nullptr);
    mpv_command_async(m_mpv, reply, argv.data());
}

void MpvPlayer::setAuthHeader(const QByteArray &name, const QByteArray &value)
{
    mpv_set_property_string(m_mpv, "http-header-fields", name + ": " + value);
}

void MpvPlayer::load(const QList<QUrl> &urls, int index, double position, bool paused)
{
    QByteArray list = "memory://#EXTM3U\n";
    for (const QUrl &url : urls)
        list += url.toEncoded() + '\n';
    mpv_set_property_string(m_mpv, "playlist-start", QByteArray::number(index));
    mpv_set_property_string(m_mpv, "start", position > 0 ? QByteArray::number(position, 'f', 3) : QByteArray("none"));
    m_resetStart = position > 0; // "start" must only apply to the first file
    mpv_set_property_string(m_mpv, "pause", paused ? "yes" : "no");
    m_stopped = false;
    m_updates = 0;
    ++m_batch; // answers to updates of the queue before this one no longer count
    m_reported = -1;
    m_index = index;
    m_urls = urls;
    m_loaded = false; // true once the first file has started
    m_lastPosition = -1;
    command({"loadlist", list, "replace"});
}

void MpvPlayer::update(const QList<QUrl> &urls, int index)
{
    // Drop everything but the playing entry, then put the new neighbours around it.
    // The playlist position jumps about while this runs; those values are skipped
    // until mpv has answered every command of the update.
    // Each side goes in as one list: mpv takes at most 1000 unanswered commands, so
    // one command per track dropped the rest of a long queue and the marker with it.
    const auto list = [&urls](int from, int to) {
        QByteArray list = "memory://#EXTM3U\n";
        for (int i = from; i < to; ++i)
            list += urls[i].toEncoded() + '\n';
        return list;
    };
    // mpv may have moved on to another entry and not said so yet (a track ended this
    // instant). Then what plays is not the track the caller built the new queue around:
    // find where that one is now and build around it; its position is reported once
    // the update is through. Not while a load or an update is still on its way: then
    // what mpv holds is not m_urls yet.
    if (m_loaded && !m_stopped && m_updates == 0) {
        int64_t actual = -1;
        if (mpv_get_property(m_mpv, "playlist-pos", MPV_FORMAT_INT64, &actual) >= 0 && actual >= 0
            && actual != m_index && actual < m_urls.size()) {
            int at = urls.indexOf(m_urls[actual], qMin(index + 1, int(urls.size())));
            if (at < 0)
                at = urls.indexOf(m_urls[actual]);
            if (at < 0) {
                // It is not in the queue any more (it was the one taken out): start what
                // follows the track the caller meant.
                int paused = 0;
                mpv_get_property(m_mpv, "pause", MPV_FORMAT_FLAG, &paused);
                load(urls, qMin(index + 1, int(urls.size()) - 1), 0, paused);
                return;
            }
            index = at;
        }
    }
    m_urls = urls;
    m_index = index;
    // The update is through when each of its commands has answered. mpv reads a list on
    // a thread of its own, so a later command answers before a loadlist has taken
    // effect: waiting for one sent after them let half-built positions through.
    command({"playlist-clear"});
    if (index > 0) {
        ++m_updates;
        command({"loadlist", list(0, index), "insert-at", "0"}, m_batch);
    }
    if (index + 1 < urls.size()) {
        ++m_updates;
        command({"loadlist", list(index + 1, urls.size()), "append"}, m_batch);
    }
    ++m_updates;
    command({"ignore"}, m_batch);
}

void MpvPlayer::setRepeat(Repeat repeat)
{
    mpv_set_property_string(m_mpv, "loop-playlist", repeat == RepeatAll ? "inf" : "no");
    mpv_set_property_string(m_mpv, "loop-file", repeat == RepeatOne ? "inf" : "no");
}

void MpvPlayer::setPaused(bool paused)
{
    mpv_set_property_string(m_mpv, "pause", paused ? "yes" : "no");
}

void MpvPlayer::seek(double seconds)
{
    command({"seek", QByteArray::number(seconds, 'f', 3), "absolute"});
}

void MpvPlayer::jump(int index)
{
    // A restored position belongs to the track it was saved with, not to this one.
    if (m_resetStart) {
        m_resetStart = false;
        mpv_set_property_string(m_mpv, "start", "none");
    }
    mpv_set_property_string(m_mpv, "playlist-pos", QByteArray::number(index));
    m_index = index;
}

// Where mpv is now, asked there and then. What a playlist-pos event carries was read
// some time before it arrives: during an update of the queue that is a position in a
// list half rebuilt, and it can arrive after the update is through.
void MpvPlayer::reportIndex()
{
    int64_t pos = -1;
    if (mpv_get_property(m_mpv, "playlist-pos", MPV_FORMAT_INT64, &pos) < 0 || pos < 0)
        return;
    m_index = int(pos);
    // Once per position: asking at every event would say the same one again whenever
    // mpv's own report of it was still on its way.
    if (std::exchange(m_reported, int(pos)) == pos)
        return;
    m_lastPosition = -1;
    emit indexChanged(int(pos));
}

void MpvPlayer::stop()
{
    m_loaded = false;
    command({"stop"});
}

QList<AudioDevice> MpvPlayer::devices() const
{
    QList<AudioDevice> devices;
    mpv_node list;
    if (mpv_get_property(m_mpv, "audio-device-list", MPV_FORMAT_NODE, &list) < 0)
        return devices;
    if (list.format == MPV_FORMAT_NODE_ARRAY) {
        for (int i = 0; i < list.u.list->num; ++i) {
            const mpv_node &entry = list.u.list->values[i];
            if (entry.format != MPV_FORMAT_NODE_MAP)
                continue;
            AudioDevice d;
            for (int k = 0; k < entry.u.list->num; ++k) {
                const QByteArray key(entry.u.list->keys[k]);
                const mpv_node &value = entry.u.list->values[k];
                if (value.format != MPV_FORMAT_STRING)
                    continue;
                if (key == "name")
                    d.name = QString::fromUtf8(value.u.string);
                else if (key == "description")
                    d.description = QString::fromUtf8(value.u.string);
            }
            if (!d.name.isEmpty())
                devices.append(d);
        }
    }
    mpv_free_node_contents(&list);

    // mpv lists every device once per audio system it was built with (57 entries on a
    // PipeWire desktop, 43 of them raw ALSA). Keep "auto" and the devices of the first
    // system, which is the one mpv itself prefers. A bare driver name ("pipewire") is
    // that system's default, the same thing as "auto".
    QString driver;
    QList<AudioDevice> kept;
    for (const AudioDevice &d : devices) {
        if (d.name == "auto") {
            kept.prepend({d.name, tr("System default")});
            continue;
        }
        const QString prefix = d.name.section('/', 0, 0);
        if (driver.isEmpty())
            driver = prefix;
        if (prefix == driver && d.name.contains('/'))
            kept.append(d);
    }
    return kept;
}

void MpvPlayer::setDevice(const QString &name)
{
    mpv_set_property_string(m_mpv, "audio-device", name.isEmpty() ? "auto" : name.toUtf8().constData());
}

void MpvPlayer::setEq(const Eq &eq)
{
    // One chain of ffmpeg filters: the preamp first, then each filter in turn.
    QByteArrayList chain;
    const auto number = [](double v) { return QByteArray::number(v, 'f', 3); };
    if (!eq.isEmpty() && eq.preamp != 0)
        chain.append("volume=" + number(eq.preamp) + "dB");
    for (const EqFilter &f : eq.filters) {
        const char *name = f.type == EqFilter::LowShelf ? "lowshelf" : f.type == EqFilter::HighShelf ? "highshelf" : "equalizer";
        chain.append(QByteArray(name) + "=f=" + number(f.frequency) + ":t=q:w=" + number(f.q) + ":g=" + number(f.gain));
    }
    const QByteArray af = chain.isEmpty() ? QByteArray() : "lavfi=[" + chain.join(',') + "]";
    if (mpv_set_property_string(m_mpv, "af", af) < 0)
        qWarning("mpv: the equalizer was not accepted");
}

void MpvPlayer::setGain(double decibels)
{
    if (mpv_set_property(m_mpv, "volume-gain", MPV_FORMAT_DOUBLE, &decibels) < 0)
        qWarning("mpv: the leveling gain was not accepted");
}

void MpvPlayer::drain()
{
    while (true) {
        const mpv_event *event = mpv_wait_event(m_mpv, 0);
        if (event->event_id == MPV_EVENT_NONE)
            return;
        if (event->event_id == MPV_EVENT_COMMAND_REPLY && event->reply_userdata == m_batch && m_updates > 0) {
            if (--m_updates == 0 && !m_stopped)
                reportIndex(); // the queue is whole again: say where it stands
        }
        if (event->event_id == MPV_EVENT_START_FILE && !m_stopped)
            m_loaded = true;
        if (event->event_id == MPV_EVENT_END_FILE
            && static_cast<mpv_event_end_file *>(event->data)->reason == MPV_END_FILE_REASON_ERROR) {
            // Do not let mpv run through the rest of the queue failing each one.
            if (m_stopped)
                continue;
            m_loaded = false;
            m_stopped = true; // until the next load()
            command({"stop"});
            emit failed();
        }
        if (event->event_id == MPV_EVENT_FILE_LOADED && m_resetStart) {
            m_resetStart = false;
            mpv_set_property_string(m_mpv, "start", "none");
        }
        if (event->event_id != MPV_EVENT_PROPERTY_CHANGE)
            continue;
        const auto *p = static_cast<mpv_event_property *>(event->data);
        const QByteArray name(p->name);
        if (p->format == MPV_FORMAT_NONE) { // the property has no value right now
            if (name == "duration")
                emit durationChanged(0);
            continue;
        }
        if (m_stopped)
            continue; // mpv is winding down after a failure
        if (name == "playlist-pos") {
            if (m_updates == 0)
                reportIndex();
        } else if (name == "time-pos") {
            // mpv reports this many times a second; a quarter of a second is plenty.
            const double t = *static_cast<double *>(p->data);
            if (std::abs(t - m_lastPosition) >= 0.25) {
                m_lastPosition = t;
                emit positionChanged(t);
            }
        } else if (name == "duration") {
            emit durationChanged(*static_cast<double *>(p->data));
        } else if (name == "pause") {
            emit pausedChanged(*static_cast<int *>(p->data));
        } else if (name == "paused-for-cache") {
            emit bufferingChanged(*static_cast<int *>(p->data));
        } else if (name == "idle-active") {
            if (*static_cast<int *>(p->data) && m_loaded) {
                m_loaded = false;
                emit finished();
            }
        }
    }
}
