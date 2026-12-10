#include "QueueModel.h"

#include <QHash>

#include "TracksModel.h"

int QueueModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant QueueModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_tracks.size())
        return {};
    const Track &t = m_tracks[index.row()];
    switch (role) {
    case IdRole: return t.id;
    case TitleRole: return t.title;
    case ArtistRole: return t.artist;
    case DurationRole: return formatDuration(t.durationMs);
    case ThumbRole: return t.thumb;
    case CurrentRole: return index.row() == m_current;
    }
    return {};
}

QHash<int, QByteArray> QueueModel::roleNames() const
{
    return {{IdRole, "trackId"}, {TitleRole, "title"}, {ArtistRole, "artist"},
            {DurationRole, "duration"}, {ThumbRole, "thumb"}, {CurrentRole, "current"}};
}

void QueueModel::reset(const QList<Track> &tracks, int current)
{
    beginResetModel();
    m_tracks = tracks;
    m_current = tracks.isEmpty() ? -1 : current;
    endResetModel();
}

void QueueModel::setCurrent(int row)
{
    if (row == m_current || row < 0 || row >= m_tracks.size())
        return;
    const int old = m_current;
    m_current = row;
    for (int r : {old, row}) {
        if (r >= 0)
            emit dataChanged(index(r), index(r), {CurrentRole});
    }
}

void QueueModel::insert(int row, const QList<Track> &tracks)
{
    if (tracks.isEmpty() || row < 0 || row > m_tracks.size())
        return;
    beginInsertRows({}, row, row + tracks.size() - 1);
    for (int i = 0; i < tracks.size(); ++i)
        m_tracks.insert(row + i, tracks[i]);
    if (m_current >= row)
        m_current += tracks.size();
    endInsertRows();
}

void QueueModel::remove(int row)
{
    if (row < 0 || row >= m_tracks.size() || row == m_current)
        return;
    beginRemoveRows({}, row, row);
    m_tracks.removeAt(row);
    if (m_current > row)
        --m_current;
    endRemoveRows();
}

void QueueModel::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_tracks.size() || to >= m_tracks.size())
        return;
    // Qt names the destination as "the row it is placed before".
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tracks.move(from, to);
    if (m_current == from)
        m_current = to;
    else if (from < m_current && to >= m_current)
        --m_current;
    else if (from > m_current && to <= m_current)
        ++m_current;
    endMoveRows();
}

void QueueModel::refresh(const QList<Track> &fresh)
{
    QHash<int, const Track *> byId;
    for (const Track &t : fresh)
        byId.insert(t.id, &t);
    for (Track &t : m_tracks) {
        if (const Track *now = byId.value(t.id)) {
            t.loved = now->loved;
            t.hasGain = now->hasGain;
            t.gain = now->gain;
            t.peak = now->peak;
            t.streamId = now->streamId;
            t.format = now->format;
        }
    }
}

void QueueModel::setLoved(int trackId, bool loved)
{
    for (Track &t : m_tracks) {
        if (t.id == trackId)
            t.loved = loved;
    }
}
