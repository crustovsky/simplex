#pragma once

#include "DuplexParse.h"

#include <QObject>
#include <QTimer>
#include <QUrl>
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
    Q_PROPERTY(QString title READ title NOTIFY trackChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY trackChanged)
    Q_PROPERTY(QString album READ album NOTIFY trackChanged)
    Q_PROPERTY(QString thumb READ thumb NOTIFY trackChanged)
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY failedChanged)

public:
    // report gets the path and query of each timeline update for the server.
    Playback(Player &player, std::function<void(const QString &)> report, QObject *parent = nullptr);
    static Playback *create(QQmlEngine *, QJSEngine *);

    void setServer(const QUrl &base, const QString &token);

    bool active() const { return m_index >= 0; }
    int trackId() const { return active() ? m_queue[m_index].id : 0; }
    QString title() const { return active() ? m_queue[m_index].title : QString(); }
    QString artist() const { return active() ? m_queue[m_index].artist : QString(); }
    QString album() const { return active() ? m_queue[m_index].album : QString(); }
    QString thumb() const { return active() ? m_queue[m_index].thumb : QString(); }
    double position() const { return m_position; }
    double duration() const;
    bool paused() const { return m_paused; }
    bool buffering() const { return m_buffering; }
    bool failed() const { return m_failed; }
    bool hasNext() const { return active() && m_index + 1 < m_queue.size(); }

    // The queue as saved between runs. restore() loads it paused, where it was.
    QByteArray saved() const;
    void restore(const QByteArray &saved);

    void play(const QList<Track> &tracks, int index);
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

private:
    void sendTimeline(const char *state);
    void load(double position, bool paused);
    void clear();

    Player &m_player;
    std::function<void(const QString &)> m_report;
    QUrl m_base;
    QList<Track> m_queue;
    int m_index = -1;
    double m_position = 0;
    double m_playerDuration = 0;
    bool m_paused = false;
    bool m_buffering = false;
    bool m_failed = false;
    QTimer m_timelineTimer;
};
