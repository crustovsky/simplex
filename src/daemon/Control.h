#pragma once

#include <QJsonObject>
#include <QObject>
#include <QUrlQuery>
#include <functional>

class Playback;
class PlexSession;
class QNetworkAccessManager;
class QNetworkReply;

// A way to ask the music server of this session.
std::function<QNetworkReply *(const QString &)> serverGet(QNetworkAccessManager &net, PlexSession &session);

// What a remote control can ask of the player, as plain requests and JSON answers.
// The headless player (simplexd) owns the queue and the playback; the command line, the
// desktop app and anything else are remote controls that all see the same state.
//
//   GET  /status                 what is playing, where, and how
//   GET  /queue                  the tracks of the queue; from=N&count=M for a part of it
//   GET  /cover?album=ID&size=N  the playing track's cover as a JPEG, N pixels wide (HttpServer asks cover());
//                                album says whose is expected (404 when another plays) and keeps a browser's
//                                cache from showing the last album's
//   GET  /search?q=text          artists, albums and tracks on the server, with their ids
//   GET  /albums?artist=ID       that artist's albums, newest first
//   POST /play?album=ID          replace the queue and play; also playlist=ID or track=ID,ID..
//                                with index=N to start at another track and shuffle=1
//   POST /add?album=ID           append to the queue (same sources); next=1 puts it after the current track
//   POST /pause /resume /toggle /next /previous /stop
//   POST /seek?position=S        or by=S to move relative to where it is
//   POST /jump?index=N           play that track of the queue
//   POST /remove?index=N         /move?from=N&to=M
//   POST /shuffle?on=1  /repeat?mode=off|all|one  /leveling?on=1
//   GET  /state                  the whole queue as the player saves it, for a remote control that mirrors it
//   POST /state                  replace it with the one in the body (JSON); paused=1 to start paused,
//                                keep=1 when only the queue around the playing track changed
// The status carries "revision", which moves on whenever the queue, shuffle or repeat change.
class Control : public QObject
{
    Q_OBJECT
public:
    using Answer = std::function<void(int status, const QJsonObject &body)>;

    // get: asks the music server for a path, with the session's address and token.
    using Get = std::function<QNetworkReply *(const QString &path)>;
    Control(Playback &playback, Get get, PlexSession &session, QObject *parent = nullptr);

    // Always answers, at once or when the server has: 200 with the result, 400 for a
    // request that makes no sense, 404 for an unknown path or item, 502 when the music
    // server could not be asked.
    void handle(const QByteArray &method, const QString &path, const QUrlQuery &query, const QByteArray &body, const Answer &answer);
    QJsonObject status() const;

    // The playing track's cover from the music server, so that a page in a browser needs
    // no token of the server's: 200 with the JPEG, or another status with what went wrong.
    using Picture = std::function<void(int status, const QByteArray &data)>;
    void cover(const QUrlQuery &query, const Picture &answer);

signals:
    void changed(); // the status is no longer what it was (not for the position ticking on)

private:
    QJsonObject queue(int from, int count) const;
    void search(const QString &text, const Answer &answer);
    void albums(const QString &artist, const Answer &answer);
    // Fetches the tracks a request names (album, playlist or track ids), then calls use.
    void withTracks(const QUrlQuery &query, const Answer &answer, const std::function<void(const QList<struct Track> &)> &use);

    void revise();

    Playback &m_playback;
    int m_revision = 0;
    size_t m_signature = 0;
    Get m_get;
    PlexSession &m_session;
};
