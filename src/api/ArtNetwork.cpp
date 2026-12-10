#include "ArtNetwork.h"

#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkRequest>

namespace {
QMutex s_mutex;
QString s_host;
int s_port = -1;
QByteArray s_token;

class ArtManager : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &original, QIODevice *data) override
    {
        QNetworkRequest r(original);
        {
            QMutexLocker lock(&s_mutex);
            // Only our server gets the token.
            if (!s_token.isEmpty() && r.url().host() == s_host && r.url().port() == s_port)
                r.setRawHeader("X-Plex-Token", s_token);
        }
        // Art URLs carry a timestamp and a size, so a cached copy is never stale.
        r.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
        return QNetworkAccessManager::createRequest(op, r, data);
    }
};
}

void ArtNetworkFactory::setServer(const QUrl &url, const QString &token)
{
    QMutexLocker lock(&s_mutex);
    s_host = url.host();
    s_port = url.port();
    s_token = token.toUtf8();
}

QNetworkAccessManager *ArtNetworkFactory::create(QObject *parent)
{
    auto *manager = new ArtManager(parent);
    auto *cache = new QNetworkDiskCache(manager);
    cache->setCacheDirectory(m_cacheDir);
    cache->setMaximumCacheSize(256ll * 1024 * 1024);
    manager->setCache(cache);
    return manager;
}
