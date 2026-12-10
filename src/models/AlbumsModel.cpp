#include "AlbumsModel.h"

#include <QCollator>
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
    case KindRole: return int(a.kind);
    case TidalRole: return a.tidal;
    }
    return {};
}

QHash<int, QByteArray> AlbumsModel::roleNames() const
{
    return {{IdRole, "albumId"}, {TitleRole, "title"}, {ArtistRole, "artist"}, {YearRole, "year"}, {ThumbRole, "thumb"},
            {KindRole, "kind"}, {TidalRole, "tidal"}};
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
    m_descending = sort == Added || sort == Year || sort == ByKind;
    rebuild();
}

void AlbumsModel::setDescending(bool descending)
{
    if (m_descending == descending)
        return;
    m_descending = descending;
    rebuild();
}

void AlbumsModel::setFilter(const QString &text)
{
    if (m_filter == text)
        return;
    m_filter = text;
    rebuild();
}

void AlbumsModel::setSource(Source source)
{
    if (m_source == source)
        return;
    m_source = source;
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
        if (m_source != AnySource && a.tidal != (m_source == TidalOnly))
            continue;
        if (needle.isEmpty() || a.title.contains(needle, Qt::CaseInsensitive)
            || a.artist.contains(needle, Qt::CaseInsensitive))
            m_rows.append(i);
    }
    // Names in the order of the user's language, capitals aside. In the "C" locale (a bare
    // container, LANG unset) this still ignores case, where localeAwareCompare goes by bytes.
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    const auto text = [&collator](const QString &x, const QString &y) { return collator.compare(x, y); };
    // The direction turns the key round; ties are settled the same way either way.
    const auto ordered = [this](int c) { return m_descending ? c > 0 : c < 0; };
    const auto number = [](qint64 x, qint64 y) { return x < y ? -1 : x > y ? 1 : 0; };
    std::stable_sort(m_rows.begin(), m_rows.end(), [&](int x, int y) {
        const Album &a = m_all[x], &b = m_all[y];
        switch (m_sort) {
        case Added: return ordered(number(a.addedAt, b.addedAt));
        case ByKind:
            if (a.kind != b.kind)
                return a.kind < b.kind;
            [[fallthrough]];
        case Year:
            if ((a.year == 0) != (b.year == 0))
                return b.year == 0; // without a year: last, whichever way
            if (const int c = number(a.year, b.year))
                return ordered(c);
            return text(a.artist, b.artist) < 0;
        case Artist:
            if (const int c = text(a.artist, b.artist))
                return ordered(c);
            return a.year != b.year ? a.year < b.year : text(a.title, b.title) < 0;
        case Title: return ordered(text(a.title, b.title));
        case AsGiven: break;
        }
        return false;
    });
    if (m_limit > 0 && m_rows.size() > m_limit)
        m_rows.resize(m_limit);
    endResetModel();
}
