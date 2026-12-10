#include "ArtistsModel.h"

#include <algorithm>

int ArtistsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ArtistsModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const Artist &a = m_all[m_rows[index.row()]];
    switch (role) {
    case IdRole: return a.id;
    case TitleRole: return a.title;
    case ThumbRole: return a.thumb;
    case AlbumsRole: return a.albums;
    }
    return {};
}

QHash<int, QByteArray> ArtistsModel::roleNames() const
{
    return {{IdRole, "artistId"}, {TitleRole, "title"}, {ThumbRole, "thumb"}, {AlbumsRole, "albums"}};
}

void ArtistsModel::setArtists(const QList<Artist> &artists)
{
    m_all = artists;
    rebuild();
}

void ArtistsModel::setFilter(const QString &text)
{
    if (text == m_filter)
        return;
    m_filter = text;
    rebuild();
}

void ArtistsModel::setDescending(bool descending)
{
    if (descending == m_descending)
        return;
    m_descending = descending;
    rebuild();
}

void ArtistsModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    const QString needle = m_filter.trimmed();
    for (int i = 0; i < m_all.size(); ++i) {
        if (needle.isEmpty() || m_all[i].title.contains(needle, Qt::CaseInsensitive))
            m_rows.append(i);
    }
    if (m_descending)
        std::reverse(m_rows.begin(), m_rows.end());
    endResetModel();
}
