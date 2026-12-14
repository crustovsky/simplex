#include "HttpServer.h"

#include "Control.h"

#include <QFile>
#include <QJsonDocument>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

static const qsizetype HeadLimit = 16384;
static const qsizetype BodyLimit = 64 * 1024 * 1024; // a whole queue as JSON runs to megabytes
static const int ConnectionLimit = 64;

static QByteArray json(const QJsonObject &o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

// more: further header lines, each ending in \r\n.
static void send(QTcpSocket *s, int status, const QByteArray &type, const QByteArray &body, const QByteArray &more = {})
{
    static const QHash<int, QByteArray> words{{200, "OK"}, {400, "Bad Request"}, {401, "Unauthorized"},
                                              {404, "Not Found"}, {502, "Bad Gateway"}};
    s->write("HTTP/1.1 " + QByteArray::number(status) + ' ' + words.value(status, "Error")
             + "\r\nContent-Type: " + type + "\r\n" + more + "Connection: close\r\nContent-Length: "
             + QByteArray::number(body.size()) + "\r\n\r\n" + body);
    s->disconnectFromHost();
}

static void respond(QTcpSocket *s, int status, const QJsonObject &body)
{
    send(s, status, "application/json", json(body) + '\n');
}

// The page that controls the player from a browser (web/index.html). It holds no secret
// and may do nothing but talk to the address it came from.
static void sendPage(QTcpSocket *s)
{
    static const QByteArray page = [] {
        QFile f(":/web/index.html");
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }();
    send(s, 200, "text/html; charset=utf-8", page,
         "Content-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
         "img-src blob:; connect-src 'self'; base-uri 'none'; form-action 'none'\r\n"
         "X-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nCache-Control: no-cache\r\n");
}

HttpServer::HttpServer(Control &control, const QString &token, QObject *parent)
    : QTcpServer(parent), m_control(control), m_token(token.toUtf8())
{
    connect(this, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = nextPendingConnection()) {
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            if (++m_open > ConnectionLimit) { // someone is holding connections open
                s->abort();
                continue;
            }
            connect(s, &QObject::destroyed, this, [this] { --m_open; });
            // A request is there within moments or not at all.
            auto *patience = new QTimer(s);
            patience->setSingleShot(true);
            connect(patience, &QTimer::timeout, s, &QTcpSocket::abort);
            patience->start(10000);
            s->setReadBufferSize(HeadLimit); // until we know who is asking
            connect(s, &QTcpSocket::readyRead, s, [this, s, patience] { read(s, patience); });
        }
    });
    connect(&control, &Control::changed, this, &HttpServer::tell);
    connect(&m_tick, &QTimer::timeout, this, &HttpServer::tell);
    m_tick.setInterval(1000);
}

// Called as bytes arrive, until the request is whole. Who is asking is settled from the
// head alone, before any body is taken in.
void HttpServer::read(QTcpSocket *s, QTimer *patience)
{
    const QByteArray seen = s->peek(HeadLimit);
    const qsizetype end = seen.indexOf("\r\n\r\n");
    if (end < 0) {
        if (seen.size() >= HeadLimit)
            s->abort();
        return;
    }
    const QList<QByteArray> lines = seen.left(end).split('\n');
    QByteArray host, origin, bearer;
    qsizetype length = 0;
    bool form = false;
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed(), lower = line.toLower();
        if (lower.startsWith("host:"))
            host = lower.mid(5).trimmed();
        else if (lower.startsWith("origin:"))
            origin = line.mid(7).trimmed();
        else if (lower.startsWith("authorization: bearer "))
            bearer = line.mid(22).trimmed();
        else if (lower.startsWith("content-length:"))
            length = lower.mid(15).trimmed().toLongLong();
        else if (lower.startsWith("content-type:"))
            form = lower.contains("x-www-form-urlencoded");
    }
    const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
    const QUrl url = QUrl::fromEncoded(first.value(1));
    const bool page = first.value(0) == "GET" && url.path() == "/"; // anyone may have the page itself
    if (!s->property("allowed").toBool()) {
        // Whoever sits at this machine may, and anyone else shows the token. A page in a
        // browser here is not "whoever sits here": it says where it comes from (Origin),
        // or reaches us under a name of its own (Host), and then needs the token as well.
        // Our own page, opened here under a name of this machine, is the one exception:
        // its Origin is the very address it asks.
        const QByteArray name = host.left(host.lastIndexOf(':') < 0 ? host.size() : host.lastIndexOf(':'));
        const bool local = s->peerAddress().isLoopback() && (origin.isEmpty() || origin.toLower() == "http://" + host)
                        && (name == "127.0.0.1" || name == "localhost" || name == "[::1]");
        if (!page && !local && (m_token.isEmpty() || bearer != m_token)) {
            s->disconnect(s, &QTcpSocket::readyRead, nullptr, nullptr);
            return respond(s, 401, {{"error", "the token is missing or wrong"}});
        }
        if (length < 0 || length > BodyLimit)
            return s->abort();
        s->setProperty("allowed", true);
        s->setReadBufferSize(0); // the body may be long
        patience->start(60000);
    }
    if (s->bytesAvailable() < end + 4 + length)
        return;
    patience->stop();
    s->disconnect(s, &QTcpSocket::readyRead, nullptr, nullptr);
    const QByteArray body = s->readAll().mid(end + 4);

    if (first.size() < 2)
        return respond(s, 400, {{"error", "not an HTTP request"}});
    if (page)
        return sendPage(s);
    QUrlQuery query(url);
    if (form) { // a form body says the same things as the address does
        for (const auto &[key, value] : QUrlQuery(QString::fromLatin1(body.trimmed())).queryItems())
            query.addQueryItem(key, value);
    }

    if (first[0] == "GET" && url.path() == "/events") {
        s->write("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\n\r\n");
        s->write("data: " + json(m_control.status()) + "\n\n");
        m_followers.append(s);
        m_tick.start();
        return;
    }
    const QPointer<QTcpSocket> socket(s);
    if (first[0] == "GET" && url.path() == "/cover") {
        return m_control.cover(query, [socket](int status, const QByteArray &data) {
            if (!socket)
                return;
            if (status == 200)
                send(socket, 200, "image/jpeg", data, "Cache-Control: private, max-age=86400\r\n");
            else
                respond(socket, status, {{"error", QString::fromUtf8(data)}});
        });
    }
    m_control.handle(first[0], url.path(), query, body, [socket](int status, const QJsonObject &answer) {
        if (socket) // the answer may come after the asker has gone
            respond(socket, status, answer);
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
