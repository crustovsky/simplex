#include "AlbumsModel.h"

#include <algorithm>

int AlbumsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant AlbumsModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const Album &a = at(index.row());
    switch (role) {
    case IdRole: return a.id;
    case TitleRole: return a.title;
    case ArtistRole: return a.artist;
    case YearRole: return a.year;
    case ThumbRole: return a.thumb;
    }
    return {};
}

QHash<int, QByteArray> AlbumsModel::roleNames() const
{
    return {{IdRole, "albumId"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {YearRole, "year"}, {ThumbRole, "thumb"}};
}

void AlbumsModel::setAlbums(const QList<Album> &albums)
{
    m_all = albums;
    rebuild();
}

void AlbumsModel::setSort(Sort sort)
{
    if (m_sort == sort)
        return;
    m_sort = sort;
    rebuild();
}

void AlbumsModel::setFilter(const QString &text)
{
    if (m_filter == text)
        return;
    m_filter = text;
    rebuild();
}

void AlbumsModel::setLimit(int rows)
{
    m_limit = rows;
    rebuild();
}

void AlbumsModel::rebuild()
{
    beginResetModel();
    m_rows.clear();
    const QString needle = m_filter.trimmed();
    for (int i = 0; i < m_all.size(); ++i) {
        const Album &a = m_all[i];
        if (needle.isEmpty() || a.title.contains(needle, Qt::CaseInsensitive)
            || a.artist.contains(needle, Qt::CaseInsensitive))
            m_rows.append(i);
    }
    const auto text = [](const QString &x, const QString &y) { return x.localeAwareCompare(y); };
    std::stable_sort(m_rows.begin(), m_rows.end(), [&](int x, int y) {
        const Album &a = m_all[x], &b = m_all[y];
        switch (m_sort) {
        case Added: return a.addedAt > b.addedAt; // newest first
        case Year: return a.year != b.year ? a.year > b.year : text(a.artist, b.artist) < 0;
        case Artist: {
            const int c = text(a.artist, b.artist);
            return c ? c < 0 : (a.year != b.year ? a.year < b.year : text(a.title, b.title) < 0);
        }
        case Title: return text(a.title, b.title) < 0;
        case AsGiven: break;
        }
        return false;
    });
    if (m_limit > 0 && m_rows.size() > m_limit)
        m_rows.resize(m_limit);
    endResetModel();
}
