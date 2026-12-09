#pragma once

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
};

QList<Album> parseAlbums(const QByteArray &json);
QList<Track> parseTracks(const QByteArray &json);

// The play queue as it is saved between runs.
QByteArray tracksToJson(const QList<Track> &tracks, int index, double position);
QList<Track> tracksFromJson(const QByteArray &json, int *index, double *position);
