#include "DuplexParse.h"

#include <cmath>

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

static Album album(const QJsonObject &o)
{
    Album a;
    a.id = number(o["ratingKey"]);
    a.title = o["title"].toString();
    a.artist = o["parentTitle"].toString();
    a.artistId = number(o["parentRatingKey"]);
    a.year = o["year"].toInt();
    a.addedAt = o["addedAt"].toInteger();
    a.thumb = o["thumb"].toString();
    a.tidal = o["duplexSource"].toString() == "tidal";
    // Live and compilation say more than the format does: a live EP goes with the live ones.
    const auto tagged = [&o](const char *key, const char *tag) {
        for (const QJsonValue &v : o[key].toArray()) {
            if (v.toObject()["tag"].toString().compare(QLatin1String(tag), Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    };
    a.kind = tagged("Subformat", "Live") ? Album::Live : tagged("Subformat", "Compilation") ? Album::Compilations
           : tagged("Format", "EP") ? Album::Eps : tagged("Format", "Single") ? Album::Singles : Album::Albums;
    return a;
}

static Track track(const QJsonObject &o)
{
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
    t.itemId = o["playlistItemID"].toInt();
    t.loved = o["userRating"].toDouble() >= 10;
    t.tidal = o["duplexSource"].toString() == "tidal";
    const QJsonObject media = o["Media"].toArray().first().toObject();
    const QJsonObject part = media["Part"].toArray().first().toObject();
    t.partKey = part["key"].toString();
    // Lossless files are described by sample rate and bit depth, the rest by bitrate.
    const QJsonObject stream = part["Stream"].toArray().first().toObject();
    t.streamId = number(stream["id"]);
    // Duplex sends these as text ("-7.26"), a Plex server as numbers.
    const auto real = [&stream](const char *key) { return stream[key].toVariant().toDouble(); };
    const bool ofAlbum = stream.contains("albumGain");
    t.hasGain = ofAlbum || stream.contains("gain");
    t.gain = real(ofAlbum ? "albumGain" : "gain");
    t.peak = real(ofAlbum && stream.contains("albumPeak") ? "albumPeak" : "peak");
    const QString codec = media["audioCodec"].toString().toUpper();
    if (!codec.isEmpty()) {
        const int rate = stream["samplingRate"].toInt(), depth = stream["bitDepth"].toInt();
        if (rate > 0 && depth > 0)
            t.format = QString("%1 %2/%3").arg(codec, QString::number(rate / 1000.0, 'g', 4)).arg(depth);
        else if (media["bitrate"].toInt() > 0)
            t.format = QString("%1 %2").arg(codec).arg(media["bitrate"].toInt());
        else
            t.format = codec;
    }
    return t;
}

static Artist artist(const QJsonObject &o)
{
    return {number(o["ratingKey"]), o["title"].toString(), o["thumb"].toString(), o["childCount"].toInt()};
}

QList<Album> parseAlbums(const QByteArray &json)
{
    QList<Album> albums;
    const QJsonArray items = metadata(json);
    albums.reserve(items.size());
    for (const QJsonValue &v : items) {
        const Album a = album(v.toObject());
        if (a.id)
            albums.append(a);
    }
    return albums;
}

QList<Track> parseTracks(const QByteArray &json)
{
    QList<Track> tracks;
    for (const QJsonValue &v : metadata(json)) {
        const Track t = track(v.toObject());
        if (t.id)
            tracks.append(t);
    }
    return tracks;
}

QList<Artist> parseArtists(const QByteArray &json)
{
    QList<Artist> artists;
    for (const QJsonValue &v : metadata(json)) {
        const Artist a = artist(v.toObject());
        if (a.id)
            artists.append(a);
    }
    return artists;
}

QList<Playlist> parsePlaylists(const QByteArray &json)
{
    QList<Playlist> playlists;
    for (const QJsonValue &v : metadata(json)) {
        const QJsonObject o = v.toObject();
        const Playlist p{number(o["ratingKey"]), o["title"].toString(), o["leafCount"].toInt(), o["composite"].toString()};
        if (p.id)
            playlists.append(p);
    }
    return playlists;
}

QList<SearchHit> parseSearch(const QByteArray &json)
{
    QList<SearchHit> artists, albums, tracks;
    const QJsonArray hubs = QJsonDocument::fromJson(json).object()["MediaContainer"].toObject()["Hub"].toArray();
    for (const QJsonValue &h : hubs) {
        const QString type = h.toObject()["type"].toString();
        for (const QJsonValue &v : h.toObject()["Metadata"].toArray()) {
            SearchHit hit;
            if (type == "artist") {
                hit.kind = SearchHit::ArtistHit;
                hit.artist = artist(v.toObject());
                artists.append(hit);
            } else if (type == "album") {
                hit.kind = SearchHit::AlbumHit;
                hit.album = album(v.toObject());
                albums.append(hit);
            } else if (type == "track") {
                hit.kind = SearchHit::TrackHit;
                hit.track = track(v.toObject());
                tracks.append(hit);
            }
        }
    }
    return artists + albums + tracks;
}

double levelingGain(const Track &track)
{
    if (!track.hasGain)
        return 0;
    const double headroom = track.peak > 0 ? -20 * std::log10(track.peak) : 100;
    return qBound(-30.0, std::min(track.gain, headroom), 30.0);
}

QList<double> parseLevels(const QByteArray &json)
{
    QList<double> levels;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).object()["MediaContainer"].toObject()["Level"].toArray())
        levels.append(v.toObject()["v"].toDouble(-100));
    return levels;
}

QByteArray tracksToJson(const QList<Track> &tracks, int index, double position, const QJsonObject &extra)
{
    QJsonArray items;
    for (const Track &t : tracks) {
        items.append(QJsonObject{{"id", t.id}, {"title", t.title}, {"artist", t.artist}, {"album", t.album},
                                 {"albumId", t.albumId}, {"disc", t.disc}, {"index", t.index},
                                 {"durationMs", t.durationMs}, {"partKey", t.partKey}, {"thumb", t.thumb},
                                 {"format", t.format}, {"streamId", t.streamId},
                                 {"loved", t.loved}, {"hasGain", t.hasGain}, {"gain", t.gain}, {"peak", t.peak}});
    }
    QJsonObject root = extra;
    root["index"] = index;
    root["position"] = position;
    root["tracks"] = items;
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QList<Track> tracksFromJson(const QByteArray &json, int *index, double *position, QJsonObject *extra)
{
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    QList<Track> tracks;
    for (const QJsonValue &v : root["tracks"].toArray()) {
        const QJsonObject o = v.toObject();
        tracks.append({o["id"].toInt(), o["title"].toString(), o["artist"].toString(), o["album"].toString(),
                       o["albumId"].toInt(), o["disc"].toInt(1), o["index"].toInt(), o["durationMs"].toInt(),
                       o["partKey"].toString(), o["thumb"].toString(), 0, o["format"].toString(),
                       o["streamId"].toInt(), o["loved"].toBool(), o["hasGain"].toBool(), o["gain"].toDouble(), o["peak"].toDouble()});
    }
    if (extra)
        *extra = root;
    *index = root["index"].toInt();
    *position = root["position"].toDouble();
    if (*index < 0 || *index >= tracks.size())
        tracks.clear();
    return tracks;
}
