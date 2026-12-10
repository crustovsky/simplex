#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

class PlaylistsModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, TitleRole, CountRole, ThumbRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_playlists.size(); }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (index.row() < 0 || index.row() >= m_playlists.size())
            return {};
        const Playlist &p = m_playlists[index.row()];
        switch (role) {
        case IdRole: return p.id;
        case TitleRole: return p.title;
        case CountRole: return p.count;
        case ThumbRole: return p.thumb;
        }
        return {};
    }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{IdRole, "playlistId"}, {TitleRole, "title"}, {CountRole, "count"}, {ThumbRole, "thumb"}};
    }
    void remove(int playlistId)
    {
        for (int row = 0; row < m_playlists.size(); ++row) {
            if (m_playlists[row].id != playlistId)
                continue;
            beginRemoveRows({}, row, row);
            m_playlists.removeAt(row);
            endRemoveRows();
            return;
        }
    }
    void setPlaylists(const QList<Playlist> &playlists)
    {
        beginResetModel();
        m_playlists = playlists;
        endResetModel();
    }

private:
    QList<Playlist> m_playlists;
};
