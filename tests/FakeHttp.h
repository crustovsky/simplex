#pragma once

// What the tests that talk HTTP share: recorded replies, and a server on localhost.

#include <QFile>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>

inline QByteArray fixture(const char *name)
{
    QFile f(QStringLiteral(FIXTURES "/") + name);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("missing fixture %s", name);
    return f.readAll();
}

// Just enough HTTP for one request per connection.
class FakeHttp : public QTcpServer
{
public:
    struct Reply { int status; QByteArray body; };
    std::function<Reply(const QByteArray &method, const QByteArray &path, const QByteArray &head)> handler;
    QList<QByteArray> seen; // "METHOD path"

    FakeHttp()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                if (!s->peek(65536).contains("\r\n\r\n"))
                    return;
                const QByteArray head = s->readAll();
                const QList<QByteArray> first = head.left(head.indexOf('\r')).split(' ');
                seen.append(first[0] + ' ' + first[1]);
                const Reply r = handler(first[0], first[1], head);
                if (r.status < 0) { // kept waiting until release()
                    held.append({s, r.body});
                    return;
                }
                s->write("HTTP/1.1 " + QByteArray::number(r.status) + " X\r\nContent-Type: application/json\r\n"
                         "Connection: close\r\nContent-Length: " + QByteArray::number(r.body.size()) + "\r\n\r\n" + r.body);
                s->disconnectFromHost();
            });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }
    // Answers, with 200, the requests whose handler returned a status below zero.
    void release()
    {
        for (const auto &[s, body] : std::exchange(held, {})) {
            if (!s)
                continue;
            s->write("HTTP/1.1 200 X\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                     + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            s->disconnectFromHost();
        }
    }
    QList<std::pair<QPointer<QTcpSocket>, QByteArray>> held;
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }
};
