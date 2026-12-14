#pragma once

#include <QJsonObject>
#include <QByteArray>
#include <QList>
#include <QString>

// Library items as plain structs, parsed from Duplex's Plex-shaped JSON. No I/O here.

struct Album {
    int id = 0;
    QString title;
    QString artist;
    int artistId = 0;
    int year = 0; // 0 when the files carry no date
    qint64 addedAt = 0;
    QString thumb; // server path, empty when there is no artwork
    // What sort of release, for the artist page: from Plex's Format (Album, EP, Single)
    // and Subformat (Live, Compilation ..) tags. Without any it counts as an album.
    enum Kind { Albums, Eps, Singles, Live, Compilations };
    Kind kind = Albums;
    bool tidal = false; // Duplex's own "duplexSource": from Tidal, not a local file
};

struct Track {
    int id = 0;
    QString title;
    QString artist;
    QString album;
    int albumId = 0;
    int disc = 1;
    int index = 0;
    int durationMs = 0;
    QString partKey; // server path of the audio file
    QString thumb;
    int itemId = 0; // its entry in a playlist, when it was read from one
    QString format; // "FLAC 44.1/16" or "MP3 276", for display; empty when unknown
    int streamId = 0; // its audio stream, which the server keeps loudness levels for
    bool loved = false; // rated at the top (10): the heart
    // ReplayGain as the server has it: the album's values when it knows them, so that an
    // album keeps its quiet tracks quiet, else the track's own. Peak is linear, 1 is full
    // scale, 0 when unknown.
    bool hasGain = false;
    double gain = 0; // dB
    double peak = 0;
    bool tidal = false; // from Tidal (Duplex's "duplexSource"); not kept with the queue
};

struct Playlist {
    int id = 0;
    QString title;
    int count = 0;
    QString thumb; // empty for an empty playlist
};

struct Artist {
    int id = 0;
    QString title;
    QString thumb;
    int albums = 0;
};

// One search result: an artist, an album or a track.
struct SearchHit {
    enum Kind { ArtistHit, AlbumHit, TrackHit };
    Kind kind = ArtistHit;
    Artist artist;
    Album album;
    Track track;
};

QList<Artist> parseArtists(const QByteArray &json);
QList<Playlist> parsePlaylists(const QByteArray &json);
QList<SearchHit> parseSearch(const QByteArray &json); // artists, then albums, then tracks
QList<Album> parseAlbums(const QByteArray &json);
QList<Track> parseTracks(const QByteArray &json);
// The loudness of a track along its length, in dB (0 is full scale), as /library/streams/<id>/levels
// gives it. Empty while the server has not analysed the track yet.
QList<double> parseLevels(const QByteArray &json);
// What loudness leveling adds to this track, in dB: its gain, held back so far that its
// loudest sample does not clip. 0 for a track without a measured gain.
double levelingGain(const Track &track);

// The play queue as it is saved between runs.
// extra holds whatever else the caller keeps with the queue; it comes back from tracksFromJson.
QByteArray tracksToJson(const QList<Track> &tracks, int index, double position, const QJsonObject &extra = {});
QList<Track> tracksFromJson(const QByteArray &json, int *index, double *position, QJsonObject *extra = nullptr);
