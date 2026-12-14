#pragma once

#include <QList>
#include <QPointer>
#include <QTcpServer>
#include <QTimer>

class Control;
class QTcpSocket;

// The control interface over HTTP: one request per connection, JSON answers, and
// GET /events as a stream of status lines (server-sent events) for remote controls
// that follow along. Requests from this machine need nothing; from elsewhere, or from
// a page in a browser, they carry the token ("Authorization: Bearer <token>").
// GET / is the page that controls the player from a browser, and GET /cover the
// playing track's cover for it.
class HttpServer : public QTcpServer
{
    Q_OBJECT
public:
    HttpServer(Control &control, const QString &token, QObject *parent = nullptr);

private:
    void read(QTcpSocket *socket, QTimer *patience);
    void tell(); // the status, to everyone following /events

    Control &m_control;
    QByteArray m_token;
    QList<QPointer<QTcpSocket>> m_followers;
    int m_open = 0; // connections
    QTimer m_tick; // the position moves on without anything changing
};
