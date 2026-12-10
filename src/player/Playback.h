#pragma once

#include "DuplexParse.h"
#include "Eq.h"
#include "QueueModel.h"

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>

class Player;
class QJSEngine;
class QQmlEngine;

// The play queue and what is playing now. Owns no audio code: it tells a Player
// what to do and listens to what it reports.
class Playback : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool active READ active NOTIFY trackChanged)
    Q_PROPERTY(int trackId READ trackId NOTIFY trackChanged)
    Q_PROPERTY(int albumId READ albumId NOTIFY trackChanged)
    Q_PROPERTY(QString title READ title NOTIFY trackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY trackChanged)
    Q_PROPERTY(QString album READ album NOTIFY trackChanged)
    Q_PROPERTY(QString format READ format NOTIFY trackChanged) // "FLAC 44.1/16"
    // The heart: the current track rated at the top, or not rated.
    Q_PROPERTY(bool loved READ loved WRITE setLoved NOTIFY trackChanged)
    Q_PROPERTY(QString thumb READ thumb NOTIFY trackChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY failedChanged)
    Q_PROPERTY(QAbstractItemModel *queue READ queue CONSTANT)
    Q_PROPERTY(int index READ index NOTIFY trackChanged)
    Q_PROPERTY(bool shuffled READ shuffled WRITE setShuffled NOTIFY shuffledChanged)
    Q_PROPERTY(QString device READ device WRITE setDevice NOTIFY deviceChanged)
    // Loudness leveling: each track plays with the gain the server measured for it.
    Q_PROPERTY(bool leveling READ leveling WRITE setLeveling NOTIFY levelingChanged)
    Q_PROPERTY(bool remote READ remote WRITE setRemote NOTIFY remoteChanged)
    Q_PROPERTY(QString remoteHost READ remoteHost CONSTANT)
    Q_PROPERTY(bool remoteConnected READ remoteConnected NOTIFY remoteChanged)
    // Headphone correction for the current output device, from an AutoEq ParametricEQ.txt.
    Q_PROPERTY(bool hasEq READ hasEq NOTIFY eqChanged)
    Q_PROPERTY(bool eqEnabled READ eqEnabled WRITE setEqEnabled NOTIFY eqChanged)
    Q_PROPERTY(QString eqSummary READ eqSummary NOTIFY eqChanged) // "10 filters, preamp -6.2 dB"
    Q_PROPERTY(QString eqName READ eqName NOTIFY eqChanged)       // the headphones, or the file it came from
    Q_PROPERTY(int repeat READ repeat WRITE setRepeat NOTIFY repeatChanged) // 0 off, 1 all, 2 one

public:
    // report gets the path and query of each timeline update for the server.
    Playback(Player &player, std::function<void(const QString &)> report, QObject *parent = nullptr);
    static Playback *create(QQmlEngine *, QJSEngine *);

    void setServer(const QUrl &base, const QString &token);

    bool active() const { return m_queue.current() >= 0; }
    int index() const { return m_queue.current(); }
    int trackId() const { return active() ? m_queue.currentTrack().id : 0; }
    int albumId() const { return active() ? m_queue.currentTrack().albumId : 0; }
    int streamId() const { return active() ? m_queue.currentTrack().streamId : 0; }
    QString title() const { return active() ? m_queue.currentTrack().title : QString(); }
    QString artist() const { return active() ? m_queue.currentTrack().artist : QString(); }
    QString album() const { return active() ? m_queue.currentTrack().album : QString(); }
    bool loved() const { return active() && m_queue.currentTrack().loved; }
    void setLoved(bool loved);
    // The server did not take a rating: the heart goes back to what it was.
    void rateFailed(int trackId, int rating);
    // The server's current word on tracks of the queue, asked for after a restart: a queue
    // kept on disk knows nothing of what was measured or loved since.
    void refresh(const QList<Track> &fresh);
    QString format() const { return active() ? m_queue.currentTrack().format : QString(); }
    QString thumb() const { return active() ? m_queue.currentTrack().thumb : QString(); }
    QAbstractItemModel *queue() { return &m_queue; }
    const QList<Track> &tracks() const { return m_queue.tracks(); }
    bool shuffled() const { return m_shuffled; }
    void setShuffled(bool shuffled); // only what is still to come changes order
    QString device() const { return m_device; }
    void setDevice(const QString &name);
    // The output devices right now, as {name, description}; asked each time a menu opens.
    Q_INVOKABLE QVariantList devices() const;
    // What is kept for the device: the file's text, and whether it is switched on.
    void setEq(const QString &text, bool enabled, const QString &name = {});
    // A correction the user just chose: applied, switched on and kept. False if it holds no filters.
    bool useEq(const QString &text, const QString &name);
    // A correction kept before names existed is called by what it holds.
    QString eqName() const { return m_eqName.isEmpty() ? eqSummary() : m_eqName; }
    QString eqText() const { return m_eqText; }
    bool leveling() const { return m_leveling; }
    void setLeveling(bool on);
    bool hasEq() const { return !m_eq.isEmpty(); }
    bool eqEnabled() const { return m_eqEnabled; }
    void setEqEnabled(bool enabled);
    QString eqSummary() const;
    // Reads a ParametricEQ.txt and switches it on. Returns what went wrong, or nothing.
    Q_INVOKABLE QString importEq(const QUrl &file);
    Q_INVOKABLE void removeEq();
    int repeat() const { return m_repeat; }
    void setRepeat(int repeat);
    double position() const { return m_position; }
    double duration() const;
    bool paused() const { return m_paused; }
    bool buffering() const { return m_buffering; }
    bool failed() const { return m_failed; }
    bool hasNext() const { return active() && (index() + 1 < tracks().size() || m_repeat == 1); }

    // The queue as saved between runs. restore() loads it paused, where it was.
    QByteArray saved() const;
    // The same, to be worked out later and on another thread.
    std::function<QByteArray()> snapshot() const;
    void restore(const QByteArray &saved);
    // Take a whole state, as saved() gives it. keepPlaying: the queue changed around the
    // playing track, which goes on; otherwise start at the state's place, paused or not.
    void adopt(const QByteArray &saved, bool keepPlaying, bool paused);
    // Playing on a headless player elsewhere (remoteHost in the settings file). The
    // switching itself is done by whoever owns the players; this is what the interface sees.
    bool remote() const { return m_remote; }
    void setRemote(bool remote);
    QString remoteHost() const { return m_remoteHost; }
    void setRemoteHost(const QString &host) { m_remoteHost = host; }
    bool remoteConnected() const { return m_remoteConnected; }
    void setRemoteConnected(bool connected);

    void play(const QList<Track> &tracks, int index, bool shuffle = false);
    // Add after the current track (next) or at the end. Starts playing if nothing is.
    void add(const QList<Track> &tracks, bool next);
    Q_INVOKABLE void playAt(int row);
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void setPaused(bool paused);
    Q_INVOKABLE void stop(); // ends playback and empties the queue
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous(); // restarts the track unless it has just begun
    Q_INVOKABLE void seek(double seconds);

signals:
    void trackChanged();
    void positionChanged();
    void durationChanged();
    void pausedChanged();
    void bufferingChanged();
    void failedChanged();
    void seeked(double seconds);
    void changed(); // something worth saving changed
    void shuffledChanged();
    void repeatChanged();
    void deviceChanged();
    void rated(int trackId, int rating); // for the server: 10 for the heart, 0 to take it away
    void levelingChanged();
    void remoteChanged();
    void eqChanged();
    void eqEdited(); // by the user: worth keeping

private:
    void sendTimeline(const char *state);
    void load(double position, bool paused);
    void go(int row); // make another track of the queue the playing one
    void moveTo(int index);
    void clear();
    QList<QUrl> urls() const;
    void pushQueue(); // tell the player the queue changed around the playing track

    Player &m_player;
    std::function<void(const QString &)> m_report;
    QUrl m_base;
    QueueModel m_queue;
    QHash<int, int> m_order; // track id -> place in the unshuffled queue
    bool m_shuffled = false;
    int m_repeat = 0;
    QString m_device = "auto";
    QString m_eqText;
    QString m_eqName;
    Eq m_eq;
    bool m_eqEnabled = false;
    bool m_leveling = false;
    double m_gain = 0; // what the player was last told
    void applyGain();
    double m_position = 0;
    double m_playerDuration = 0;
    bool m_remote = false, m_remoteConnected = false;
    QString m_remoteHost;
    bool m_paused = false;
    bool m_buffering = false;
    bool m_failed = false;
    QTimer m_timelineTimer;
};
