#include "SearchModel.h"

int SearchModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_hits.size();
}

QVariant SearchModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_hits.size())
        return {};
    const SearchHit &h = m_hits[index.row()];
    switch (role) {
    case KindRole: return h.kind;
    case SectionRole:
        return h.kind == SearchHit::ArtistHit ? tr("Artists") : h.kind == SearchHit::AlbumHit ? tr("Albums") : tr("Tracks");
    case IdRole:
        return h.kind == SearchHit::ArtistHit ? h.artist.id : h.kind == SearchHit::AlbumHit ? h.album.id : h.track.id;
    case TitleRole:
        return h.kind == SearchHit::ArtistHit ? h.artist.title : h.kind == SearchHit::AlbumHit ? h.album.title : h.track.title;
    case SubtitleRole:
        return h.kind == SearchHit::ArtistHit ? QString()
             : h.kind == SearchHit::AlbumHit ? h.album.artist
             : h.track.artist + " · " + h.track.album;
    case ThumbRole:
        return h.kind == SearchHit::ArtistHit ? h.artist.thumb : h.kind == SearchHit::AlbumHit ? h.album.thumb : h.track.thumb;
    case YearRole:
        return h.kind == SearchHit::AlbumHit ? h.album.year : 0;
    }
    return {};
}

QHash<int, QByteArray> SearchModel::roleNames() const
{
    return {{KindRole, "kind"}, {SectionRole, "section"}, {IdRole, "itemId"}, {TitleRole, "title"},
            {SubtitleRole, "subtitle"}, {ThumbRole, "thumb"}, {YearRole, "year"}};
}

void SearchModel::setHits(const QList<SearchHit> &hits)
{
    beginResetModel();
    m_hits = hits;
    endResetModel();
}
