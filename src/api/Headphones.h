#pragma once

#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QNetworkReply;
class QQmlEngine;

// Headphone corrections looked up in AutoEq's published results
// (https://github.com/jaakkopasanen/AutoEq): its index of every measured model is
// fetched once and searched here, and the one ParametricEQ.txt that is picked is
// downloaded. Nothing is bundled. The requests carry nothing but the file asked for.
class Headphones : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(int total READ total NOTIFY stateChanged) // models in the index, 0 until it is here

public:
    struct Entry {
        QString name;   // "Sennheiser HD 600"
        QString source; // who measured it, and on what: "crinacle on GRAS 43AG-7"
        QString path;   // its folder under the results, percent-encoded
    };
    enum Role { NameRole = Qt::UserRole + 1, SourceRole };
    static constexpr int MaxShown = 60;

    // base is the address of AutoEq's results folder; cacheDir keeps fetched copies.
    Headphones(const QUrl &base, const QString &cacheDir, QObject *parent = nullptr);
    static Headphones *create(QQmlEngine *, QJSEngine *);
    static QList<Entry> parseIndex(const QByteArray &markdown);

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_shown.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{NameRole, "name"}, {SourceRole, "source"}}; }

    QString query() const { return m_query; }
    void setQuery(const QString &text);
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    int total() const { return m_all.size(); }

    Q_INVOKABLE void load();        // fetches the index unless it is already here
    Q_INVOKABLE void pick(int row); // downloads that model's correction; picked() follows
    Q_INVOKABLE void cancel();      // drops a request on its way and forgets the last error

signals:
    void queryChanged();
    void stateChanged();
    void picked(const QString &text, const QString &name); // the ParametricEQ.txt, and what to call it

private:
    void filter();
    void setState(bool loading, const QString &error);
    QNetworkReply *get(const QString &path);

    QUrl m_base;
    QNetworkAccessManager m_net;
    QList<Entry> m_all;
    QList<int> m_shown; // places in m_all
    QString m_query;
    bool m_loading = false;
    QString m_error;
    QPointer<QNetworkReply> m_reply;
};
