#pragma once

#include <QQmlNetworkAccessManagerFactory>
#include <QString>
#include <QUrl>

// Network access for QML (cover art): adds the server token as a header, so it never
// appears in an image URL, and keeps a disk cache. QML creates one manager per thread.
class ArtNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    explicit ArtNetworkFactory(const QString &cacheDir) : m_cacheDir(cacheDir) {}
    QNetworkAccessManager *create(QObject *parent) override;

    // Called from the main thread whenever the connection changes.
    static void setServer(const QUrl &url, const QString &token);

private:
    QString m_cacheDir;
};
