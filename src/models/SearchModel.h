#pragma once

#include "DuplexParse.h"

#include <QAbstractListModel>

// Search results as one list with a section per kind.
class SearchModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { KindRole = Qt::UserRole + 1, SectionRole, IdRole, TitleRole, SubtitleRole, ThumbRole, YearRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setHits(const QList<SearchHit> &hits);
    const QList<SearchHit> &hits() const { return m_hits; }

private:
    QList<SearchHit> m_hits;
};
