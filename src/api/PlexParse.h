#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>
#include <optional>

// Plain structs and pure parsing for plex.tv and server replies. No I/O here.

struct PlexPin {
    qint64 id = 0;
    QString code;
    QString authToken; // empty until the user has signed in
    int expiresIn = 0; // seconds
};

struct PlexServer {
    QString name;
    QString id; // machine identifier
    QString accessToken;
    QList<QUrl> connections; // relay connections are left out
};

std::optional<PlexPin> parsePin(const QByteArray &json);

// Resources that provide "server", in the order plex.tv lists them.
QList<PlexServer> parseServers(const QByteArray &json);

// Title of the first music library in a /library/sections reply, empty if none.
// The music libraries of a server (sections of type artist), in its order.
struct MusicLibrary { QString key, title; };
QList<MusicLibrary> musicLibraries(const QByteArray &json);
QString musicLibraryTitle(const QByteArray &json);
// Its section key ("1" on Duplex), empty if none.
QString musicLibraryKey(const QByteArray &json);

// The page the user signs in on for a given PIN.
QUrl authUrl(const QString &clientId, const QString &code, const QString &product);
