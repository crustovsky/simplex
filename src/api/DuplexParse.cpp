#include "DuplexParse.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

// ratingKeys arrive as strings in items and as numbers in containers.
static int number(const QJsonValue &v)
{
    return v.isString() ? v.toString().toInt() : v.toInt();
}

static QJsonArray metadata(const QByteArray &json)
{
    return QJsonDocument::fromJson(json).object()["MediaContainer"].toObject()["Metadata"].toArray();
}

QList<Album> parseAlbums(const QByteArray &json)
{
    QList<Album> albums;
    const QJsonArray items = metadata(json);
    albums.reserve(items.size());
    for (const QJsonValue &v : items) {
        const QJsonObject o = v.toObject();
        Album a;
        a.id = number(o["ratingKey"]);
        a.title = o["title"].toString();
        a.artist = o["parentTitle"].toString();
        a.artistId = number(o["parentRatingKey"]);
        a.year = o["year"].toInt();
        a.addedAt = o["addedAt"].toInteger();
        a.thumb = o["thumb"].toString();
        if (a.id)
            albums.append(a);
    }
    return albums;
}

QList<Track> parseTracks(const QByteArray &json)
{
    QList<Track> tracks;
    for (const QJsonValue &v : metadata(json)) {
        const QJsonObject o = v.toObject();
        Track t;
        t.id = number(o["ratingKey"]);
        t.title = o["title"].toString();
        t.artist = o["originalTitle"].toString(o["grandparentTitle"].toString());
        t.album = o["parentTitle"].toString();
        t.albumId = number(o["parentRatingKey"]);
        t.disc = o["parentIndex"].toInt(1);
        t.index = o["index"].toInt();
        t.durationMs = o["duration"].toInt();
        t.thumb = o["thumb"].toString();
        t.partKey = o["Media"].toArray().first().toObject()["Part"].toArray().first().toObject()["key"].toString();
        if (t.id)
            tracks.append(t);
    }
    return tracks;
}

QByteArray tracksToJson(const QList<Track> &tracks, int index, double position)
{
    QJsonArray items;
    for (const Track &t : tracks) {
        items.append(QJsonObject{{"id", t.id}, {"title", t.title}, {"artist", t.artist}, {"album", t.album},
                                 {"albumId", t.albumId}, {"disc", t.disc}, {"index", t.index},
                                 {"durationMs", t.durationMs}, {"partKey", t.partKey}, {"thumb", t.thumb}});
    }
    return QJsonDocument(QJsonObject{{"index", index}, {"position", position}, {"tracks", items}}).toJson(QJsonDocument::Compact);
}

QList<Track> tracksFromJson(const QByteArray &json, int *index, double *position)
{
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    QList<Track> tracks;
    for (const QJsonValue &v : root["tracks"].toArray()) {
        const QJsonObject o = v.toObject();
        tracks.append({o["id"].toInt(), o["title"].toString(), o["artist"].toString(), o["album"].toString(),
                       o["albumId"].toInt(), o["disc"].toInt(1), o["index"].toInt(), o["durationMs"].toInt(),
                       o["partKey"].toString(), o["thumb"].toString()});
    }
    *index = root["index"].toInt();
    *position = root["position"].toDouble();
    if (*index < 0 || *index >= tracks.size())
        tracks.clear();
    return tracks;
}
