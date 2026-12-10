#include "Headphones.h"

#include "Eq.h"

#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QQmlEngine>
#include <algorithm>

static Headphones *s_instance = nullptr;

Headphones::Headphones(const QUrl &base, const QString &cacheDir, QObject *parent)
    : QAbstractListModel(parent), m_base(base)
{
    s_instance = this;
    // The index is about 850 kB. Kept on disk, it is only asked for again when it changed.
    auto *cache = new QNetworkDiskCache(this);
    cache->setCacheDirectory(cacheDir);
    cache->setMaximumCacheSize(8 * 1024 * 1024);
    m_net.setCache(cache);
}

Headphones *Headphones::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

// Lines of the index look like this:
//   - [Sennheiser HD 600](./oratory1990/over-ear/Sennheiser%20HD%20600) by oratory1990
//   - [Sennheiser HD 600](./crinacle/GRAS%2043AG-7%20over-ear/Sennheiser%20HD%20600) by crinacle on GRAS 43AG-7
QList<Headphones::Entry> Headphones::parseIndex(const QByteArray &markdown)
{
    QList<Entry> entries;
    for (const QByteArray &raw : markdown.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (!line.startsWith("- ["))
            continue;
        const int nameEnd = line.indexOf("](");
        const int by = line.lastIndexOf(") by ");
        if (nameEnd < 0 || by < nameEnd)
            continue;
        QString path = line.mid(nameEnd + 2, by - nameEnd - 2);
        if (path.startsWith("./"))
            path.remove(0, 2);
        // Only what lies under the results folder, whatever the index says.
        const QString plain = QUrl::fromPercentEncoding(path.toUtf8()); // "%2e%2e" is ".." as well
        if (path.isEmpty() || path.startsWith('/') || plain.contains("..") || plain.contains("://") || plain.contains('\\'))
            continue;
        entries.append({line.mid(3, nameEnd - 3), line.mid(by + 5), path});
    }
    return entries;
}

QVariant Headphones::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_shown.size())
        return {};
    const Entry &e = m_all[m_shown[index.row()]];
    return role == NameRole ? e.name : role == SourceRole ? e.source : QVariant();
}

void Headphones::setState(bool loading, const QString &error)
{
    m_loading = loading;
    m_error = error;
    emit stateChanged();
}

QNetworkReply *Headphones::get(const QString &path)
{
    QNetworkRequest r(QUrl(m_base.toString() + path));
    r.setTransferTimeout(20000);
    if (m_reply)
        m_reply->abort();
    m_reply = m_net.get(r);
    return m_reply;
}

void Headphones::load()
{
    if (!m_all.isEmpty() || m_loading)
        return;
    setState(true, {});
    QNetworkReply *reply = get("INDEX.md");
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            // A request that ran into its time limit ends as "cancelled" too.
            setState(false, tr("Could not fetch the list of headphones: %1").arg(reply->errorString()));
            return;
        }
        m_all = parseIndex(reply->readAll());
        // A model measured by several people: the sources AutoEq itself recommends come
        // first (oratory1990, then crinacle), the rest stay in the index's order.
        const auto rank = [](const Entry &e) { return e.source.startsWith("oratory1990") ? 0 : e.source.startsWith("crinacle") ? 1 : 2; };
        for (auto from = m_all.begin(); from != m_all.end();) {
            auto to = std::find_if(from, m_all.end(), [from](const Entry &e) { return e.name != from->name; });
            std::stable_sort(from, to, [rank](const Entry &a, const Entry &b) { return rank(a) < rank(b); });
            from = to;
        }
        setState(false, m_all.isEmpty() ? tr("The list of headphones could not be read.") : QString());
        filter();
    });
}

// Leaving the page: whatever is on its way is dropped, and nothing gets picked.
void Headphones::cancel()
{
    if (QNetworkReply *reply = m_reply) {
        m_reply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_loading || !m_error.isEmpty())
        setState(false, {});
}

void Headphones::setQuery(const QString &text)
{
    if (!m_loading && !m_error.isEmpty())
        setState(false, {}); // an old failure says nothing about a new search
    if (text == m_query)
        return;
    m_query = text;
    emit queryChanged();
    filter();
}

// Every word typed must be in the name or the source. Nothing typed shows nothing:
// the whole list is 8850 lines long.
void Headphones::filter()
{
    const QStringList words = m_query.split(' ', Qt::SkipEmptyParts);
    QList<int> shown;
    for (int i = 0; !words.isEmpty() && i < m_all.size() && shown.size() < MaxShown; ++i) {
        const Entry &e = m_all[i];
        bool all = true;
        for (const QString &w : words)
            all &= e.name.contains(w, Qt::CaseInsensitive) || e.source.contains(w, Qt::CaseInsensitive);
        if (all)
            shown.append(i);
    }
    beginResetModel();
    m_shown = shown;
    endResetModel();
}

void Headphones::pick(int row)
{
    if (row < 0 || row >= m_shown.size() || m_loading)
        return;
    const Entry e = m_all[m_shown[row]];
    // The file sits in the model's folder under the folder's own name.
    const QString file = e.path + '/' + e.path.section('/', -1) + "%20ParametricEQ.txt";
    setState(true, {});
    QNetworkReply *reply = get(file);
    connect(reply, &QNetworkReply::finished, this, [this, reply, e] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setState(false, tr("Could not fetch the correction for %1: %2").arg(e.name, reply->errorString()));
            return;
        }
        const QString text = QString::fromUtf8(reply->read(64 * 1024));
        if (parseParametricEq(text).isEmpty()) {
            setState(false, tr("The correction for %1 holds no filters.").arg(e.name));
            return;
        }
        setState(false, {});
        emit picked(text, e.name + " (" + e.source + ")");
    });
}
