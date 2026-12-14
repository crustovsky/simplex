#include "Control.h"

#include "DuplexParse.h"
#include "Playback.h"
#include "PlexSession.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QTimer>
#include <climits>

static QJsonObject trackJson(const Track &t)
{
    return {{"id", t.id}, {"title", t.title}, {"artist", t.artist}, {"album", t.album}, {"albumId", t.albumId},
            {"duration", t.durationMs / 1000.0}, {"format", t.format}, {"loved", t.loved}};
}

static QJsonObject albumJson(const Album &a)
{
    return {{"id", a.id}, {"title", a.title}, {"artist", a.artist}, {"year", a.year}};
}

static QJsonObject error(const QString &text)
{
    return {{"error", text}};
}

std::function<QNetworkReply *(const QString &)> serverGet(QNetworkAccessManager &net, PlexSession &session)
{
    return [&net, &session](const QString &path) {
        QNetworkRequest r(QUrl(session.serverUrl().toString(QUrl::StripTrailingSlash) + path));
        r.setRawHeader("Accept", "application/json");
        r.setRawHeader("X-Plex-Token", session.serverToken().toUtf8());
        r.setTransferTimeout(20000);
        r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
        return net.get(r);
    };
}

Control::Control(Playback &playback, Get get, PlexSession &session, QObject *parent)
    : QObject(parent), m_playback(playback), m_get(std::move(get)), m_session(session)
{
    for (auto signal : {&Playback::trackChanged, &Playback::pausedChanged, &Playback::bufferingChanged,
                        &Playback::failedChanged, &Playback::shuffledChanged, &Playback::repeatChanged,
                        &Playback::levelingChanged, &Playback::durationChanged})
        connect(&playback, signal, this, &Control::changed);
    connect(&playback, &Playback::seeked, this, &Control::changed);
    connect(&playback, &Playback::changed, this, &Control::revise);
    revise();
}

// A new revision when the queue is not what it was: its tracks in order, shuffle, repeat.
void Control::revise()
{
    size_t signature = qHashMulti(0, m_playback.shuffled(), m_playback.repeat(), m_playback.tracks().size());
    for (const Track &t : m_playback.tracks())
        signature = qHashMulti(signature, t.id);
    if (std::exchange(m_signature, signature) != signature) {
        ++m_revision;
        emit changed();
    }
}

QJsonObject Control::status() const
{
    const Playback &p = m_playback;
    const char *state = !p.active() ? "stopped" : p.failed() ? "failed" : p.buffering() ? "buffering"
                      : p.paused() ? "paused" : "playing";
    static const char *repeats[] = {"off", "all", "one"};
    QJsonObject out{{"state", state}, {"position", p.position()}, {"duration", p.duration()},
                    {"index", p.index()}, {"length", int(p.tracks().size())}, {"shuffle", p.shuffled()},
                    {"repeat", repeats[qBound(0, p.repeat(), 2)]}, {"leveling", p.leveling()},
                    {"connected", m_session.state() == PlexSession::Connected}, {"revision", m_revision}};
    if (p.active())
        out["track"] = trackJson(p.tracks()[p.index()]);
    return out;
}

QJsonObject Control::queue(int from, int count) const
{
    const QList<Track> &all = m_playback.tracks();
    from = qBound(0, from, int(all.size()));
    QJsonArray tracks;
    for (int i = from; i < all.size() && i - from < count; ++i)
        tracks.append(trackJson(all[i]));
    return {{"index", m_playback.index()}, {"from", from}, {"tracks", tracks}};
}

void Control::cover(const QUrlQuery &query, const Picture &answer)
{
    const QString thumb = m_playback.thumb();
    if (thumb.isEmpty())
        return answer(404, "nothing is playing, or it has no cover");
    if (query.hasQueryItem("album") && query.queryItemValue("album").toInt() != m_playback.tracks()[m_playback.index()].albumId)
        return answer(404, "another album is playing");
    const int size = query.queryItemValue("size").toInt();
    if (m_session.state() != PlexSession::Connected)
        return answer(502, "not connected to the music server");
    const QString side = QString::number(qBound(64, size ? size : 600, 1024));
    QNetworkReply *reply = m_get("/photo/:/transcode?width=" + side + "&height=" + side + "&format=jpeg&url="
                                 + QString::fromLatin1(QUrl::toPercentEncoding(thumb)));
    connect(reply, &QNetworkReply::finished, this, [reply, answer] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return answer(502, reply->errorString().toUtf8());
        answer(200, reply->readAll());
    });
}

void Control::search(const QString &text, const Answer &answer)
{
    if (text.trimmed().isEmpty())
        return answer(400, error("q is empty"));
    if (m_session.state() != PlexSession::Connected)
        return answer(502, error("not connected to the music server"));
    QNetworkReply *reply = m_get(QString("/hubs/search?query=%1&limit=10&sectionId=%2")
                                             .arg(QString::fromLatin1(QUrl::toPercentEncoding(text.trimmed())), m_session.libraryKey()));
    connect(reply, &QNetworkReply::finished, this, [reply, answer] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return answer(502, error(reply->errorString()));
        QJsonArray artists, albums, tracks;
        for (const SearchHit &hit : parseSearch(reply->readAll())) {
            if (hit.kind == SearchHit::ArtistHit)
                artists.append(QJsonObject{{"id", hit.artist.id}, {"name", hit.artist.title}});
            else if (hit.kind == SearchHit::AlbumHit)
                albums.append(albumJson(hit.album));
            else
                tracks.append(trackJson(hit.track));
        }
        answer(200, {{"artists", artists}, {"albums", albums}, {"tracks", tracks}});
    });
}

void Control::albums(const QString &artist, const Answer &answer)
{
    bool number = false;
    artist.toInt(&number);
    if (!number)
        return answer(400, error("artist takes an id"));
    if (m_session.state() != PlexSession::Connected)
        return answer(502, error("not connected to the music server"));
    QNetworkReply *reply = m_get("/library/metadata/" + artist + "/children");
    connect(reply, &QNetworkReply::finished, this, [reply, answer] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::ContentNotFoundError)
            return answer(404, error("the music server knows no such artist"));
        if (reply->error() != QNetworkReply::NoError)
            return answer(502, error(reply->errorString()));
        QList<Album> found = parseAlbums(reply->readAll());
        std::stable_sort(found.begin(), found.end(), [](const Album &a, const Album &b) { return a.year > b.year; });
        QJsonArray albums;
        for (const Album &a : found)
            albums.append(albumJson(a));
        answer(200, {{"albums", albums}});
    });
}

void Control::withTracks(const QUrlQuery &query, const Answer &answer, const std::function<void(const QList<Track> &)> &use)
{
    // Ids are numbers (several tracks: numbers and commas), so they go into the path as they are.
    const auto number = [&query](const char *key) {
        const QString v = query.queryItemValue(key);
        bool ok = false;
        v.toInt(&ok);
        return ok ? v : QString();
    };
    QString path;
    if (const QString id = number("album"); !id.isEmpty()) {
        path = "/library/metadata/" + id + "/children";
    } else if (const QString id = number("playlist"); !id.isEmpty()) {
        path = "/playlists/" + id + "/items";
    } else {
        QStringList ids;
        for (const QString &part : query.queryItemValue("track").split(',', Qt::SkipEmptyParts)) {
            bool ok = false;
            part.toInt(&ok);
            if (!ok)
                return answer(400, error("track takes ids separated by commas"));
            ids.append(part);
        }
        if (ids.isEmpty())
            return answer(400, error("say what to play: album=ID, playlist=ID or track=ID,ID.."));
        path = "/library/metadata/" + ids.join(',');
    }
    if (m_session.state() != PlexSession::Connected)
        return answer(502, error("not connected to the music server"));
    QNetworkReply *reply = m_get(path);
    connect(reply, &QNetworkReply::finished, this, [reply, answer, use] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::ContentNotFoundError)
            return answer(404, error("the music server knows no such item"));
        if (reply->error() != QNetworkReply::NoError)
            return answer(502, error(reply->errorString()));
        const QList<Track> tracks = parseTracks(reply->readAll());
        if (tracks.isEmpty())
            return answer(404, error("nothing to play there"));
        use(tracks);
    });
}

void Control::handle(const QByteArray &method, const QString &path, const QUrlQuery &query, const QByteArray &body, const Answer &answer)
{
    Playback &p = m_playback;
    // The answer to an action is the status once the player has followed: a pause or a
    // jump only shows when mpv reports it, a moment later. Waits for the next change,
    // and not for long when there is none (pausing what is paused).
    const auto done = [this, answer] {
        auto *wait = new QTimer(this);
        wait->setSingleShot(true);
        connect(wait, &QTimer::timeout, this, [this, wait, answer] {
            wait->deleteLater();
            answer(200, status());
        });
        connect(this, &Control::changed, wait, [wait] { wait->start(40); }); // let the rest of it land
        wait->start(400);
    };
    const auto flag = [&query](const char *key) {
        const QString v = query.queryItemValue(key);
        return v == "1" || v == "true" || v == "on";
    };
    // A whole number given under this name, or nothing.
    const auto whole = [&query](const char *key) -> std::optional<int> {
        bool ok = false;
        const int v = query.queryItemValue(key).toInt(&ok);
        return ok ? std::optional<int>(v) : std::nullopt;
    };
    const auto row = [&](const char *key) -> std::optional<int> {
        const auto v = whole(key);
        return v && *v >= 0 && *v < p.tracks().size() ? v : std::nullopt;
    };

    if (method == "GET") {
        if (path == "/status")
            return answer(200, status());
        if (path == "/queue")
            return answer(200, queue(whole("from").value_or(0), whole("count").value_or(INT_MAX)));
        if (path == "/state")
            return answer(200, {{"state", QJsonDocument::fromJson(p.saved()).object()}, {"paused", p.paused()},
                                {"revision", m_revision}});
        if (path == "/search")
            return search(query.queryItemValue("q", QUrl::FullyDecoded), answer);
        if (path == "/albums")
            return albums(query.queryItemValue("artist"), answer);
        return answer(404, error("no such thing to read; see /status, /queue, /search, /albums"));
    }
    if (method != "POST")
        return answer(400, error("GET reads, POST acts"));

    if (path == "/state") {
        if (!QJsonDocument::fromJson(body).isObject())
            return answer(400, error("the body is not a saved queue"));
        p.adopt(body, flag("keep"), flag("paused"));
        revise();
        return answer(200, status()); // at once: its revision is what the sender waits for
    }
    if (path == "/play") {
        const int index = whole("index").value_or(0);
        const bool shuffle = flag("shuffle");
        return withTracks(query, answer, [this, index, shuffle, done](const QList<Track> &tracks) {
            m_playback.play(tracks, qBound(0, index, int(tracks.size()) - 1), shuffle);
            done();
        });
    }
    if (path == "/add") {
        const bool next = flag("next");
        return withTracks(query, answer, [this, next, done](const QList<Track> &tracks) {
            m_playback.add(tracks, next);
            done();
        });
    }
    if (path == "/pause" || path == "/resume" || path == "/toggle") {
        if (p.active())
            p.setPaused(path == "/pause" ? true : path == "/resume" ? false : !p.paused());
        return done();
    }
    if (path == "/next" || path == "/previous" || path == "/stop") {
        if (path == "/next")
            p.next();
        else if (path == "/previous")
            p.previous();
        else
            p.stop();
        return done();
    }
    if (path == "/seek") {
        bool absolute = false, relative = false;
        const double to = query.queryItemValue("position").toDouble(&absolute);
        const double by = query.queryItemValue("by", QUrl::FullyDecoded).toDouble(&relative);
        if (!absolute && !relative)
            return answer(400, error("seek takes position=seconds or by=seconds"));
        p.seek(absolute ? to : p.position() + by);
        return done();
    }
    if (path == "/jump") {
        const auto to = row("index");
        if (!to)
            return answer(400, error("index is not a track of the queue"));
        p.playAt(*to);
        return done();
    }
    if (path == "/remove") {
        const auto at = row("index");
        if (!at || *at == p.index())
            return answer(400, error("index is not a track of the queue, or it is the one playing"));
        p.remove(*at);
        return done();
    }
    if (path == "/move") {
        const auto from = row("from"), to = row("to");
        if (!from || !to)
            return answer(400, error("from and to must be tracks of the queue"));
        p.move(*from, *to);
        return done();
    }
    if (path == "/shuffle") {
        p.setShuffled(flag("on"));
        return done();
    }
    if (path == "/leveling") {
        p.setLeveling(flag("on"));
        return done();
    }
    if (path == "/repeat") {
        const int mode = QStringList{"off", "all", "one"}.indexOf(query.queryItemValue("mode"));
        if (mode < 0)
            return answer(400, error("mode is off, all or one"));
        p.setRepeat(mode);
        return done();
    }
    answer(404, error("no such action"));
}
