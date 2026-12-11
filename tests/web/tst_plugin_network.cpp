// Tests PluginNetwork against a local HTTP/1.1 server on QTcpServer, under a
// test FetchPolicy for plain http on the server's port: answers, statuses
// and headers; what reaches the server; cookies; redirects; timeouts; size
// limits; the queue of 4 running and 100 waiting per plugin; and cancelling
// without callbacks. See docs/plans/m8-plugins-network.md#pluginnetwork.
#include "web/PluginNetwork.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonObject>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QTimer>

#include <functional>
#include <memory>

using namespace mirantepages;
using namespace mirantepages::plugins;

namespace {

using Headers = QList<std::pair<QByteArray, QByteArray>>;

const QByteArray kUserAgent = QByteArrayLiteral("MirantePagesTest/1.0");

// A request as the server read it.
struct Received {
    QByteArray method;
    QByteArray path;
    Headers headers;
    QByteArray body;
    QPointer<QTcpSocket> socket;

    QByteArray header(const QByteArray &name) const
    {
        for (const auto &[key, value] : headers) {
            if (key.compare(name, Qt::CaseInsensitive) == 0)
                return value;
        }
        return {};
    }
    bool hasHeader(const QByteArray &name) const
    {
        for (const auto &[key, value] : headers) {
            if (key.compare(name, Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    }
};

// Writes an answer and closes the connection, so every request comes on a
// connection of its own.
void respond(QTcpSocket *socket, int status, const Headers &headers = {}, const QByteArray &body = {},
             bool contentLength = true)
{
    if (!socket)
        return;
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + " Status\r\n";
    for (const auto &[name, value] : headers)
        out += name + ": " + value + "\r\n";
    if (contentLength)
        out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    out += "Connection: close\r\n\r\n";
    out += body;
    socket->write(out);
    socket->disconnectFromHost();
}

// A small HTTP/1.1 server: it reads each request, records it, and hands it
// to handler, which answers now, later, or never. Without a handler it
// answers 200 "ok".
class HttpServer : public QObject {
public:
    HttpServer()
    {
        for (QTcpServer *listener : {&server, &server6}) {
            connect(listener, &QTcpServer::newConnection, this, [this, listener] {
                while (QTcpSocket *socket = listener->nextPendingConnection()) {
                    connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                }
            });
        }
        // Only the loopback addresses: listening on every interface could
        // bring up the system firewall's question. localhost may resolve to
        // ::1 first, and Qt 6.10 on macOS does not report a refused
        // connection to the manager, which then waits for the IPv4 address
        // for many seconds; so the server listens on both.
        if (!server.listen(QHostAddress::LocalHost, 0))
            qFatal("cannot listen: %s", qPrintable(server.errorString()));
        server6.listen(QHostAddress::LocalHostIPv6, server.serverPort());
    }

    int port() const { return server.serverPort(); }
    QString url(const QString &path, const QString &host = QStringLiteral("127.0.0.1")) const
    {
        return QStringLiteral("http://%1:%2%3").arg(host).arg(port()).arg(path);
    }
    QList<QByteArray> paths() const
    {
        QList<QByteArray> result;
        for (const Received &request : received)
            result.append(request.path);
        return result;
    }

    std::function<void(const Received &)> handler;
    QList<Received> received;

private:
    void read(QTcpSocket *socket)
    {
        QByteArray &buffer = buffers[socket];
        buffer += socket->readAll();
        for (;;) {
            const qsizetype end = buffer.indexOf("\r\n\r\n");
            if (end < 0)
                return;
            const QList<QByteArray> lines = buffer.left(end).split('\n');
            Received request;
            const QList<QByteArray> first = lines.first().trimmed().split(' ');
            if (first.size() < 2)
                qFatal("bad request line");
            request.method = first[0];
            request.path = first[1];
            qint64 length = 0;
            for (qsizetype i = 1; i < lines.size(); ++i) {
                const QByteArray line = lines[i].trimmed();
                const qsizetype colon = line.indexOf(':');
                if (colon <= 0)
                    continue;
                const QByteArray name = line.left(colon);
                const QByteArray value = line.mid(colon + 1).trimmed();
                request.headers.append({name, value});
                if (name.compare("Content-Length", Qt::CaseInsensitive) == 0)
                    length = value.toLongLong();
            }
            if (buffer.size() < end + 4 + length)
                return;
            request.body = buffer.mid(end + 4, length);
            buffer.remove(0, end + 4 + length);
            request.socket = socket;
            received.append(request);
            if (handler)
                handler(request);
            else
                respond(socket, 200, {}, "ok");
        }
    }

    QTcpServer server;
    QTcpServer server6;
    QHash<QTcpSocket *, QByteArray> buffers;
};

struct Result {
    int calls = 0;
    FetchAnswer answer;
};

QByteArray answerHeader(const FetchAnswer &answer, const QByteArray &name)
{
    for (const auto &[key, value] : answer.headers) {
        if (key == name)
            return value;
    }
    return {};
}

} // namespace

class TestPluginNetwork : public QObject {
    Q_OBJECT

    std::unique_ptr<HttpServer> server;
    std::unique_ptr<PluginNetwork> network;
    QStringList hosts = {QStringLiteral("127.0.0.1"), QStringLiteral("localhost")};

    // Checks args and queues them; the result fills in when done runs.
    std::shared_ptr<Result> fetch(QJsonObject args, QObject *owner, const QString &pluginId = QStringLiteral("p"))
    {
        auto result = std::make_shared<Result>();
        const FetchCheck check = checkFetch(args, hosts, network->policy());
        if (!check.request)
            qFatal("fetch arguments refused: %s", qPrintable(check.message));
        network->fetch(pluginId, hosts, *check.request, owner, [result](const FetchAnswer &answer) {
            ++result->calls;
            result->answer = answer;
        });
        // Never before fetch() returns.
        if (result->calls != 0)
            qFatal("done ran inside fetch()");
        return result;
    }
    std::shared_ptr<Result> get(const QString &path, QObject *owner, const QString &pluginId = QStringLiteral("p"))
    {
        return fetch(QJsonObject{{QStringLiteral("url"), server->url(path)}}, owner, pluginId);
    }

private slots:
    void init()
    {
        server = std::make_unique<HttpServer>();
        network = std::make_unique<PluginNetwork>(QString::fromLatin1(kUserAgent),
                                                  FetchPolicy{QStringLiteral("http"), server->port()});
    }

    void cleanup()
    {
        network.reset();
        server.reset();
    }

    void getAnswers()
    {
        server->handler = [](const Received &request) {
            respond(request.socket, 200,
                    {{"Content-Type", "text/plain"}, {"X-Multi", "a"}, {"X-UPPER", "V"}, {"x-multi", "b"}},
                    "hello");
        };
        QObject owner;
        const auto result = get(QStringLiteral("/hello?x=1"), &owner);
        QTRY_COMPARE(result->calls, 1);
        const FetchAnswer &answer = result->answer;
        QVERIFY2(answer.code.isEmpty(), qPrintable(answer.message));
        QCOMPARE(answer.status, 200);
        QCOMPARE(answer.body, QByteArray("hello"));
        QCOMPARE(answer.url, QUrl(server->url(QStringLiteral("/hello?x=1"))));
        QCOMPARE(answerHeader(answer, "content-type"), QByteArray("text/plain"));
        QCOMPARE(answerHeader(answer, "x-multi"), QByteArray("a, b"));
        QCOMPARE(answerHeader(answer, "x-upper"), QByteArray("V"));
        for (const auto &[name, value] : answer.headers)
            QCOMPARE(name, name.toLower());

        QCOMPARE(server->received.size(), 1);
        QCOMPARE(server->received[0].method, QByteArray("GET"));
        QCOMPARE(server->received[0].header("User-Agent"), kUserAgent);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 0);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 0);
        QTest::qWait(50);
        QCOMPARE(result->calls, 1);
    }

    void errorStatusResolves()
    {
        server->handler = [](const Received &request) { respond(request.socket, 404, {}, "nope"); };
        QObject owner;
        const auto result = get(QStringLiteral("/missing"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QVERIFY2(result->answer.code.isEmpty(), qPrintable(result->answer.message));
        QCOMPARE(result->answer.status, 404);
        QCOMPARE(result->answer.body, QByteArray("nope"));

        server->handler = [](const Received &request) { respond(request.socket, 500, {}, "broken"); };
        const auto failed = get(QStringLiteral("/broken"), &owner);
        QTRY_COMPARE(failed->calls, 1);
        QCOMPARE(failed->answer.status, 500);
    }

    // A body cut short after the status line is no answer.
    void shortBodyIsNetwork()
    {
        server->handler = [](const Received &request) {
            request.socket->write("HTTP/1.1 200 OK\r\nContent-Length: 100\r\nConnection: close\r\n\r\nabc");
            request.socket->disconnectFromHost();
        };
        QObject owner;
        const auto result = get(QStringLiteral("/short"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("network"));
        QVERIFY(!result->answer.message.isEmpty());
        QCOMPARE(result->answer.status, 0);
        QVERIFY(result->answer.body.isEmpty());
    }

    // A body that fails to decompress is no answer. (With a status of 400
    // and up Qt keeps the status's error and never reports the failure.)
    void badGzipIsNetwork()
    {
        server->handler = [](const Received &request) {
            respond(request.socket, 200, {{"Content-Encoding", "gzip"}}, "this is not gzip");
        };
        QObject owner;
        const auto result = get(QStringLiteral("/gzip"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("network"));
        QVERIFY(!result->answer.message.isEmpty());
        QCOMPARE(result->answer.status, 0);
    }

    void closedWithoutAnswerIsNetwork()
    {
        // The manager tries a closed connection again a few times, then
        // gives up without a status.
        server->handler = [](const Received &request) { request.socket->abort(); };
        QObject owner;
        const auto result = get(QStringLiteral("/close"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("network"));
        QVERIFY(!result->answer.message.isEmpty());
        QCOMPARE(result->answer.status, 0);
    }

    void requestReachesTheServerUnchanged()
    {
        QByteArray bytes;
        for (int i = 0; i < 256; ++i)
            bytes.append(char(i));
        QObject owner;
        const auto result = fetch(
            QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/upload"))},
                        {QStringLiteral("method"), QStringLiteral("post")},
                        {QStringLiteral("headers"), QJsonObject{{QStringLiteral("X-Custom"), QStringLiteral("Value 1")},
                                                                {QStringLiteral("Authorization"), QStringLiteral("Bearer t")},
                                                                {QStringLiteral("User-Agent"), QStringLiteral("Mine")}}},
                        {QStringLiteral("bodyBase64"), QString::fromLatin1(bytes.toBase64())}},
            &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.status, 200);
        const Received &request = server->received.at(0);
        QCOMPARE(request.method, QByteArray("POST"));
        QCOMPARE(request.body, bytes);
        QCOMPARE(request.header("X-Custom"), QByteArray("Value 1"));
        QCOMPARE(request.header("Authorization"), QByteArray("Bearer t"));
        QCOMPARE(request.header("Content-Type"), QByteArray("application/octet-stream"));
        QCOMPARE(request.header("User-Agent"), QByteArray("Mine"));

        // Each method goes out as it is named, with or without a body.
        for (const QString &method : {QStringLiteral("PUT"), QStringLiteral("PATCH"), QStringLiteral("DELETE")}) {
            const auto sent = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/m"))},
                                                {QStringLiteral("method"), method},
                                                {QStringLiteral("body"), QStringLiteral("é")}},
                                    &owner);
            QTRY_COMPARE(sent->calls, 1);
            QCOMPARE(server->received.last().method, method.toLatin1());
            QCOMPARE(server->received.last().body, QStringLiteral("é").toUtf8());
            QCOMPARE(server->received.last().header("Content-Type"), QByteArray("text/plain;charset=UTF-8"));
        }
        const auto empty = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/d"))},
                                             {QStringLiteral("method"), QStringLiteral("DELETE")}},
                                 &owner);
        QTRY_COMPARE(empty->calls, 1);
        QCOMPARE(server->received.last().method, QByteArray("DELETE"));
        QVERIFY(server->received.last().body.isEmpty());
    }

    void headAnswerLengthIsNotABody()
    {
        // A HEAD answer announces the length of a body it does not send.
        server->handler = [](const Received &request) {
            request.socket->write("HTTP/1.1 200 OK\r\nContent-Length: 20000000\r\nConnection: close\r\n\r\n");
            request.socket->disconnectFromHost();
        };
        QObject owner;
        const auto result = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/big"))},
                                              {QStringLiteral("method"), QStringLiteral("HEAD")},
                                              {QStringLiteral("timeoutMs"), 3000}},
                                  &owner);
        QTRY_COMPARE(result->calls, 1);
        QVERIFY2(result->answer.code.isEmpty(), qPrintable(result->answer.message));
        QCOMPARE(result->answer.status, 200);
        QCOMPARE(server->received.at(0).method, QByteArray("HEAD"));
    }

    void cookiesAreNotKept()
    {
        server->handler = [](const Received &request) {
            respond(request.socket, 200, {{"Set-Cookie", "session=abc; Path=/"}}, "ok");
        };
        QObject owner;
        const auto first = get(QStringLiteral("/set"), &owner);
        QTRY_COMPARE(first->calls, 1);
        const auto second = get(QStringLiteral("/check"), &owner);
        QTRY_COMPARE(second->calls, 1);
        QCOMPARE(server->received.size(), 2);
        QVERIFY(!server->received[1].hasHeader("Cookie"));
    }

    void redirectWithinHosts()
    {
        server->handler = [](const Received &request) {
            if (request.path == "/r1")
                respond(request.socket, 302, {{"Location", "/r2"}});
            else if (request.path == "/post")
                respond(request.socket, 303, {{"Location", "/landing"}});
            else
                respond(request.socket, 200, {}, "final");
        };
        QObject owner;
        const auto result = get(QStringLiteral("/r1"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QVERIFY2(result->answer.code.isEmpty(), qPrintable(result->answer.message));
        QCOMPARE(result->answer.status, 200);
        QCOMPARE(result->answer.body, QByteArray("final"));
        QCOMPARE(result->answer.url, QUrl(server->url(QStringLiteral("/r2"))));
        QCOMPARE(server->paths(), (QList<QByteArray>{"/r1", "/r2"}));

        // A 303 after a POST becomes a GET without the body.
        const auto posted = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/post"))},
                                              {QStringLiteral("method"), QStringLiteral("POST")},
                                              {QStringLiteral("body"), QStringLiteral("data")}},
                                  &owner);
        QTRY_COMPARE(posted->calls, 1);
        QCOMPARE(posted->answer.status, 200);
        const Received &landing = server->received.last();
        QCOMPARE(landing.path, QByteArray("/landing"));
        QCOMPARE(landing.method, QByteArray("GET"));
        QVERIFY(landing.body.isEmpty());
        QVERIFY(!landing.hasHeader("Content-Type"));
    }

    void redirectToUnlistedHost()
    {
        const QByteArray location = QStringLiteral("http://unlisted.test:%1/x").arg(server->port()).toLatin1();
        server->handler = [location](const Received &request) {
            respond(request.socket, 301, {{"Location", location}});
        };
        QObject owner;
        const auto result = get(QStringLiteral("/away"), &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("hostNotAllowed"));
        QCOMPARE(server->received.size(), 1);
    }

    void redirectLimit()
    {
        // /hop/N redirects to /hop/N+1 until N reaches stop.
        int stop = 5;
        server->handler = [&stop](const Received &request) {
            const int n = request.path.mid(request.path.lastIndexOf('/') + 1).toInt();
            if (n < stop)
                respond(request.socket, 307, {{"Location", "/hop/" + QByteArray::number(n + 1)}});
            else
                respond(request.socket, 200, {}, "end");
        };
        QObject owner;
        const auto five = get(QStringLiteral("/hop/0"), &owner);
        QTRY_COMPARE(five->calls, 1);
        QVERIFY2(five->answer.code.isEmpty(), qPrintable(five->answer.message));
        QCOMPARE(five->answer.url, QUrl(server->url(QStringLiteral("/hop/5"))));

        server->received.clear();
        stop = 1000;
        const auto six = get(QStringLiteral("/hop/0"), &owner);
        QTRY_COMPARE(six->calls, 1);
        QCOMPARE(six->answer.code, QStringLiteral("network"));
        QCOMPARE(server->received.size(), 6);
    }

    void authorizationDroppedOnAnotherHost()
    {
        const QByteArray location = QStringLiteral("http://localhost:%1/landing").arg(server->port()).toLatin1();
        server->handler = [location](const Received &request) {
            if (request.path == "/auth")
                respond(request.socket, 302, {{"Location", location}});
            else
                respond(request.socket, 200, {}, "ok");
        };
        QObject owner;
        const auto result =
            fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/auth"))},
                              {QStringLiteral("headers"), QJsonObject{{QStringLiteral("Authorization"), QStringLiteral("Bearer t")},
                                                                      {QStringLiteral("X-Other"), QStringLiteral("kept")}}}},
                  &owner);
        QTRY_COMPARE(result->calls, 1);
        QVERIFY2(result->answer.code.isEmpty(), qPrintable(result->answer.message));
        QCOMPARE(result->answer.url, QUrl(QString::fromLatin1(location)));
        QCOMPARE(server->received.size(), 2);
        QCOMPARE(server->received[0].header("Authorization"), QByteArray("Bearer t"));
        QVERIFY(!server->received[1].hasHeader("Authorization"));
        QCOMPARE(server->received[1].header("X-Other"), QByteArray("kept"));
    }

    void timeout()
    {
        server->handler = [](const Received &) {};   // never answers
        QObject owner;
        QElapsedTimer clock;
        clock.start();
        const auto result = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/hold"))},
                                              {QStringLiteral("timeoutMs"), 300}},
                                  &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("timeout"));
        QVERIFY(clock.elapsed() >= 290);
        QVERIFY(clock.elapsed() < 3000);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 0);
        QTest::qWait(50);
        QCOMPARE(result->calls, 1);
    }

    void timeoutSpansRedirects()
    {
        // Each hop answers after 150 ms; three of them pass a 300 ms limit
        // that no single hop reaches.
        server->handler = [](const Received &request) {
            QPointer<QTcpSocket> socket = request.socket;
            const int n = request.path.mid(request.path.lastIndexOf('/') + 1).toInt();
            QTimer::singleShot(150, socket, [socket, n] {
                respond(socket, 302, {{"Location", "/slow/" + QByteArray::number(n + 1)}});
            });
        };
        QObject owner;
        const auto result = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/slow/0"))},
                                              {QStringLiteral("timeoutMs"), 300}},
                                  &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("timeout"));
    }

    void announcedLengthTooLarge()
    {
        // The headers announce more than 10 MB, and the body never comes.
        server->handler = [](const Received &request) {
            request.socket->write("HTTP/1.1 200 OK\r\nContent-Length: 10485761\r\n\r\nabc");
        };
        QObject owner;
        QElapsedTimer clock;
        clock.start();
        const auto result = fetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/big"))},
                                              {QStringLiteral("timeoutMs"), 5000}},
                                  &owner);
        QTRY_COMPARE(result->calls, 1);
        QCOMPARE(result->answer.code, QStringLiteral("tooLarge"));
        QVERIFY(clock.elapsed() < 4000);
    }

    void bodyTooLarge()
    {
        // No Content-Length: the body ends when the connection closes.
        qint64 size = kMaxFetchAnswer;
        server->handler = [&size](const Received &request) {
            request.socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n");
            request.socket->write(QByteArray(size, 'x'));
            request.socket->disconnectFromHost();
        };
        QObject owner;
        const auto exact = get(QStringLiteral("/exact"), &owner);
        QTRY_COMPARE_WITH_TIMEOUT(exact->calls, 1, 10000);
        QVERIFY2(exact->answer.code.isEmpty(), qPrintable(exact->answer.message));
        QCOMPARE(exact->answer.body.size(), kMaxFetchAnswer);

        size = kMaxFetchAnswer + 1;
        const auto over = get(QStringLiteral("/over"), &owner);
        QTRY_COMPARE_WITH_TIMEOUT(over->calls, 1, 10000);
        QCOMPARE(over->answer.code, QStringLiteral("tooLarge"));
        QVERIFY(over->answer.body.isEmpty());
    }

    void fourRunPerPlugin()
    {
        server->handler = [](const Received &) {};   // held until answered below
        QObject owner;
        QList<std::shared_ptr<Result>> results;
        for (int i = 0; i < 6; ++i)
            results.append(get(QStringLiteral("/hold?n=%1").arg(i), &owner));
        QTRY_COMPARE(server->received.size(), 4);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 4);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 2);

        // Another plugin has its own queue.
        const auto other = get(QStringLiteral("/other"), &owner, QStringLiteral("q"));
        QTRY_COMPARE(server->received.size(), 5);
        QCOMPARE(server->received.last().path, QByteArray("/other"));
        QTest::qWait(100);
        QCOMPARE(server->received.size(), 5);

        // Answering one starts the next waiting, in order.
        const QByteArray firstPath = server->received.at(0).path;
        respond(server->received.at(0).socket, 200, {}, firstPath);
        QTRY_COMPARE(server->received.size(), 6);
        QCOMPARE(server->received.last().path, QByteArray("/hold?n=4"));
        respond(server->received.at(1).socket, 200, {}, server->received.at(1).path);
        QTRY_COMPARE(server->received.size(), 7);
        QCOMPARE(server->received.last().path, QByteArray("/hold?n=5"));
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 0);

        for (const Received &request : std::as_const(server->received))
            respond(request.socket, 200, {}, request.path);
        for (const auto &result : std::as_const(results))
            QTRY_COMPARE(result->calls, 1);
        QTRY_COMPARE(other->calls, 1);
        // Each answer is its own request's.
        for (int i = 0; i < results.size(); ++i)
            QCOMPARE(results[i]->answer.body, QStringLiteral("/hold?n=%1").arg(i).toLatin1());
        QCOMPARE(network->runningCount(QStringLiteral("p")), 0);
    }

    void hundredWait()
    {
        server->handler = [](const Received &) {};
        QObject owner;
        QList<std::shared_ptr<Result>> results;
        for (int i = 0; i < kMaxFetchRunning + kMaxFetchWaiting; ++i)
            results.append(get(QStringLiteral("/hold?n=%1").arg(i), &owner));
        QCOMPARE(network->runningCount(QStringLiteral("p")), kMaxFetchRunning);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), kMaxFetchWaiting);

        const auto limited = get(QStringLiteral("/one-more"), &owner);
        QCOMPARE(limited->calls, 0);
        QTRY_COMPARE(limited->calls, 1);
        QCOMPARE(limited->answer.code, QStringLiteral("rateLimited"));
        QCOMPARE(network->waitingCount(QStringLiteral("p")), kMaxFetchWaiting);

        network->cancel(&owner);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 0);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 0);
        QTest::qWait(100);
        for (const auto &result : std::as_const(results))
            QCOMPARE(result->calls, 0);
    }

    void cancelOwner()
    {
        server->handler = [](const Received &) {};
        QObject first;
        QObject second;
        QList<std::shared_ptr<Result>> cancelled;
        for (int i = 0; i < 4; ++i)
            cancelled.append(get(QStringLiteral("/first?n=%1").arg(i), &first));
        const auto waiting = get(QStringLiteral("/second"), &second);
        QTRY_COMPARE(server->received.size(), 4);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 1);

        network->cancel(&first);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 1);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 0);
        QTRY_COMPARE(server->received.size(), 5);
        QCOMPARE(server->received.last().path, QByteArray("/second"));
        respond(server->received.last().socket, 200, {}, "second");
        QTRY_COMPARE(waiting->calls, 1);
        QCOMPARE(waiting->answer.body, QByteArray("second"));
        QTest::qWait(100);
        for (const auto &result : std::as_const(cancelled))
            QCOMPARE(result->calls, 0);
    }

    void destroyedOwner()
    {
        server->handler = [](const Received &) {};
        auto *first = new QObject;
        QObject second;
        QList<std::shared_ptr<Result>> cancelled;
        for (int i = 0; i < 5; ++i)
            cancelled.append(get(QStringLiteral("/first?n=%1").arg(i), first));
        const auto waiting = get(QStringLiteral("/second"), &second);
        QTRY_COMPARE(server->received.size(), 4);
        QCOMPARE(network->waitingCount(QStringLiteral("p")), 2);

        delete first;
        QCOMPARE(network->runningCount(QStringLiteral("p")), 1);
        QTRY_COMPARE(server->received.size(), 5);
        QCOMPARE(server->received.last().path, QByteArray("/second"));
        respond(server->received.last().socket, 200, {}, "second");
        QTRY_COMPARE(waiting->calls, 1);
        QTest::qWait(100);
        for (const auto &result : std::as_const(cancelled))
            QCOMPARE(result->calls, 0);

        // A later owner is watched as usual.
        auto *again = new QObject;
        server->handler = {};
        const auto result = get(QStringLiteral("/again"), again);
        QTRY_COMPARE(result->calls, 1);
        delete again;
    }

    void callbackDestroysOwner()
    {
        auto *owner = new QObject;
        auto calls = std::make_shared<int>(0);
        QPointer<QObject> guard = owner;
        for (int i = 0; i < 3; ++i) {
            const FetchCheck check = checkFetch(
                QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/n%1").arg(i))}}, hosts,
                network->policy());
            QVERIFY(check.request);
            network->fetch(QStringLiteral("p"), hosts, *check.request, owner, [calls, guard](const FetchAnswer &) {
                ++*calls;
                delete guard.data();
            });
        }
        QTRY_COMPARE(*calls, 1);
        QTest::qWait(200);
        QCOMPARE(*calls, 1);
        QVERIFY(!guard);
        QCOMPARE(network->runningCount(QStringLiteral("p")), 0);
    }

    void callbackFetchesAgain()
    {
        // A callback may start another fetch at once.
        QObject owner;
        auto second = std::make_shared<Result>();
        const FetchCheck check = checkFetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/b"))}},
                                            hosts, network->policy());
        QVERIFY(check.request);
        const FetchRequest next = *check.request;
        const FetchCheck first = checkFetch(QJsonObject{{QStringLiteral("url"), server->url(QStringLiteral("/a"))}},
                                            hosts, network->policy());
        network->fetch(QStringLiteral("p"), hosts, *first.request, &owner, [&, next, second](const FetchAnswer &) {
            network->fetch(QStringLiteral("p"), hosts, next, &owner, [second](const FetchAnswer &answer) {
                ++second->calls;
                second->answer = answer;
            });
        });
        QTRY_COMPARE(second->calls, 1);
        QCOMPARE(second->answer.status, 200);
    }

    void destroyingTheNetworkCallsNothing()
    {
        server->handler = [](const Received &) {};
        QObject owner;
        QList<std::shared_ptr<Result>> results;
        for (int i = 0; i < 6; ++i)
            results.append(get(QStringLiteral("/hold?n=%1").arg(i), &owner));
        QTRY_COMPARE(server->received.size(), 4);
        network.reset();
        for (const Received &request : std::as_const(server->received))
            respond(request.socket, 200, {}, "late");
        QTest::qWait(200);
        for (const auto &result : std::as_const(results))
            QCOMPARE(result->calls, 0);
    }
};

QTEST_GUILESS_MAIN(TestPluginNetwork)
#include "tst_plugin_network.moc"
