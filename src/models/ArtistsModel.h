#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

// All artists, in the server's order (by sort name), with a text filter.
class ArtistsModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, ThumbRole, AlbumsRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setArtists(const QList<Artist> &artists);
    void setFilter(const QString &text);
    void setDescending(bool descending); // Z to A: the server's order turned round
    bool descending() const { return m_descending; }
    const QList<Artist> &all() const { return m_all; }

private:
    void rebuild();
    QList<Artist> m_all;
    QList<int> m_rows;
    QString m_filter;
    bool m_descending = false;
};
