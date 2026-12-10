#pragma once

#include "PlexParse.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QNetworkReply;
class QQmlEngine;
class Settings;

// Sign-in through plex.tv, server discovery and picking a working connection.
// Everything here is asynchronous; QML only reads the properties and calls the slots.
class PlexSession : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Session)
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QUrl authUrl READ authUrl NOTIFY authUrlChanged)
    Q_PROPERTY(QStringList serverNames READ serverNames NOTIFY serversChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY stateChanged)
    Q_PROPERTY(QString libraryTitle READ libraryTitle NOTIFY stateChanged)
    // The server's music libraries ({key, title}) and the one in use.
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY stateChanged)
    Q_PROPERTY(QString libraryKey READ libraryKey NOTIFY stateChanged)
    // True once a server is remembered: the library can show while connecting.
    Q_PROPERTY(bool hasServer READ hasServer NOTIFY stateChanged)

public:
    enum State {
        SignedOut,
        WaitingForSignIn, // browser is open, polling the PIN
        Connecting,       // discovering servers or probing connections
        ChoosingServer,   // more than one server on the account
        Unreachable,      // signed in, but no connection answered
        Connected,
    };
    Q_ENUM(State)

    // plexTv is the base of the plex.tv API; tests point it at a fake.
    explicit PlexSession(Settings &settings, const QString &plexTv = "https://plex.tv/api/v2",
                         QObject *parent = nullptr);
    static PlexSession *create(QQmlEngine *, QJSEngine *);

    State state() const { return m_state; }
    QString error() const { return m_error; }
    QUrl authUrl() const { return m_authUrl; }
    QStringList serverNames() const;
    QString serverName() const;
    QString libraryTitle() const { return m_libraryTitle; }
    QVariantList libraries() const;
    Q_INVOKABLE void pickLibrary(const QString &key);
    bool hasServer() const { return !libraryKey().isEmpty(); }

    // Address and token for server requests, valid while Connected.
    QUrl serverUrl() const;
    QString serverToken() const;
    QString serverId() const; // machine identifier; empty after a manual entry
    QString libraryKey() const; // section key of the music library

    Q_INVOKABLE void start(); // at launch: use the remembered server if there is one
    Q_INVOKABLE void signIn();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void connectManually(const QString &url, const QString &token);
    Q_INVOKABLE void pickServer(int index);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void signOut(const QString &reason = {}); // forgets every token and the server

signals:
    void stateChanged();
    void libraryChanged(); // another of the server's libraries was picked
    void errorChanged();
    void authUrlChanged();
    void serversChanged();
    void openBrowser(const QUrl &url); // main() hands this to the desktop

private:
    QNetworkRequest request(const QUrl &url, const QString &token = {}) const;
    void setState(State state, const QString &error = {});
    void pollPin();
    void discover();
    void connectTo(const PlexServer &server);
    void probeFinished(QNetworkReply *reply, const PlexServer &server);
    void abortAll();

    Settings &m_settings;
    const QString m_plexTv;
    QNetworkAccessManager m_net;
    State m_state = SignedOut;
    QString m_error;

    QTimer m_pollTimer;
    PlexPin m_pin;
    qint64 m_pinDeadline = 0; // ms since epoch
    QUrl m_authUrl;

    QList<PlexServer> m_servers;
    PlexServer m_last; // what connectTo was last asked for, for retry
    QList<QNetworkReply *> m_pending;
    QStringList m_probeErrors;
    bool m_rediscover = false; // the remembered connection is being tried first
    QString m_libraryTitle;
    QList<MusicLibrary> m_libraries;
};
