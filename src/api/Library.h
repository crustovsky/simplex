#pragma once

#include "AlbumsModel.h"
#include "PlaylistsModel.h"
#include "ArtistsModel.h"
#include "SearchModel.h"
#include "TracksModel.h"

#include <QCache>
#include <atomic>
#include <memory>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class PlexSession;
class QJSEngine;
class QNetworkReply;
class QQmlEngine;

// What the library views show: all albums, and the tracks of the open album.
// Paints from what is already known (a snapshot on disk, a small cache of visited
// albums) and refreshes from the server in the background.
class Library : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QAbstractItemModel *albums READ albums CONSTANT)
    Q_PROPERTY(QAbstractItemModel *tracks READ tracks CONSTANT)
    Q_PROPERTY(QAbstractItemModel *artists READ artists CONSTANT)
    Q_PROPERTY(QAbstractItemModel *artistAlbums READ artistAlbums CONSTANT)
    Q_PROPERTY(QAbstractItemModel *recentlyAdded READ recentlyAdded CONSTANT)
    Q_PROPERTY(QAbstractItemModel *recentlyPlayed READ recentlyPlayed CONSTANT)
    Q_PROPERTY(QAbstractItemModel *results READ results CONSTANT)
    Q_PROPERTY(QAbstractItemModel *playlists READ playlists CONSTANT)
    Q_PROPERTY(QAbstractItemModel *playlistTracks READ playlistTracks CONSTANT)
    // True once the server has answered and the library holds no albums at all.
    Q_PROPERTY(bool empty READ empty NOTIFY emptyChanged)
    // The playing track's loudness along its length, each value from 0 to 1, for the seek
    // bar. Empty when the server has none (yet).
    Q_PROPERTY(QList<qreal> levels READ levels NOTIFY levelsChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString artBase READ artBase NOTIFY artBaseChanged)
    Q_PROPERTY(int sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(bool descending READ descending WRITE setDescending NOTIFY sortChanged)
    Q_PROPERTY(bool artistsDescending READ artistsDescending WRITE setArtistsDescending NOTIFY sortChanged)
    Q_PROPERTY(int source READ source WRITE setSource NOTIFY sortChanged) // albums: 0 all, 1 local, 2 Tidal
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int discCount READ discCount NOTIFY tracksChanged)
    // The open album in a line: "12 tracks · 52 min".
    Q_PROPERTY(QString albumSummary READ albumSummary NOTIFY tracksChanged)

public:
    Library(PlexSession &session, const QString &cacheDir, QObject *parent = nullptr);
    static Library *create(QQmlEngine *, QJSEngine *);

    QAbstractItemModel *albums() { return &m_albums; }
    QAbstractItemModel *tracks() { return &m_tracks; }
    QAbstractItemModel *artists() { return &m_artists; }
    QAbstractItemModel *artistAlbums() { return &m_artistAlbums; }
    QAbstractItemModel *recentlyAdded() { return &m_recentlyAdded; }
    QAbstractItemModel *recentlyPlayed() { return &m_recentlyPlayed; }
    QAbstractItemModel *results() { return &m_results; }
    QAbstractItemModel *playlists() { return &m_playlists; }
    QAbstractItemModel *playlistTracks() { return &m_playlistTracks; }
    // Ask the server for these tracks as they are now; tracksFetched follows.
    void fetchTracks(const QList<int> &ids);
    QList<qreal> levels() const { return m_levels; }
    // Fetch the levels of this audio stream (0 for none). The server works them out when
    // first asked, so an empty answer is asked again a few times.
    void showLevels(int streamId, int attempt = 0);
    bool empty() const { return m_loaded && m_albumCount == 0; }
    QString query() const { return m_query; }
    void setQuery(const QString &text); // searches after a short pause in typing
    int sort() const { return m_albums.sort(); }
    void setSort(int sort);
    bool descending() const { return m_albums.descending(); }
    void setDescending(bool descending);
    bool artistsDescending() const { return m_artists.descending(); }
    void setArtistsDescending(bool descending);
    int source() const { return m_albums.source(); }
    void setSource(int source);
    QString filter() const { return m_albums.filter(); }
    void setFilter(const QString &text);
    int discCount() const;
    QString albumSummary() const;

    // A request to the server with the token header. The caller owns the reply.
    QNetworkReply *get(const QString &pathAndQuery) { return send("GET", pathAndQuery); }
    QNetworkReply *send(const QByteArray &verb, const QString &pathAndQuery);

    Q_INVOKABLE void openAlbum(int albumId);
    Q_INVOKABLE void showArtistOfAlbum(int albumId); // artistRequested follows, if the album is known
    Q_INVOKABLE void openArtist(int artistId); // fills artistAlbums, from what is already loaded
    Q_INVOKABLE void playResult(int row);       // a track among the search results
    void refreshRecentlyPlayed();

    // Playlists live on the server. Edits show at once and are then sent; if the
    // server refuses one, the list is read again.
    Q_INVOKABLE void openPlaylist(int playlistId);
    Q_INVOKABLE void closePlaylist(int playlistId); // its page is gone: let go of its tracks
    Q_INVOKABLE void createPlaylist(const QString &title);
    Q_INVOKABLE void renamePlaylist(int playlistId, const QString &title);
    Q_INVOKABLE void deletePlaylist(int playlistId);
    Q_INVOKABLE void addAlbumToPlaylist(int playlistId);          // the open album
    Q_INVOKABLE void addTrackToPlaylist(int playlistId, int row); // a track of the open album
    Q_INVOKABLE void removeFromPlaylist(int row);                 // of the open playlist
    // Moves a row on screen while it is dragged; the server is told once, on release.
    Q_INVOKABLE void movePlaylistItem(int from, int to);
    Q_INVOKABLE void commitPlaylistMove();
    Q_INVOKABLE void playPlaylist(int row, bool shuffle) { emit playRequested(m_playlistTracks.tracks(), row, shuffle); }
    // Play the open album from this row of its tracklist.
    Q_INVOKABLE void playTrack(int row) { emit playRequested(m_tracks.tracks(), row, false); }
    Q_INVOKABLE void playAlbum(bool shuffle) { emit playRequested(m_tracks.tracks(), 0, shuffle); }
    // Put the open album, or one of its tracks, after the current track or at the end.
    Q_INVOKABLE void queueAlbum(bool next) { emit queueRequested(m_tracks.tracks(), next); }
    Q_INVOKABLE void queueTrack(int row, bool next) { emit queueRequested(m_tracks.tracks().mid(row, 1), next); }
    // Cover art at a display size, in device pixels. Empty when there is no artwork.
    Q_INVOKABLE QUrl art(const QString &thumb, int pixels) const;
    // The server address covers are fetched from. A binding that calls art() reads this
    // too, so that it is worked out again when the connection moves to another address.
    QString artBase() const { return m_artBase; }

signals:
    void levelsChanged();
    void artistRequested(int artistId, const QString &name, const QString &thumb);
    void tracksFetched(const QList<Track> &tracks); // the answer to fetchTracks, a part at a time
    void emptyChanged();
    void sortChanged();
    void filterChanged();
    void tracksChanged();
    void queryChanged();
    void artBaseChanged();
    void playRequested(const QList<Track> &tracks, int index, bool shuffle);
    void queueRequested(const QList<Track> &tracks, bool next);

private:
    void connectionChanged();
    void clear(); // forget what is shown: signed out, or another library chosen
    void load();
    QUrl artAt(const QString &thumb, int size) const;
    void setAllAlbums(const QByteArray &json);
    void search();
    void loadPlaylists();
    void change(const QByteArray &verb, const QString &path, bool reloadTracks = false);
    QString itemsUri(const QString &ids) const;
    QString snapshotPath() const;

    PlexSession &m_session;
    QString m_cacheDir;
    QNetworkAccessManager m_net;
    AlbumsModel m_albums;
    TracksModel m_tracks;
    ArtistsModel m_artists;
    AlbumsModel m_artistAlbums;
    AlbumsModel m_recentlyAdded;
    AlbumsModel m_recentlyPlayed;
    SearchModel m_results;
    PlaylistsModel m_playlists;
    TracksModel m_playlistTracks;
    int m_openPlaylist = 0;
    int m_playlistRun = 0; // counts the loads, so that parts of an earlier one are dropped
    void loadPlaylistPart(int playlistId, int start, int run);
    int m_levelsStream = 0; // whose levels are shown or being asked for
    int m_levelsRun = 0;    // counts the requests, so that only the latest one retries
    QList<qreal> m_levels;
    bool m_loaded = false; // the album list has come from the server
    int m_albumCount = 0;
    int m_movedItem = 0; // the playlist entry being dragged
    QString m_query;
    QTimer m_searchTimer;
    QPointer<QNetworkReply> m_searchReply;
    QByteArray m_albumsJson; // what the model was last built from
    QCache<int, QList<Track>> m_visited{50};
    QPointer<QNetworkReply> m_albumReply;
    int m_openAlbum = 0;
    QString m_artBase;
    std::shared_ptr<std::atomic<int>> m_cleared = std::make_shared<std::atomic<int>>(0); // counts clear()
};
