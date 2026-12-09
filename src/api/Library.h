#pragma once

#include "AlbumsModel.h"
#include "TracksModel.h"

#include <QCache>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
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
    Q_PROPERTY(int sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int discCount READ discCount NOTIFY tracksChanged)

public:
    Library(PlexSession &session, const QString &cacheDir, QObject *parent = nullptr);
    static Library *create(QQmlEngine *, QJSEngine *);

    QAbstractItemModel *albums() { return &m_albums; }
    QAbstractItemModel *tracks() { return &m_tracks; }
    const TracksModel &trackList() const { return m_tracks; }
    int sort() const { return m_albums.sort(); }
    void setSort(int sort);
    QString filter() const { return m_albums.filter(); }
    void setFilter(const QString &text);
    int discCount() const;

    // A GET on the server with the token header. The caller owns the reply.
    QNetworkReply *get(const QString &pathAndQuery);

    Q_INVOKABLE void openAlbum(int albumId);
    // Play the open album from this row of its tracklist.
    Q_INVOKABLE void playTrack(int row) { emit playRequested(m_tracks.tracks(), row, false); }
    Q_INVOKABLE void playAlbum(bool shuffle) { emit playRequested(m_tracks.tracks(), 0, shuffle); }
    // Put the open album, or one of its tracks, after the current track or at the end.
    Q_INVOKABLE void queueAlbum(bool next) { emit queueRequested(m_tracks.tracks(), next); }
    Q_INVOKABLE void queueTrack(int row, bool next) { emit queueRequested(m_tracks.tracks().mid(row, 1), next); }
    // Cover art at a display size, in device pixels. Empty when there is no artwork.
    Q_INVOKABLE QUrl art(const QString &thumb, int pixels) const;

signals:
    void sortChanged();
    void filterChanged();
    void tracksChanged();
    void playRequested(const QList<Track> &tracks, int index, bool shuffle);
    void queueRequested(const QList<Track> &tracks, bool next);

private:
    void connectionChanged();
    QString snapshotPath() const;

    PlexSession &m_session;
    QString m_cacheDir;
    QNetworkAccessManager m_net;
    AlbumsModel m_albums;
    TracksModel m_tracks;
    QByteArray m_albumsJson; // what the model was last built from
    QCache<int, QList<Track>> m_visited{50};
    QPointer<QNetworkReply> m_albumReply;
    int m_openAlbum = 0;
};
