#include "HttpServer.h"

#include "Control.h"

#include <QJsonDocument>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>

static QByteArray json(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

static void respond(QTcpSocket *s, int status, const QJsonObject &body)
{
    static const QHash<int, QByteArray> words{{200, "OK"}, {400, "Bad Request"}, {401, "Unauthorized"},
                                              {403, "Forbidden"}, {404, "Not Found"}, {502, "Bad Gateway"}};
    const QByteArray text = json(body) + '\n';
    s->write("HTTP/1.1 " + QByteArray::number(status) + ' ' + words.value(status, "Error")
             + "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
             + QByteArray::number(text.size()) + "\r\n\r\n" + text);
    s->disconnectFromHost();
}

HttpServer::HttpServer(Control &control, const QString &token, QObject *parent)
    : QTcpServer(parent), m_control(control), m_token(token.toUtf8())
{
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = nextPendingConnection()) {
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                // What to do is in the address, or in a form body (curl -d, Qt's POST): wait
                // for the head and as much body as it announces. Neither is ever long.
                // A body is a form, or a whole queue as JSON (a long one runs to megabytes).
                const QByteArray seen = s->peek(16384);
                const qsizetype end = seen.indexOf("\r\n\r\n");
                if (end < 0) {
                    if (seen.size() >= 16384)
                        s->abort();
                    return;
                }
                static const QByteArray name = "\ncontent-length:";
                const QByteArray head = seen.left(end).toLower();
                const qsizetype at = head.indexOf(name);
                const qsizetype body = at < 0 ? 0 : head.mid(at + name.size(), 12).trimmed().split('\r').first().toLongLong();
                if (body > 64 * 1024 * 1024)
                    return s->abort();
                if (s->bytesAvailable() < end + 4 + body)
                    return;
                s->disconnect(s, &QTcpSocket::readyRead, nullptr, nullptr);
                serve(s, s->readAll());
            });
        }
    });
    connect(&control, &Control::changed, this, &HttpServer::tell);
    connect(&m_tick, &QTimer::timeout, this, &HttpServer::tell);
    m_tick.setInterval(1000);
}

void HttpServer::serve(QTcpSocket *s, const QByteArray &head)
{
    const QList<QByteArray> lines = head.left(head.indexOf("\r\n\r\n")).split('\n');
    const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
    if (first.size() < 2)
        return respond(s, 400, {{"error", "not an HTTP request"}});
    const QUrl url = QUrl::fromEncoded(first[1]);
    QUrlQuery query(url);
    const QByteArray body = head.mid(head.indexOf("\r\n\r\n") + 4);
    QByteArray host, origin;
    bool form = false;
    for (const QByteArray &line : lines) {
        const QByteArray lower = line.toLower();
        if (lower.startsWith("host:"))
            host = line.mid(5).trimmed();
        else if (lower.startsWith("origin:"))
            origin = line.mid(7).trimmed();
        else if (lower.startsWith("content-type:"))
            form = lower.contains("x-www-form-urlencoded");
    }
    // A web page open in a browser on this machine could otherwise send commands here:
    // a request that says which page it comes from must come from a page of ours.
    if (!origin.isEmpty() && origin != "http://" + host)
        return respond(s, 403, {{"error", "not from this player's own page"}});
    // A form body says the same things as the address does.
    if (form) {
        for (const auto &[key, value] : QUrlQuery(QString::fromLatin1(body.trimmed())).queryItems())
            query.addQueryItem(key, value);
    }

    // Whoever sits at this machine may; anyone else shows the token.
    if (!s->peerAddress().isLoopback()) {
        QByteArray shown = query.queryItemValue("token").toUtf8();
        for (const QByteArray &line : lines) {
            if (line.toLower().startsWith("authorization: bearer "))
                shown = line.mid(22).trimmed();
        }
        if (m_token.isEmpty() || shown != m_token)
            return respond(s, 401, {{"error", "the token is missing or wrong"}});
    }

    if (first[0] == "GET" && url.path() == "/events") {
        s->write("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\n\r\n");
        s->write("data: " + json(m_control.status()) + "\n\n");
        m_followers.append(s);
        m_tick.start();
        return;
    }
    const QPointer<QTcpSocket> socket(s);
    m_control.handle(first[0], url.path(), query, body, [socket](int status, const QJsonObject &body) {
        if (socket) // the answer may come after the asker has gone
            respond(socket, status, body);
    });
}

void HttpServer::tell()
{
    m_followers.removeIf([](const QPointer<QTcpSocket> &s) { return !s || s->state() != QAbstractSocket::ConnectedState; });
    if (m_followers.isEmpty()) {
        m_tick.stop();
        return;
    }
    const QByteArray line = "data: " + json(m_control.status()) + "\n\n";
    for (const QPointer<QTcpSocket> &s : m_followers)
        s->write(line);
}
