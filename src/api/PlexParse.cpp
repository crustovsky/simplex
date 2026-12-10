#include "PlexParse.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

std::optional<PlexPin> parsePin(const QByteArray &json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    PlexPin pin;
    pin.id = o["id"].toInteger();
    pin.code = o["code"].toString();
    pin.authToken = o["authToken"].toString();
    pin.expiresIn = o["expiresIn"].toInt();
    if (!pin.id || pin.code.isEmpty())
        return std::nullopt;
    return pin;
}

QList<PlexServer> parseServers(const QByteArray &json)
{
    QList<PlexServer> servers;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array()) {
        const QJsonObject o = v.toObject();
        if (!o["provides"].toString().split(',').contains("server"))
            continue;
        PlexServer s;
        s.name = o["name"].toString();
        s.id = o["clientIdentifier"].toString();
        s.accessToken = o["accessToken"].toString();
        for (const QJsonValue &c : o["connections"].toArray()) {
            const QJsonObject co = c.toObject();
            const QUrl uri(co["uri"].toString());
            // Not in the clear: the server's token goes with every request.
            const bool safe = uri.scheme() == "https" || uri.host().startsWith("127.") || uri.host() == "localhost" || uri.host() == "::1";
            if (!co["relay"].toBool() && uri.isValid() && !uri.host().isEmpty() && safe)
                s.connections.append(uri);
        }
        servers.append(s);
    }
    return servers;
}

QList<MusicLibrary> musicLibraries(const QByteArray &json)
{
    QList<MusicLibrary> out;
    const QJsonObject container = QJsonDocument::fromJson(json).object()["MediaContainer"].toObject();
    for (const QJsonValue &v : container["Directory"].toArray()) {
        const QJsonObject o = v.toObject();
        if (o["type"].toString() == "artist" && !o["key"].toString().isEmpty())
            out.append({o["key"].toString(), o["title"].toString()});
    }
    return out;
}



QUrl authUrl(const QString &clientId, const QString &code, const QString &product)
{
    // Built by hand: QUrlQuery leaves the square brackets unencoded.
    const auto enc = [](const QString &v) { return QString::fromLatin1(QUrl::toPercentEncoding(v)); };
    return QUrl::fromEncoded(QStringLiteral("https://app.plex.tv/auth#?clientID=%1&code=%2&context%5Bdevice%5D%5Bproduct%5D=%3")
                                 .arg(enc(clientId), enc(code), enc(product)).toLatin1(), QUrl::StrictMode);
}
