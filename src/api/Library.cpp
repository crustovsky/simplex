#include "Library.h"

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include <cmath>

#include "ArtNetwork.h"
#include "PlexSession.h"

#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QSaveFile>
#include <QSet>
#include <QThreadPool>
#include <QUrlQuery>

static Library *s_instance = nullptr;

Library::Library(PlexSession &session, const QString &cacheDir, QObject *parent)
    : QObject(parent), m_session(session), m_cacheDir(cacheDir)
{
    s_instance = this;
    connect(&session, &PlexSession::stateChanged, this, &Library::connectionChanged);
    connect(&session, &PlexSession::libraryChanged, this, &Library::clear);
    // Show the last known library at once, before any reply (and while still connecting).
    ArtNetworkFactory::setServer(session.serverUrl(), session.serverToken());
    QFile f(snapshotPath());
    if (session.serverUrl().isValid() && f.open(QIODevice::ReadOnly))
        setAllAlbums(f.readAll());
    m_artistAlbums.setSort(AlbumsModel::ByKind);
    m_recentlyAdded.setLimit(20);
    m_recentlyPlayed.setSort(AlbumsModel::AsGiven);
    m_searchTimer.setSingleShot(true);
    m_searchTimer.setInterval(150);
    connect(&m_searchTimer, &QTimer::timeout, this, &Library::search);
}

void Library::setAllAlbums(const QByteArray &json)
{
    m_albumsJson = json;
    const QList<Album> albums = parseAlbums(json);
    m_albums.setAlbums(albums);
    m_recentlyAdded.setAlbums(albums);
    m_albumCount = albums.size();
    emit emptyChanged();
}

Library *Library::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString Library::snapshotPath() const
{
    return m_cacheDir + "/albums.json";
}

void Library::connectionChanged()
{
    if (const QString base = m_session.serverUrl().toString(); base != m_artBase) {
        m_artBase = base;
        emit artBaseChanged();
    }
    if (m_session.state() == PlexSession::SignedOut) {
        clear();
        ArtNetworkFactory::setServer({}, {});
        return;
    }
    if (m_session.state() != PlexSession::Connected)
        return;
    load();
}

void Library::clear()
{
    {
        // Answers still on their way belong to the account, or the library, that just left.
        for (QNetworkReply *reply : m_net.findChildren<QNetworkReply *>())
            reply->abort();
        m_loaded = false;
        setAllAlbums({});
        m_artists.setArtists({});
        m_artistAlbums.setAlbums({});
        m_recentlyPlayed.setAlbums({});
        m_results.setHits({});
        m_playlists.setPlaylists({});
        m_playlistTracks.setTracks({});
        m_tracks.setTracks({});
        m_visited.clear();
        ++*m_cleared;
        QFile::remove(snapshotPath());
        emit tracksChanged();
    }
}

void Library::load()
{
    ArtNetworkFactory::setServer(m_session.serverUrl(), m_session.serverToken());
    // The restored queue asked for its levels before there was a connection: ask now.
    if (m_levels.isEmpty())
        showLevels(std::exchange(m_levelsStream, 0));
    QNetworkReply *reply = get(QString("/library/sections/%1/all?type=9").arg(m_session.libraryKey()));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QByteArray json = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            // Keep showing what we have, and ask again in a while.
            if (reply->error() != QNetworkReply::OperationCanceledError)
                QTimer::singleShot(15000, this, &Library::connectionChanged);
            return;
        }
        if (!std::exchange(m_loaded, true))
            emit emptyChanged();
        if (json == m_albumsJson)
            return;
        setAllAlbums(json);
        QThreadPool::globalInstance()->start([path = snapshotPath(), json, was = m_cleared->load(), cleared = m_cleared] {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QSaveFile f(path);
            // Not after signing out or changing library meanwhile: the file was removed for a reason.
            if (f.open(QIODevice::WriteOnly) && f.write(json) == json.size() && cleared->load() == was)
                f.commit();
        });
    });

    QNetworkReply *artists = get(QString("/library/sections/%1/all?type=8").arg(m_session.libraryKey()));
    connect(artists, &QNetworkReply::finished, this, [this, artists] {
        artists->deleteLater();
        if (artists->error() == QNetworkReply::NoError)
            m_artists.setArtists(parseArtists(artists->readAll()));
    });
    refreshRecentlyPlayed();
    loadPlaylists();
}

void Library::refreshRecentlyPlayed()
{
    if (m_session.state() != PlexSession::Connected)
        return;
    // ">=" is percent-encoded and kept out of arg(), which would read "%3" as a marker.
    QNetworkReply *reply = get("/library/sections/" + m_session.libraryKey()
                               + "/all?type=9&viewCount%3E=1&sort=lastViewedAt:desc"
                                 "&X-Plex-Container-Start=0&X-Plex-Container-Size=20");
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            m_recentlyPlayed.setAlbums(parseAlbums(reply->readAll()));
    });
}

void Library::showArtistOfAlbum(int albumId)
{
    for (const Album &a : m_albums.all()) {
        if (a.id != albumId)
            continue;
        QString thumb;
        for (const Artist &artist : m_artists.all()) {
            if (artist.id == a.artistId)
                thumb = artist.thumb;
        }
        emit artistRequested(a.artistId, a.artist, thumb);
        return;
    }
}

void Library::openArtist(int artistId)
{
    QList<Album> theirs;
    for (const Album &a : m_albums.all()) {
        if (a.artistId == artistId)
            theirs.append(a);
    }
    m_artistAlbums.setAlbums(theirs);
}

void Library::setQuery(const QString &text)
{
    if (text == m_query)
        return;
    m_query = text;
    emit queryChanged();
    m_searchTimer.start();
}

void Library::search()
{
    if (m_searchReply)
        m_searchReply->abort(); // only the latest text matters
    const QString text = m_query.trimmed();
    if (text.isEmpty()) {
        m_results.setHits({});
        return;
    }
    QNetworkReply *reply = get(QString("/hubs/search?query=%1&limit=10&sectionId=%2")
                                   .arg(QString::fromLatin1(QUrl::toPercentEncoding(text)), m_session.libraryKey()));
    m_searchReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            m_results.setHits(parseSearch(reply->readAll()));
    });
}

void Library::playResult(int row)
{
    if (row >= 0 && row < m_results.hits().size() && m_results.hits()[row].kind == SearchHit::TrackHit)
        emit playRequested({m_results.hits()[row].track}, 0, false);
}

QNetworkReply *Library::send(const QByteArray &verb, const QString &pathAndQuery)
{
    QNetworkRequest r(QUrl(m_session.serverUrl().toString(QUrl::StripTrailingSlash) + pathAndQuery));
    r.setRawHeader("Accept", "application/json");
    r.setRawHeader("X-Plex-Token", m_session.serverToken().toUtf8());
    r.setTransferTimeout(20000);
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    return m_net.sendCustomRequest(r, verb);
}

void Library::setSort(int sort)
{
    if (sort == m_albums.sort() || sort < AlbumsModel::Added || sort > AlbumsModel::Title)
        return;
    m_albums.setSort(AlbumsModel::Sort(sort));
    emit sortChanged();
}

void Library::setArtistsDescending(bool descending)
{
    if (descending == m_artists.descending())
        return;
    m_artists.setDescending(descending);
    emit sortChanged();
}

void Library::setSource(int source)
{
    if (source == m_albums.source() || source < AlbumsModel::AnySource || source > AlbumsModel::TidalOnly)
        return;
    m_albums.setSource(AlbumsModel::Source(source));
    emit sortChanged();
}

void Library::setDescending(bool descending)
{
    if (descending == m_albums.descending())
        return;
    m_albums.setDescending(descending);
    emit sortChanged();
}

void Library::setFilter(const QString &text)
{
    if (text == m_albums.filter())
        return;
    m_albums.setFilter(text);
    m_artists.setFilter(text);
    emit filterChanged();
}

QString Library::albumSummary() const
{
    const auto &tracks = m_tracks.tracks();
    if (tracks.isEmpty())
        return {};
    qint64 ms = 0;
    for (const Track &t : tracks)
        ms += t.durationMs;
    const int minutes = int((ms + 30000) / 60000);
    const QString count = tracks.size() == 1 ? tr("1 track") : tr("%1 tracks").arg(tracks.size());
    const QString length = minutes >= 60 ? tr("%1 hr %2 min").arg(minutes / 60).arg(minutes % 60) : tr("%1 min").arg(minutes);
    // Where it comes from is only said when that is not a file of our own.
    return count + " · " + length + (tracks.first().tidal ? QString(" · Tidal") : QString());
}

int Library::discCount() const
{
    QSet<int> discs;
    for (const Track &t : m_tracks.tracks())
        discs.insert(t.disc);
    return discs.size();
}

void Library::openAlbum(int albumId)
{
    if (m_albumReply)
        m_albumReply->abort(); // only the album on screen matters
    m_openAlbum = albumId;
    const QList<Track> *known = m_visited.object(albumId);
    m_tracks.setTracks(known ? *known : QList<Track>());
    emit tracksChanged();

    QNetworkReply *reply = get(QString("/library/metadata/%1/children").arg(albumId));
    m_albumReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, albumId] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return;
        const QList<Track> tracks = parseTracks(reply->readAll());
        m_visited.insert(albumId, new QList<Track>(tracks));
        if (albumId == m_openAlbum) {
            m_tracks.setTracks(tracks);
            emit tracksChanged();
        }
    });
}

QUrl Library::art(const QString &thumb, int pixels) const
{
    if (thumb.isEmpty() || !m_session.serverUrl().isValid())
        return {};
    // A few fixed sizes, so the same cover is not fetched and cached at every pixel size.
    int size = 160;
    while (size < pixels && size < 1280)
        size *= 2;
    return artAt(thumb, size);
}

QUrl Library::artAt(const QString &thumb, int size) const
{
    if (thumb.isEmpty() || !m_session.serverUrl().isValid())
        return {};
    QUrlQuery q;
    q.addQueryItem("width", QString::number(size));
    q.addQueryItem("height", QString::number(size));
    q.addQueryItem("url", QString::fromLatin1(QUrl::toPercentEncoding(thumb)));
    q.addQueryItem("format", "jpeg");
    QUrl url = m_session.serverUrl();
    url.setPath("/photo/:/transcode");
    url.setQuery(q);
    return url;
}

// --- playlists -------------------------------------------------------------------

void Library::fetchTracks(const QList<int> &ids)
{
    if (m_session.state() != PlexSession::Connected)
        return;
    // A hundred to a request keeps the address short.
    for (int from = 0; from < ids.size(); from += 100) {
        QStringList part;
        for (int id : ids.mid(from, 100))
            part.append(QString::number(id));
        QNetworkReply *reply = get("/library/metadata/" + part.join(','));
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError)
                emit tracksFetched(parseTracks(reply->readAll()));
        });
    }
}

void Library::showLevels(int streamId, int attempt)
{
    if (attempt == 0) {
        if (streamId == m_levelsStream)
            return;
        m_levelsStream = streamId;
        ++m_levelsRun; // retries of an earlier request for the same stream end here
        if (!m_levels.isEmpty()) {
            m_levels.clear();
            emit levelsChanged();
        }
    }
    if (streamId == 0 || streamId != m_levelsStream || m_session.state() != PlexSession::Connected)
        return;
    QNetworkReply *reply = get(QString("/library/streams/%1/levels?subsample=240").arg(streamId));
    connect(reply, &QNetworkReply::finished, this, [this, reply, streamId, attempt, run = m_levelsRun] {
        reply->deleteLater();
        if (streamId != m_levelsStream || run != m_levelsRun)
            return;
        const QList<double> decibels = reply->error() == QNetworkReply::NoError ? parseLevels(reply->readAll()) : QList<double>();
        if (decibels.isEmpty()) {
            // Not analysed yet (or the request failed): 3, 6, 12 and 24 seconds later, then no more.
            if (attempt < 4 && reply->error() != QNetworkReply::OperationCanceledError)
                QTimer::singleShot(3000 << attempt, this, [this, streamId, attempt, run] {
                    if (run == m_levelsRun)
                        showLevels(streamId, attempt + 1);
                });
            return;
        }
        // Heights as amplitude relative to the track's own loudest moment: 6 dB less is half
        // the height. (Height in step with the dB made loud tracks a solid block.)
        const double top = *std::max_element(decibels.cbegin(), decibels.cend());
        m_levels.clear();
        for (double v : decibels)
            m_levels.append(std::pow(10.0, (v - top) / 20));
        emit levelsChanged();
    });
}

void Library::loadPlaylists()
{
    QNetworkReply *reply = get("/playlists?playlistType=audio");
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError)
            m_playlists.setPlaylists(parsePlaylists(reply->readAll()));
    });
}

void Library::openPlaylist(int playlistId)
{
    if (playlistId != m_openPlaylist)
        m_playlistTracks.setTracks({});
    m_openPlaylist = playlistId;
    loadPlaylistPart(playlistId, 0, ++m_playlistRun);
}

void Library::closePlaylist(int playlistId)
{
    if (playlistId != m_openPlaylist)
        return; // another one was opened meanwhile
    m_openPlaylist = 0;
    ++m_playlistRun;
    m_playlistTracks.setTracks({});
#ifdef __GLIBC__
    malloc_trim(0); // a long playlist is many small pieces; hand the freed ones back
#endif
}

// A playlist arrives a part at a time, each added to the list as it comes. A playlist of
// the whole library (8600 tracks) read in one answer took 76 MB to parse, and the
// process kept them; in parts the parsing never needs more than one part's worth.
void Library::loadPlaylistPart(int playlistId, int start, int run)
{
    constexpr int Part = 500;
    QNetworkReply *reply = get(QString("/playlists/%1/items?X-Plex-Container-Start=%2&X-Plex-Container-Size=%3")
                                   .arg(playlistId).arg(start).arg(Part));
    connect(reply, &QNetworkReply::finished, this, [this, reply, playlistId, start, run] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || run != m_playlistRun)
            return;
        const QList<Track> tracks = parseTracks(reply->readAll());
        if (start == 0)
            m_playlistTracks.setTracks(tracks);
        else
            m_playlistTracks.append(tracks);
        // A server that ignores the paging sends everything at once, and that is the end too.
        if (tracks.size() == Part)
            loadPlaylistPart(playlistId, start + Part, run);
    });
}

// Send one change. Afterwards the list of playlists is read again (counts and covers
// change), and so are the open playlist's tracks if asked or if the server refused.
void Library::change(const QByteArray &verb, const QString &path, bool reloadTracks)
{
    QNetworkReply *reply = send(verb, path);
    connect(reply, &QNetworkReply::finished, this, [this, reply, reloadTracks] {
        reply->deleteLater();
        if (m_session.state() != PlexSession::Connected)
            return;
        loadPlaylists();
        if ((reloadTracks || reply->error() != QNetworkReply::NoError) && m_openPlaylist)
            openPlaylist(m_openPlaylist);
    });
}

// How Plex names library items in a playlist request.
QString Library::itemsUri(const QString &ids) const
{
    const QString uri = QString("server://%1/com.plexapp.plugins.library/library/metadata/%2")
                            .arg(m_session.serverId(), ids);
    return QString::fromLatin1(QUrl::toPercentEncoding(uri));
}

void Library::createPlaylist(const QString &title)
{
    if (title.trimmed().isEmpty())
        return;
    change("POST", "/playlists?type=audio&smart=0&title=" + QString::fromLatin1(QUrl::toPercentEncoding(title.trimmed()))
                       + "&uri=" + itemsUri({}));
}

void Library::renamePlaylist(int playlistId, const QString &title)
{
    if (!title.trimmed().isEmpty())
        change("PUT", QString("/playlists/%1?title=").arg(playlistId) + QString::fromLatin1(QUrl::toPercentEncoding(title.trimmed())));
}

void Library::deletePlaylist(int playlistId)
{
    if (playlistId == m_openPlaylist) {
        m_openPlaylist = 0;
        ++m_playlistRun; // parts still on their way belong to nothing now
        m_playlistTracks.setTracks({});
    }
    m_playlists.remove(playlistId); // gone from the list at once, not when the server answers
    change("DELETE", QString("/playlists/%1").arg(playlistId));
}

void Library::addAlbumToPlaylist(int playlistId)
{
    if (m_openAlbum)
        change("PUT", QString("/playlists/%1/items?uri=").arg(playlistId) + itemsUri(QString::number(m_openAlbum)),
               playlistId == m_openPlaylist);
}

void Library::addTrackToPlaylist(int playlistId, int row)
{
    if (row >= 0 && row < m_tracks.tracks().size())
        change("PUT", QString("/playlists/%1/items?uri=").arg(playlistId) + itemsUri(QString::number(m_tracks.tracks()[row].id)),
               playlistId == m_openPlaylist);
}

void Library::removeFromPlaylist(int row)
{
    if (row < 0 || row >= m_playlistTracks.tracks().size())
        return;
    const int item = m_playlistTracks.tracks()[row].itemId;
    m_playlistTracks.remove(row);
    change("DELETE", QString("/playlists/%1/items/%2").arg(m_openPlaylist).arg(item));
}

void Library::movePlaylistItem(int from, int to)
{
    const auto &tracks = m_playlistTracks.tracks();
    if (from == to || from < 0 || to < 0 || from >= tracks.size() || to >= tracks.size())
        return;
    m_movedItem = tracks[from].itemId;
    m_playlistTracks.move(from, to);
}

void Library::commitPlaylistMove()
{
    const auto &tracks = m_playlistTracks.tracks();
    const int item = std::exchange(m_movedItem, 0);
    for (int row = 0; item && row < tracks.size(); ++row) {
        if (tracks[row].itemId != item)
            continue;
        // The server wants the entry it now follows; none means the top.
        QString path = QString("/playlists/%1/items/%2/move").arg(m_openPlaylist).arg(item);
        if (row > 0)
            path += QString("?after=%1").arg(tracks[row - 1].itemId);
        change("PUT", path);
        return;
    }
}
