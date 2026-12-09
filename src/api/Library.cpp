#include "Library.h"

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
    // Show the last known library at once, before any reply (and while still connecting).
    ArtNetworkFactory::setServer(session.serverUrl(), session.serverToken());
    QFile f(snapshotPath());
    if (session.serverUrl().isValid() && f.open(QIODevice::ReadOnly))
        setAllAlbums(f.readAll());
    m_artistAlbums.setSort(AlbumsModel::Year);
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
    if (m_session.state() == PlexSession::SignedOut) {
        setAllAlbums({});
        m_artists.setArtists({});
        m_artistAlbums.setAlbums({});
        m_recentlyPlayed.setAlbums({});
        m_results.setHits({});
        m_tracks.setTracks({});
        m_visited.clear();
        QFile::remove(snapshotPath());
        ArtNetworkFactory::setServer({}, {});
        emit tracksChanged();
        return;
    }
    if (m_session.state() != PlexSession::Connected)
        return;
    ArtNetworkFactory::setServer(m_session.serverUrl(), m_session.serverToken());
    QNetworkReply *reply = get(QString("/library/sections/%1/all?type=9").arg(m_session.libraryKey()));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QByteArray json = reply->readAll();
        if (reply->error() != QNetworkReply::NoError || json == m_albumsJson)
            return; // keep showing what we have
        setAllAlbums(json);
        QThreadPool::globalInstance()->start([path = snapshotPath(), json] {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QSaveFile f(path);
            if (f.open(QIODevice::WriteOnly) && f.write(json) == json.size())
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

QNetworkReply *Library::get(const QString &pathAndQuery)
{
    QNetworkRequest r(QUrl(m_session.serverUrl().toString(QUrl::StripTrailingSlash) + pathAndQuery));
    r.setRawHeader("Accept", "application/json");
    r.setRawHeader("X-Plex-Token", m_session.serverToken().toUtf8());
    r.setTransferTimeout(20000);
    return m_net.get(r);
}

void Library::setSort(int sort)
{
    if (sort == m_albums.sort() || sort < AlbumsModel::Added || sort > AlbumsModel::Title)
        return;
    m_albums.setSort(AlbumsModel::Sort(sort));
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
