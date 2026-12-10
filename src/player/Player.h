#pragma once

#include "Eq.h"

#include <QList>
#include <QObject>
#include <QUrl>

// The audio engine as the rest of the app sees it. Nothing outside MpvPlayer knows
// about mpv, so another engine can replace it.
struct AudioDevice {
    QString name;        // what the engine calls it; "auto" picks the system default
    QString description; // what the user reads
};

class Player : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

    // Sent with every stream request (the server token).
    virtual void setAuthHeader(const QByteArray &name, const QByteArray &value) = 0;
    // Replace the queue and start at urls[index], position seconds in.
    virtual void load(const QList<QUrl> &urls, int index, double position, bool paused) = 0;
    // The queue changed around the playing track, which is now urls[index]. Playback
    // goes on undisturbed.
    virtual void update(const QList<QUrl> &urls, int index) = 0;
    enum Repeat { RepeatOff, RepeatAll, RepeatOne };
    virtual void setRepeat(Repeat repeat) = 0;
    virtual void setPaused(bool paused) = 0;
    virtual void seek(double seconds) = 0;
    virtual void jump(int index) = 0;
    virtual void stop() = 0;
    virtual QList<AudioDevice> devices() const = 0;
    virtual void setDevice(const QString &name) = 0;
    // Headphone correction; an empty one switches it off.
    virtual void setEq(const Eq &eq) = 0;
    // Louder or quieter by this many dB, from now on: loudness leveling for the current track.
    virtual void setGain(double decibels) = 0;

signals:
    void indexChanged(int index);
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void pausedChanged(bool paused);
    void bufferingChanged(bool buffering);
    void finished(); // the last track of the queue ended
    void failed();   // the current track could not be opened or read; playback has stopped
};
