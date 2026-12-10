#include "TracksModel.h"

QString formatDuration(int ms)
{
    const int s = (ms + 500) / 1000;
    return s >= 3600 ? QString::asprintf("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60)
                     : QString::asprintf("%d:%02d", s / 60, s % 60);
}

int TracksModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant TracksModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_tracks.size())
        return {};
    const Track &t = m_tracks[index.row()];
    switch (role) {
    case IdRole: return t.id;
    case TitleRole: return t.title;
    case ArtistRole: return t.artist;
    case DiscRole: return t.disc;
    case NumberRole: return t.index;
    case DurationRole: return formatDuration(t.durationMs);
    case ThumbRole: return t.thumb;
    }
    return {};
}

QHash<int, QByteArray> TracksModel::roleNames() const
{
    return {{IdRole, "trackId"}, {TitleRole, "title"}, {ArtistRole, "artist"},
            {DiscRole, "disc"}, {NumberRole, "number"}, {DurationRole, "duration"}, {ThumbRole, "thumb"}};
}

void TracksModel::setTracks(const QList<Track> &tracks)
{
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
}

void TracksModel::append(const QList<Track> &tracks)
{
    if (tracks.isEmpty())
        return;
    beginInsertRows({}, m_tracks.size(), m_tracks.size() + tracks.size() - 1);
    m_tracks.append(tracks);
    endInsertRows();
}

void TracksModel::remove(int row)
{
    if (row < 0 || row >= m_tracks.size())
        return;
    beginRemoveRows({}, row, row);
    m_tracks.removeAt(row);
    endRemoveRows();
}

void TracksModel::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_tracks.size() || to >= m_tracks.size())
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tracks.move(from, to);
    endMoveRows();
}
