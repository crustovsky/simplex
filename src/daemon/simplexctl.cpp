// simplexctl: the remote control for simplexd on the command line. Every command prints
// the player's answer as JSON on standard output and ends with 0; a refused or failed
// command prints the error as JSON on standard error and ends with 1 (2 for a command
// line that makes no sense). Made to be driven by scripts and agents as much as by hand.

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTextStream>
#include <QUrlQuery>

static const char *usage = R"(usage: simplexctl [--host HOST[:PORT]] [--token TOKEN] COMMAND

  status                         what is playing, where, and how
  queue                          the tracks of the queue
  search TEXT                    artists, albums and tracks, with the ids the commands below take
  play album ID                  replace the queue and play (also: play playlist ID, play track ID [ID ..])
       [--index N] [--shuffle]   start at the Nth track (from 0); in random order
  add album ID [--next]          append to the queue (same sources); --next: right after the current track
  pause | resume | toggle | next | previous | stop
  seek SECONDS                   to that second; +N or -N moves from where it is
  jump N                         play the Nth track of the queue (from 0)
  remove N                       take the Nth track out of the queue
  move FROM TO                   move a track of the queue
  shuffle on|off    repeat off|all|one    leveling on|off
  events                         print the status as a line of JSON whenever it changes, until interrupted

The host is --host, or SIMPLEX_HOST, or this machine (port 32600). A player on another
machine wants its token: --token or SIMPLEX_TOKEN (simplexd --print-token shows it).
)";

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout), err(stderr);
    QStringList words = app.arguments().mid(1);
    QString host = qEnvironmentVariable("SIMPLEX_HOST", "127.0.0.1"), token = qEnvironmentVariable("SIMPLEX_TOKEN");
    QUrlQuery query;
    // Options may stand anywhere; what is left over is the command.
    const auto take = [&words](const QString &name, QString *value) {
        const int at = words.indexOf(name);
        if (at < 0)
            return false;
        if (value) {
            if (at + 1 >= words.size())
                return false;
            *value = words[at + 1];
            words.remove(at, 2);
        } else {
            words.removeAt(at);
        }
        return true;
    };
    take("--host", &host);
    take("--token", &token);
    QString index;
    if (take("--index", &index))
        query.addQueryItem("index", index);
    if (take("--shuffle", nullptr))
        query.addQueryItem("shuffle", "1");
    if (take("--next", nullptr))
        query.addQueryItem("next", "1");
    const auto fail = [&err] {
        err << usage;
        return 2;
    };
    if (words.isEmpty() || words[0] == "--help" || words[0] == "-h" || words[0] == "help") {
        out << usage;
        return words.isEmpty() ? 2 : 0;
    }

    const QString command = words[0];
    const int given = words.size() - 1;
    QByteArray verb = "POST";
    if (command == "status" || command == "queue" || command == "events") {
        verb = "GET";
    } else if (command == "search" && given >= 1) {
        verb = "GET";
        query.addQueryItem("q", QString::fromLatin1(QUrl::toPercentEncoding(words.mid(1).join(' '))));
    } else if ((command == "play" || command == "add") && given >= 2
               && (words[1] == "album" || words[1] == "playlist" || words[1] == "track")) {
        query.addQueryItem(words[1], words.mid(2).join(','));
    } else if (command == "seek" && given == 1) {
        const bool relative = words[1].startsWith('+') || words[1].startsWith('-');
        query.addQueryItem(relative ? "by" : "position", QString(words[1]).remove('+'));
    } else if ((command == "jump" || command == "remove") && given == 1) {
        query.addQueryItem("index", words[1]);
    } else if (command == "move" && given == 2) {
        query.addQueryItem("from", words[1]);
        query.addQueryItem("to", words[2]);
    } else if ((command == "shuffle" || command == "leveling") && given == 1 && (words[1] == "on" || words[1] == "off")) {
        query.addQueryItem("on", words[1] == "on" ? "1" : "0");
    } else if (command == "repeat" && given == 1) {
        query.addQueryItem("mode", words[1]);
    } else if (!(QStringList{"pause", "resume", "toggle", "next", "previous", "stop"}.contains(command) && given == 0)) {
        return fail();
    }

    QUrl url("http://" + (host.contains(':') ? host : host + ":32600") + '/' + command);
    url.setQuery(query);
    QNetworkRequest request(url);
    if (!token.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + token.toUtf8());
    if (command != "events")
        request.setTransferTimeout(30000);
    QNetworkAccessManager net;
    QNetworkReply *reply = net.sendCustomRequest(request, verb);
    if (command == "events") {
        // One line of JSON per change, as they arrive.
        QObject::connect(reply, &QNetworkReply::readyRead, &app, [&] {
            while (reply->canReadLine()) {
                const QByteArray line = reply->readLine().trimmed();
                if (line.startsWith("data: "))
                    out << line.mid(6) << '\n';
            }
            out.flush();
        });
    }
    int code = 1;
    QObject::connect(reply, &QNetworkReply::finished, &app, [&] {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QJsonDocument answer = QJsonDocument::fromJson(body);
        if (status == 0) {
            err << QJsonDocument(QJsonObject{{"error", "no answer from " + url.host() + ": " + reply->errorString()}})
                       .toJson(QJsonDocument::Compact) << '\n';
        } else if (status >= 200 && status < 300) {
            if (command != "events")
                out << answer.toJson(QJsonDocument::Indented);
            code = 0;
        } else {
            err << (answer.isNull() ? body : answer.toJson(QJsonDocument::Compact)) << '\n';
        }
        app.exit(code);
    });
    return app.exec();
}
