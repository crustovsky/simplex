#include "PlexSession.h"

#include <QHostAddress>

#include "Settings.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QQmlEngine>
#include <QNetworkReply>
#include <QUuid>

namespace {
const char Product[] = "Simplex";
const int PollMs = 2000;
const int PollMaxMs = 30000;
const int ProbeTimeoutMs = 6000;
PlexSession *s_instance = nullptr;
}

PlexSession::PlexSession(Settings &settings, const QString &plexTv, QObject *parent)
    : QObject(parent), m_settings(settings), m_plexTv(plexTv)
{
    s_instance = this;
    if (m_settings.get("clientId").isEmpty()) {
        m_settings.set("clientId", QUuid::createUuid().toString(QUuid::WithoutBraces));
        m_settings.save();
    }
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &PlexSession::pollPin);
}

PlexSession *PlexSession::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QStringList PlexSession::serverNames() const
{
    QStringList names;
    for (const PlexServer &s : m_servers)
        names.append(s.name);
    return names;
}

QString PlexSession::serverName() const { return m_settings.get("serverName"); }
QUrl PlexSession::serverUrl() const { return QUrl(m_settings.get("serverUrl")); }
QString PlexSession::serverToken() const { return m_settings.get("serverToken"); }
QString PlexSession::serverId() const { return m_settings.get("serverId"); }
QString PlexSession::libraryKey() const { return m_settings.get("libraryKey"); }

QVariantList PlexSession::libraries() const
{
    QVariantList out;
    for (const MusicLibrary &l : m_libraries)
        out.append(QVariantMap{{"key", l.key}, {"title", l.title}});
    return out;
}

void PlexSession::pickLibrary(const QString &key)
{
    for (const MusicLibrary &l : m_libraries) {
        if (l.key != key || key == libraryKey())
            continue;
        m_settings.set("libraryKey", key);
        m_settings.save();
        m_libraryTitle = l.title;
        emit libraryChanged();          // what is shown belongs to the other library
        emit stateChanged();            // and the new one is loaded as after connecting
        return;
    }
}

QNetworkRequest PlexSession::request(const QUrl &url, const QString &token) const
{
    QNetworkRequest r(url);
    r.setRawHeader("Accept", "application/json");
    r.setRawHeader("X-Plex-Product", Product);
    r.setRawHeader("X-Plex-Version", QCoreApplication::applicationVersion().toUtf8());
    r.setRawHeader("X-Plex-Platform", QSysInfo::kernelType().toUtf8());
    r.setRawHeader("X-Plex-Client-Identifier", m_settings.get("clientId").toUtf8());
    if (!token.isEmpty())
        r.setRawHeader("X-Plex-Token", token.toUtf8());
    // The token goes to the host it belongs to and nowhere a redirect points.
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    r.setTransferTimeout(15000); // a connection that never answers must end in an error
    return r;
}

void PlexSession::setState(State state, const QString &error)
{
    if (m_error != error) {
        m_error = error;
        emit errorChanged();
    }
    if (m_state != state) {
        m_state = state;
        emit stateChanged();
    }
}

void PlexSession::abortAll()
{
    m_pollTimer.stop();
    const auto pending = m_pending;
    m_pending.clear();
    for (QNetworkReply *reply : pending) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

// --- launch ----------------------------------------------------------------------

void PlexSession::start()
{
    if (serverUrl().isValid() && !serverToken().isEmpty()) {
        // Try the remembered connection alone first; fall back to discovery.
        PlexServer remembered{serverName(), m_settings.get("serverId"), serverToken(), {serverUrl()}};
        m_rediscover = !m_settings.get("accountToken").isEmpty();
        connectTo(remembered);
    } else if (!m_settings.get("accountToken").isEmpty()) {
        discover();
    }
}

void PlexSession::retry()
{
    if (!m_settings.get("accountToken").isEmpty())
        discover();
    else if (!m_last.connections.isEmpty())
        connectTo(m_last); // a manual entry that did not connect
    else
        start();
}

// --- sign-in ---------------------------------------------------------------------

void PlexSession::signIn()
{
    abortAll();
    setState(WaitingForSignIn);
    QNetworkRequest r = request(QUrl(m_plexTv + "/pins?strong=true"));
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    QNetworkReply *reply = m_net.post(r, QByteArray());
    m_pending.append(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        m_pending.removeOne(reply);
        reply->deleteLater();
        const auto pin = parsePin(reply->readAll());
        if (reply->error() != QNetworkReply::NoError || !pin) {
            setState(SignedOut, tr("Could not reach plex.tv: %1").arg(reply->errorString()));
            return;
        }
        m_pin = *pin;
        m_pinDeadline = QDateTime::currentMSecsSinceEpoch() + qint64(m_pin.expiresIn) * 1000;
        m_authUrl = ::authUrl(m_settings.get("clientId"), m_pin.code, Product);
        emit authUrlChanged();
        emit openBrowser(m_authUrl);
        m_pollTimer.start(PollMs);
    });
}

void PlexSession::pollPin()
{
    if (QDateTime::currentMSecsSinceEpoch() > m_pinDeadline) {
        setState(SignedOut, tr("Sign-in timed out. Try again."));
        return;
    }
    QNetworkReply *reply = m_net.get(request(QUrl(m_plexTv + "/pins/" + QString::number(m_pin.id))));
    m_pending.append(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        m_pending.removeOne(reply);
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 404) { // the PIN is gone
            setState(SignedOut, tr("Sign-in timed out. Try again."));
            return;
        }
        const auto pin = parsePin(reply->readAll());
        if (reply->error() != QNetworkReply::NoError || !pin) {
            // plex.tv is unhappy or rate-limiting: slow down, keep trying until the PIN expires.
            m_pollTimer.start(qMin(m_pollTimer.interval() * 2, PollMaxMs));
            return;
        }
        if (pin->authToken.isEmpty()) {
            m_pollTimer.start(PollMs);
            return;
        }
        m_settings.set("accountToken", pin->authToken);
        m_settings.save();
        discover();
    });
}

void PlexSession::cancel()
{
    // Back on the sign-in screen means signed out: nothing may sign in by itself later.
    signOut();
}

// --- discovery -------------------------------------------------------------------

void PlexSession::discover()
{
    abortAll();
    setState(Connecting);
    // No includeRelay: a relay would tunnel to Duplex's ghost PMS, which has no library.
    QNetworkReply *reply = m_net.get(request(QUrl(m_plexTv + "/resources?includeHttps=1"),
                                             m_settings.get("accountToken")));
    m_pending.append(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        m_pending.removeOne(reply);
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401) {
            signOut(tr("Plex no longer accepts this sign-in. Sign in again."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            setState(Unreachable, tr("Could not reach plex.tv: %1").arg(reply->errorString()));
            return;
        }
        m_servers = parseServers(reply->readAll());
        emit serversChanged();
        if (m_servers.isEmpty()) {
            setState(Unreachable, tr("No servers found on this Plex account."));
            return;
        }
        const QString remembered = m_settings.get("serverId");
        for (const PlexServer &s : m_servers) {
            if (m_servers.size() == 1 || s.id == remembered) {
                connectTo(s);
                return;
            }
        }
        setState(ChoosingServer);
    });
}

void PlexSession::pickServer(int index)
{
    if (index >= 0 && index < m_servers.size())
        connectTo(m_servers.at(index));
}

void PlexSession::connectManually(const QString &url, const QString &token)
{
    // An address without a scheme means https: the token must not travel in the clear.
    const QString text = url.trimmed();
    const QUrl u(text.contains("://") ? text : "https://" + text);
    if (!u.isValid() || u.host().isEmpty() || token.trimmed().isEmpty()) {
        setState(SignedOut, tr("Enter both a server address and a token."));
        return;
    }
    if (u.scheme() != "https" && u.host() != "localhost" && !QHostAddress(u.host()).isLoopback()) {
        setState(SignedOut, tr("The address must start with https://, or the token would be sent unencrypted."));
        return;
    }
    m_rediscover = false;
    connectTo({u.host(), {}, token.trimmed(), {u}});
}

// --- picking a connection --------------------------------------------------------

void PlexSession::connectTo(const PlexServer &server)
{
    abortAll();
    m_last = server;
    m_probeErrors.clear();
    setState(Connecting);
    if (server.connections.isEmpty()) {
        setState(Unreachable, tr("plex.tv lists no address for %1.").arg(server.name));
        return;
    }
    // /library/sections, not /identity: Duplex's ghost PMS answers /identity with the
    // same machine identifier and without a token, but it has no music library.
    for (const QUrl &base : server.connections) {
        QUrl url = base;
        url.setPath("/library/sections");
        QNetworkRequest r = request(url, server.accessToken);
        r.setTransferTimeout(ProbeTimeoutMs);
        QNetworkReply *reply = m_net.get(r);
        reply->setProperty("base", base);
        m_pending.append(reply);
        connect(reply, &QNetworkReply::finished, this, [this, reply, server] { probeFinished(reply, server); });
    }
}

void PlexSession::probeFinished(QNetworkReply *reply, const PlexServer &server)
{
    m_pending.removeOne(reply);
    reply->deleteLater();
    const QUrl base = reply->property("base").toUrl();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    const QList<MusicLibrary> libraries = reply->error() == QNetworkReply::NoError ? musicLibraries(body) : QList<MusicLibrary>();

    if (!libraries.isEmpty()) {
        abortAll(); // first good connection wins
        m_rediscover = false;
        // The library chosen before, while the server still has it; else its first.
        m_libraries = libraries;
        MusicLibrary chosen = libraries.first();
        if (m_settings.get("serverId") == server.id || server.id.isEmpty()) {
            for (const MusicLibrary &l : libraries)
                if (l.key == m_settings.get("libraryKey"))
                    chosen = l;
        }
        m_libraryTitle = chosen.title;
        m_settings.set("serverUrl", base.toString());
        m_settings.set("serverToken", server.accessToken);
        m_settings.set("serverName", server.name);
        m_settings.set("serverId", server.id);
        m_settings.set("libraryKey", chosen.key);
        m_settings.save();
        setState(Connected);
        return;
    }

    const QString address = base.toString(QUrl::RemoveUserInfo);
    if (status == 401)
        m_probeErrors.append(tr("%1: the server does not accept this token").arg(address));
    else if (reply->error() == QNetworkReply::HostNotFoundError && base.host().endsWith(".plex.direct"))
        m_probeErrors.append(tr("%1: name does not resolve. A DNS filter with rebinding protection "
                                "(AdGuard Home, Pi-hole, some routers) blocks plex.direct; allow it there")
                                 .arg(address));
    else if (reply->error() == QNetworkReply::NoError)
        m_probeErrors.append(tr("%1: no music library there").arg(address));
    else
        m_probeErrors.append(QString("%1: %2").arg(address, reply->errorString()));

    if (!m_pending.isEmpty())
        return;
    if (m_rediscover) { // the remembered address failed: ask plex.tv where the server is now
        m_rediscover = false;
        discover();
        return;
    }
    setState(Unreachable, tr("Could not connect to %1.\n%2").arg(server.name, m_probeErrors.join('\n')));
}

void PlexSession::signOut(const QString &reason)
{
    abortAll();
    for (const char *key : {"accountToken", "serverToken", "serverUrl", "serverName", "serverId", "libraryKey"})
        m_settings.set(key, {});
    m_settings.save();
    m_servers.clear();
    m_libraryTitle.clear();
    m_libraries.clear();
    emit serversChanged();
    setState(SignedOut, reason);
}
