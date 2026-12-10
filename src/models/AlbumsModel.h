#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

// All albums, held once, with a sorted and filtered view on top. The whole list is
// small (about 1000 rows), so sorting and filtering run locally and at once.
class AlbumsModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, ArtistRole, YearRole, ThumbRole, KindRole, TidalRole };
    // AsGiven keeps the server's order. ByKind is the artist page: albums, EPs, singles,
    // live, compilations, each newest first.
    enum Sort { Added, Year, Artist, Title, AsGiven, ByKind };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setAlbums(const QList<Album> &albums);
    void setSort(Sort sort); // in the order that suits it: newest first by date and year, A to Z by name
    void setDescending(bool descending);
    bool descending() const { return m_descending; }
    void setFilter(const QString &text);
    enum Source { AnySource, LocalOnly, TidalOnly };
    void setSource(Source source); // only albums from there
    Source source() const { return m_source; }
    void setLimit(int rows); // 0 shows everything
    const QList<Album> &all() const { return m_all; }
    Sort sort() const { return m_sort; }
    QString filter() const { return m_filter; }
    const Album &at(int row) const { return m_all[m_rows[row]]; }

private:
    void rebuild();

    QList<Album> m_all;
    QList<int> m_rows; // indexes into m_all, in view order
    Sort m_sort = Added;
    bool m_descending = true;
    Source m_source = AnySource;
    QString m_filter;
    int m_limit = 0;
};
