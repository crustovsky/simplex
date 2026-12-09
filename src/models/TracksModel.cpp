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
    }
    return {};
}

QHash<int, QByteArray> TracksModel::roleNames() const
{
    return {{IdRole, "trackId"}, {TitleRole, "title"}, {ArtistRole, "artist"},
            {DiscRole, "disc"}, {NumberRole, "number"}, {DurationRole, "duration"}};
}

void TracksModel::setTracks(const QList<Track> &tracks)
{
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
}
