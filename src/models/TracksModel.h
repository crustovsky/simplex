#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

class TracksModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, ArtistRole, DiscRole, NumberRole, DurationRole, ThumbRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setTracks(const QList<Track> &tracks);
    void append(const QList<Track> &tracks);
    void remove(int row);
    void move(int from, int to); // to is the row it ends up at
    const QList<Track> &tracks() const { return m_tracks; }

private:
    QList<Track> m_tracks;
};

// 261986 ms -> "4:21"
QString formatDuration(int ms);
