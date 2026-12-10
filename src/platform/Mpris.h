#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QNetworkAccessManager>
#include <QStringList>
#include <QVariantMap>
#include <functional>

class Playback;
class QNetworkReply;

// MPRIS2 on the session bus: what media keys, bars and playerctl talk to.
// Two adaptors on one object, as the specification lays it out.

class MprisRoot : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes CONSTANT)
    Q_PROPERTY(bool CanRaise READ yes CONSTANT)
    Q_PROPERTY(bool HasTrackList READ no CONSTANT)
    Q_PROPERTY(QString Identity READ identity CONSTANT)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry CONSTANT)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none CONSTANT)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none CONSTANT)
public:
    explicit MprisRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    bool yes() const { return true; }
    bool no() const { return false; }
    QString identity() const { return "Simplex"; }
    QString desktopEntry() const { return "simplex-player"; }
    QStringList none() const { return {}; }
public slots:
    void Raise() { emit raiseRequested(); }
    void Quit() { emit quitRequested(); }
signals:
    void raiseRequested();
    void quitRequested();
};

class MprisPlayer : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double Rate READ one WRITE ignore)
    Q_PROPERTY(double MinimumRate READ one CONSTANT)
    Q_PROPERTY(double MaximumRate READ one CONSTANT)
    Q_PROPERTY(double Volume READ one WRITE ignore)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ active)
    Q_PROPERTY(bool CanPlay READ active)
    Q_PROPERTY(bool CanPause READ active)
    Q_PROPERTY(bool CanSeek READ active)
    Q_PROPERTY(bool CanControl READ yes CONSTANT)
public:
    MprisPlayer(Playback &playback, QObject *parent);

    QString playbackStatus() const;
    QVariantMap metadata() const;
    qlonglong position() const;
    double one() const { return 1.0; }
    void ignore(double) {}
    bool canGoNext() const;
    bool active() const;
    bool yes() const { return true; }

    void setArtFile(const QString &path); // a local copy of the cover, or empty

public slots:
    void Next();
    void Previous();
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong offset);
    void SetPosition(const QDBusObjectPath &track, qlonglong position);
    void OpenUri(const QString &) {}
signals:
    void Seeked(qlonglong position);

private:
    void announce(const QStringList &properties);
    Playback &m_playback;
    QString m_artFile;
};

// Registers the service and keeps a local copy of the current cover for other programs:
// they get a file path, never a server address with a token.
class Mpris : public QObject
{
    Q_OBJECT
public:
    // fetch starts a GET on the server for a path; name is the bus name suffix.
    Mpris(Playback &playback, const QString &artDir, std::function<QNetworkReply *(const QString &)> fetch,
          const QString &name = "simplex", QObject *parent = nullptr);
    ~Mpris() override;
signals:
    void raiseRequested();
    void quitRequested();

private:
    void updateArt();
    Playback &m_playback;
    QString m_artDir;
    std::function<QNetworkReply *(const QString &)> m_fetch;
    QString m_service;
    MprisPlayer *m_player;
    QString m_thumb;
};
