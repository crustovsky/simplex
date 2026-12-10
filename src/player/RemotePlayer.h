#pragma once

#include "Player.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>
#include <functional>

class QNetworkReply;

// A headless player (simplexd) on another machine, as a Player: what Playback asks of
// it goes over HTTP, and what the daemon reports comes back as the Player's signals.
// The daemon owns the queue, so other remote controls may change it; then the whole
// state is fetched and handed over through adopt().
class RemotePlayer : public Player
{
    Q_OBJECT
public:
    // state: the queue as Playback saves it, to send when it changes here.
    explicit RemotePlayer(std::function<QByteArray()> state, QObject *parent = nullptr);

    void connectTo(const QString &host, const QString &token); // "name" or "name:port"
    void disconnectFromPlayer();
    bool connected() const { return m_connected; }

    void setAuthHeader(const QByteArray &, const QByteArray &) override {}
    void load(const QList<QUrl> &urls, int index, double position, bool paused) override;
    void update(const QList<QUrl> &urls, int index) override;
    void setRepeat(Repeat repeat) override;
    void setPaused(bool paused) override;
    void seek(double seconds) override;
    void jump(int index) override;
    void stop() override;
    QList<AudioDevice> devices() const override { return {}; }
    void setDevice(const QString &) override {}
    void setEq(const Eq &) override {}
    void setGain(double) override {}

signals:
    void connectedChanged();
    // The daemon's queue is not ours any more: take this one (as Playback::saved gives it).
    // While it is emitted, what Playback asks in answer is not sent back.
    void adopt(const QByteArray &saved, bool paused);

private:
    QNetworkReply *send(const QByteArray &verb, const QString &pathAndQuery, const QByteArray &body = {});
    void post(const QString &pathAndQuery);
    void sendState(const QString &query);
    void follow();
    void fetchState();
    void heard(const QJsonObject &status);
    void setConnected(bool connected);

    std::function<QByteArray()> m_state;
    QNetworkAccessManager m_net;
    QString m_base;
    QByteArray m_token;
    QPointer<QNetworkReply> m_events;
    QTimer m_retry;
    bool m_connected = false;
    bool m_adopting = false;
    bool m_first = true;   // nothing heard from the daemon yet
    int m_sending = 0;     // states of ours on their way: the daemon's revision is about to change
    int m_revision = -1;
    QJsonObject m_last;
};

// Two players behind one: Playback keeps talking to the same Player while the sound
// moves between this machine and a remote one. Devices, correction and gain always
// belong to the local one.
class PlayerSwitch : public Player
{
    Q_OBJECT
public:
    PlayerSwitch(Player &local, Player &remote, QObject *parent = nullptr);
    void useRemote(bool remote);
    bool remote() const { return m_active == &m_remote; }

    void setAuthHeader(const QByteArray &name, const QByteArray &value) override { m_local.setAuthHeader(name, value); }
    void load(const QList<QUrl> &urls, int index, double position, bool paused) override { m_active->load(urls, index, position, paused); }
    void update(const QList<QUrl> &urls, int index) override { m_active->update(urls, index); }
    void setRepeat(Repeat repeat) override { m_local.setRepeat(repeat); if (remote()) m_remote.setRepeat(repeat); }
    void setPaused(bool paused) override { m_active->setPaused(paused); }
    void seek(double seconds) override { m_active->seek(seconds); }
    void jump(int index) override { m_active->jump(index); }
    void stop() override { m_active->stop(); }
    QList<AudioDevice> devices() const override { return m_local.devices(); }
    void setDevice(const QString &name) override { m_local.setDevice(name); }
    void setEq(const Eq &eq) override { m_local.setEq(eq); }
    void setGain(double decibels) override { m_local.setGain(decibels); }

private:
    Player &m_local, &m_remote;
    Player *m_active;
};
