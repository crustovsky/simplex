#include "RemotePlayer.h"

#include <QJsonDocument>
#include <QNetworkReply>

RemotePlayer::RemotePlayer(std::function<QByteArray()> state, QObject *parent)
    : Player(parent), m_state(std::move(state))
{
    m_retry.setSingleShot(true);
    m_retry.setInterval(5000);
    connect(&m_retry, &QTimer::timeout, this, &RemotePlayer::follow);
}

void RemotePlayer::connectTo(const QString &host, const QString &token)
{
    disconnectFromPlayer();
    m_base = "http://" + (host.contains(':') ? host : host + ":32600");
    m_token = token.toUtf8();
    m_first = true;
    m_revision = -1;
    m_last = {};
    follow();
}

void RemotePlayer::disconnectFromPlayer()
{
    m_base.clear();
    m_retry.stop();
    if (m_events)
        m_events->abort();
    setConnected(false);
}

void RemotePlayer::setConnected(bool connected)
{
    if (std::exchange(m_connected, connected) != connected)
        emit connectedChanged();
}

QNetworkReply *RemotePlayer::send(const QByteArray &verb, const QString &pathAndQuery, const QByteArray &body)
{
    QNetworkRequest request{QUrl(m_base + pathAndQuery)};
    if (!m_token.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + m_token);
    if (!body.isEmpty())
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    return m_net.sendCustomRequest(request, verb, body);
}

void RemotePlayer::post(const QString &pathAndQuery)
{
    if (m_base.isEmpty() || m_adopting)
        return;
    QNetworkReply *reply = send("POST", pathAndQuery);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

// The status as it changes, for as long as the connection holds; then again after a while.
void RemotePlayer::follow()
{
    if (m_base.isEmpty())
        return;
    QNetworkReply *reply = send("GET", "/events");
    m_events = reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        while (reply->canReadLine()) {
            const QByteArray line = reply->readLine().trimmed();
            if (line.startsWith("data: ") && reply == m_events)
                heard(QJsonDocument::fromJson(line.mid(6)).object());
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (m_base.isEmpty() || (m_events && m_events != reply))
            return;
        setConnected(false);
        m_retry.start();
    });
}

void RemotePlayer::heard(const QJsonObject &status)
{
    setConnected(true);
    const int revision = status["revision"].toInt();
    if (m_first) {
        // Just connected. A daemon with a queue keeps it and we take it over; an idle one gets ours.
        m_first = false;
        if (status["length"].toInt() > 0) {
            fetchState();
        } else {
            m_revision = revision;
            sendState("?paused=1");
        }
        return;
    }
    if (m_sending > 0)
        return; // what it says is about to be replaced by what we sent
    if (revision != m_revision) {
        fetchState(); // another remote control changed the queue
        return;
    }
    const QString state = status["state"].toString();
    const bool paused = state != "playing" && state != "buffering";
    if (status["index"] != m_last["index"] && status["index"].toInt() >= 0)
        emit indexChanged(status["index"].toInt());
    if (status["duration"] != m_last["duration"])
        emit durationChanged(status["duration"].toDouble());
    emit positionChanged(status["position"].toDouble());
    if (paused != (m_last["state"].toString() != "playing" && m_last["state"].toString() != "buffering") || m_last.isEmpty())
        emit pausedChanged(paused);
    if (state != m_last["state"].toString()) {
        emit bufferingChanged(state == "buffering");
        if (state == "failed")
            emit failed();
    }
    m_last = status;
}

void RemotePlayer::fetchState()
{
    QNetworkReply *reply = send("GET", "/state");
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError || m_base.isEmpty())
            return;
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        m_revision = o["revision"].toInt();
        m_last = {};
        m_adopting = true;
        emit adopt(QJsonDocument(o["state"].toObject()).toJson(QJsonDocument::Compact), o["paused"].toBool());
        m_adopting = false;
    });
}

void RemotePlayer::sendState(const QString &query)
{
    if (m_base.isEmpty() || m_adopting)
        return;
    ++m_sending;
    QNetworkReply *reply = send("POST", "/state" + query, m_state());
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        --m_sending;
        if (reply->error() == QNetworkReply::NoError)
            m_revision = QJsonDocument::fromJson(reply->readAll()).object()["revision"].toInt();
        m_last = {};
    });
}

void RemotePlayer::load(const QList<QUrl> &, int, double, bool paused)
{
    sendState(paused ? "?paused=1" : "?paused=0");
}

void RemotePlayer::update(const QList<QUrl> &, int)
{
    sendState("?keep=1");
}

void RemotePlayer::setRepeat(Repeat repeat)
{
    static const char *modes[] = {"off", "all", "one"};
    post(QString("/repeat?mode=") + modes[repeat]);
}

void RemotePlayer::setPaused(bool paused) { post(paused ? "/pause" : "/resume"); }
void RemotePlayer::seek(double seconds) { post("/seek?position=" + QString::number(seconds, 'f', 2)); }
void RemotePlayer::jump(int index) { post("/jump?index=" + QString::number(index)); }
void RemotePlayer::stop() { post("/stop"); }

PlayerSwitch::PlayerSwitch(Player &local, Player &remote, QObject *parent)
    : Player(parent), m_local(local), m_remote(remote), m_active(&local)
{
    // Only the one in use is heard.
    for (Player *p : {&local, &remote}) {
        const auto mine = [this, p] { return m_active == p; };
        connect(p, &Player::indexChanged, this, [=, this](int i) { if (mine()) emit indexChanged(i); });
        connect(p, &Player::positionChanged, this, [=, this](double s) { if (mine()) emit positionChanged(s); });
        connect(p, &Player::durationChanged, this, [=, this](double s) { if (mine()) emit durationChanged(s); });
        connect(p, &Player::pausedChanged, this, [=, this](bool b) { if (mine()) emit pausedChanged(b); });
        connect(p, &Player::bufferingChanged, this, [=, this](bool b) { if (mine()) emit bufferingChanged(b); });
        connect(p, &Player::finished, this, [=, this] { if (mine()) emit finished(); });
        connect(p, &Player::failed, this, [=, this] { if (mine()) emit failed(); });
    }
}

void PlayerSwitch::useRemote(bool remote)
{
    if (remote == this->remote())
        return;
    if (remote)
        m_local.stop(); // the sound moves away from here
    m_active = remote ? &m_remote : &m_local;
}
