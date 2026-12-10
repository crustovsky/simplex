#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

// The play queue as a list: every track, with the current one marked.
class QueueModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, ArtistRole, DurationRole, ThumbRole, CurrentRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<Track> &tracks() const { return m_tracks; }
    int current() const { return m_current; }
    const Track &currentTrack() const { return m_tracks[m_current]; }

    void reset(const QList<Track> &tracks, int current);
    void setCurrent(int row);
    void setLoved(bool loved) { m_tracks[m_current].loved = loved; } // the current track
    // Take what the server says now about tracks in the queue (matched by id): the heart,
    // the gain, the stream and the format. Nothing a row shows, and not the file itself.
    void refresh(const QList<Track> &fresh);
    void insert(int row, const QList<Track> &tracks); // current follows its track
    void remove(int row);                              // not the current one
    void move(int from, int to);                       // to is the row it ends up at

private:
    QList<Track> m_tracks;
    int m_current = -1;
};
