// Tests HostRelay against a fake app server on a unique name: appStatus on
// connect, once on failure and on disconnect; connecting again after the
// retry interval; relaying both ways; appNotRunning while disconnected;
// startApp when connected, started by a fake launcher, a launcher that
// fails, and the time limit; lines above Chrome's limit; bad JSON dropped.
// The relay's intervals are short, so the tests run quickly.
#include "host/HostRelay.h"
#include "host/NativeFraming.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QUuid>

using namespace mirantepages;

namespace {

QString uniqueName()
{
    return QStringLiteral("mp-relay-") + QUuid::createUuid().toString(QUuid::Id128).left(16);
}

QByteArray json(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// The messages the relay gave to Chrome so far.
QList<QJsonObject> messages(const QSignalSpy &spy)
{
    QList<QJsonObject> result;
    for (const QList<QVariant> &arguments : spy)
        result.append(QJsonDocument::fromJson(arguments.at(0).toByteArray()).object());
    return result;
}

QList<QJsonObject> ofType(const QSignalSpy &spy, const QString &type)
{
    QList<QJsonObject> result;
    for (const QJsonObject &message : messages(spy)) {
        if (message.value(QLatin1String("type")).toString() == type)
            result.append(message);
    }
    return result;
}

// The appStatus values, in order.
QList<bool> statuses(const QSignalSpy &spy)
{
    QList<bool> result;
    for (const QJsonObject &message : ofType(spy, QStringLiteral("appStatus")))
        result.append(message.value(QLatin1String("running")).toBool());
    return result;
}

// The app's server, as far as the host sees it: lines in, lines out.
class FakeApp : public QObject {
public:
    explicit FakeApp(const QString &name) : m_name(name)
    {
        connect(&m_server, &QLocalServer::newConnection, this, [this] {
            while (QLocalSocket *client = m_server.nextPendingConnection()) {
                m_clients.append(client);
                ++m_connections;
                connect(client, &QLocalSocket::readyRead, this, [this, client] {
                    m_decoder.append(client->readAll());
                    QByteArray line;
                    while (m_decoder.next(&line))
                        m_lines.append(line);
                });
                connect(client, &QLocalSocket::disconnected, this, [this, client] {
                    m_clients.removeAll(client);
                    client->deleteLater();
                });
            }
        });
    }

    // The server deletes its sockets when it is destroyed, after m_clients and
    // the other members their handlers use. On Unix, a socket still emits
    // disconnected while it closes in its destructor, so the handlers are cut
    // off first.
    ~FakeApp() override
    {
        m_server.disconnect(this);
        const QList<QLocalSocket *> sockets = m_server.findChildren<QLocalSocket *>();
        for (QLocalSocket *socket : sockets)
            socket->disconnect(this);
    }

    bool listen()
    {
        QLocalServer::removeServer(m_name);
        return m_server.listen(m_name);
    }
    void close() { m_server.close(); }

    // Writes one line to the latest connection.
    void send(const QByteArray &bytes)
    {
        QLocalSocket *client = m_clients.last();
        client->write(bytes);
        client->flush();
    }
    // Ends every connection, as an app that quits.
    void dropClients()
    {
        const QList<QLocalSocket *> clients = m_clients;
        for (QLocalSocket *client : clients)
            client->disconnectFromServer();
    }

    int connections() const { return m_connections; }
    int clientCount() const { return static_cast<int>(m_clients.size()); }
    const QList<QByteArray> &lines() const { return m_lines; }

private:
    QString m_name;
    QLocalServer m_server;
    QList<QLocalSocket *> m_clients;
    framing::LineDecoder m_decoder;
    QList<QByteArray> m_lines;
    int m_connections = 0;
};

// A relay with short intervals and a launcher that must not run unless a
// test sets one.
void shorten(HostRelay &relay)
{
    relay.setRetryInterval(100);
    relay.setStartPollInterval(30);
    relay.setStartTimeout(5000);
    relay.setLauncher([] {
        QTest::qFail("the launcher was not expected to run", __FILE__, __LINE__);
        return false;
    });
}

QByteArray request(const char *type, const char *id)
{
    return json(QJsonObject{{QStringLiteral("type"), QString::fromLatin1(type)},
                            {QStringLiteral("id"), QString::fromLatin1(id)}});
}

} // namespace

class TestHostRelay : public QObject {
    Q_OBJECT
private slots:
    void appStatusOnConnect()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        QVERIFY(!relay.isConnected());
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(statuses(toChrome), QList<bool>{true});
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), QByteArray(R"({"running":true,"type":"appStatus"})"));
        QTRY_COMPARE(app.connections(), 1);
    }

    void appStatusOnceWhenTheAppIsMissing()
    {
        HostRelay relay(uniqueName());
        shorten(relay);
        relay.setRetryInterval(20);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});
        // Many failed attempts later, still once.
        QTest::qWait(300);
        QCOMPARE(statuses(toChrome), QList<bool>{false});
        QCOMPARE(toChrome.count(), 1);
        QVERIFY(!relay.isConnected());
    }

    void connectsAgainAfterTheInterval()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        HostRelay relay(name);
        shorten(relay);
        relay.setRetryInterval(600);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});
        QElapsedTimer elapsed;
        elapsed.start();
        QVERIFY(app.listen());
        // Not before the interval...
        QTest::qWait(250);
        QVERIFY(!relay.isConnected());
        // ...but after it.
        QTRY_VERIFY_WITH_TIMEOUT(relay.isConnected(), 3000);
        QVERIFY(elapsed.elapsed() >= 300);
        QTRY_COMPARE(statuses(toChrome), (QList<bool>{false, true}));
    }

    void disconnectReportsAndConnectsAgain()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(app.clientCount(), 1);

        // The app quits.
        app.close();
        app.dropClients();
        QTRY_VERIFY(!relay.isConnected());
        QTRY_COMPARE(statuses(toChrome), (QList<bool>{true, false}));
        QTest::qWait(250);
        QCOMPARE(statuses(toChrome), (QList<bool>{true, false}));

        // It starts again.
        QVERIFY(app.listen());
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(statuses(toChrome), (QList<bool>{true, false, true}));
        QTRY_COMPARE(app.connections(), 2);
    }

    void relaysBothWays()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(app.clientCount(), 1);

        // Chrome to the app, as lines, unchanged.
        const QByteArray hello = R"({"type":"hello","id":"ext-1","protocol":1,"extensionVersion":"0.1.0"})";
        relay.fromChrome(hello);
        relay.fromChrome(request("listDestinations", "ext-2"));
        QTRY_COMPARE(app.lines().size(), 2);
        QCOMPARE(app.lines().at(0), hello);
        QCOMPARE(app.lines().at(1), request("listDestinations", "ext-2"));

        // JSON with newlines between its parts stays one line.
        relay.fromChrome("{\n  \"type\": \"listDestinations\",\n  \"id\": \"ext-3\",\n  \"text\": \"a\\nb\"\n}");
        QTRY_COMPARE(app.lines().size(), 3);
        const QJsonObject third = QJsonDocument::fromJson(app.lines().at(2)).object();
        QCOMPARE(third.value(QLatin1String("id")).toString(), QStringLiteral("ext-3"));
        QCOMPARE(third.value(QLatin1String("text")).toString(), QStringLiteral("a\nb"));

        // The app to Chrome, unchanged, two lines in one write.
        const QByteArray answer = R"({"type":"hello","replyTo":"ext-1","protocol":1})";
        const QByteArray openTabs = R"({"type":"openTabs","id":"app-1","urls":["https://a.example/"]})";
        toChrome.clear();
        app.send(answer + '\n' + openTabs + '\n');
        QTRY_COMPARE(toChrome.count(), 2);
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), answer);
        QCOMPARE(toChrome.at(1).at(0).toByteArray(), openTabs);

        // A line split across writes.
        toChrome.clear();
        app.send("{\"type\":\"workspace");
        QTest::qWait(50);
        QCOMPARE(toChrome.count(), 0);
        app.send("Changed\"}\n");
        QTRY_COMPARE(toChrome.count(), 1);
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), QByteArray(R"({"type":"workspaceChanged"})"));
    }

    void appNotRunningForRequests()
    {
        HostRelay relay(uniqueName());
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});
        toChrome.clear();

        relay.fromChrome(request("listDestinations", "ext-7"));
        QCOMPARE(toChrome.count(), 1);
        const QJsonObject error = messages(toChrome).at(0);
        QCOMPARE(error.value(QLatin1String("type")).toString(), QStringLiteral("error"));
        QCOMPARE(error.value(QLatin1String("replyTo")).toString(), QStringLiteral("ext-7"));
        QCOMPARE(error.value(QLatin1String("code")).toString(), QStringLiteral("appNotRunning"));
        QVERIFY(!error.value(QLatin1String("message")).toString().isEmpty());

        // A number id passes through as it is.
        relay.fromChrome(R"({"type":"hello","id":12})");
        QCOMPARE(toChrome.count(), 2);
        QCOMPARE(messages(toChrome).at(1).value(QLatin1String("replyTo")).toInt(), 12);

        // A message without an id is not a request, and is dropped.
        relay.fromChrome(R"({"type":"opened","replyTo":"app-1"})");
        QCOMPARE(toChrome.count(), 2);
    }

    void startAppWhenConnected()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);   // the launcher must not run
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        toChrome.clear();

        relay.fromChrome(request("startApp", "ext-4"));
        QCOMPARE(toChrome.count(), 1);
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), QByteArray(R"({"replyTo":"ext-4","running":true,"type":"startApp"})"));
        // startApp does not reach the app.
        QTest::qWait(50);
        QVERIFY(app.lines().isEmpty());
    }

    void startAppStartsTheApp()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        HostRelay relay(name);
        shorten(relay);
        // Long enough that only the start's polling connects in time.
        relay.setRetryInterval(60000);
        int launched = 0;
        relay.setLauncher([&app, &launched] {
            ++launched;
            // The app takes a while to listen.
            QTimer::singleShot(200, &app, [&app] { QVERIFY(app.listen()); });
            return true;
        });
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});

        QElapsedTimer elapsed;
        elapsed.start();
        relay.fromChrome(request("startApp", "ext-5"));
        // A second request while the app starts waits for the same start.
        relay.fromChrome(request("startApp", "ext-6"));
        QCOMPARE(launched, 1);
        QVERIFY(ofType(toChrome, QStringLiteral("startApp")).isEmpty());

        QTRY_COMPARE_WITH_TIMEOUT(ofType(toChrome, QStringLiteral("startApp")).size(), 2, 3000);
        QVERIFY(elapsed.elapsed() < 3000);
        const QList<QJsonObject> answers = ofType(toChrome, QStringLiteral("startApp"));
        QCOMPARE(answers.at(0).value(QLatin1String("replyTo")).toString(), QStringLiteral("ext-5"));
        QCOMPARE(answers.at(1).value(QLatin1String("replyTo")).toString(), QStringLiteral("ext-6"));
        QVERIFY(answers.at(0).value(QLatin1String("running")).toBool());
        QVERIFY(answers.at(1).value(QLatin1String("running")).toBool());
        QVERIFY(relay.isConnected());
        QCOMPARE(statuses(toChrome), (QList<bool>{false, true}));
        // Polling stopped with the answer: the start timer does not answer again.
        QTest::qWait(100);
        QCOMPARE(ofType(toChrome, QStringLiteral("startApp")).size(), 2);
    }

    void startAppWhenTheLauncherFails()
    {
        HostRelay relay(uniqueName());
        shorten(relay);
        int launched = 0;
        relay.setLauncher([&launched] {
            ++launched;
            return false;
        });
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});
        toChrome.clear();

        relay.fromChrome(request("startApp", "ext-8"));
        QCOMPARE(launched, 1);
        QCOMPARE(toChrome.count(), 1);
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), QByteArray(R"({"replyTo":"ext-8","running":false,"type":"startApp"})"));

        // The next request tries again.
        relay.fromChrome(request("startApp", "ext-9"));
        QCOMPARE(launched, 2);
        QCOMPARE(toChrome.count(), 2);
    }

    void startAppTimesOut()
    {
        HostRelay relay(uniqueName());
        shorten(relay);
        relay.setStartTimeout(300);
        int launched = 0;
        relay.setLauncher([&launched] {
            ++launched;
            return true;   // but the app never listens
        });
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_COMPARE(statuses(toChrome), QList<bool>{false});

        QElapsedTimer elapsed;
        elapsed.start();
        relay.fromChrome(request("startApp", "ext-10"));
        QTRY_COMPARE_WITH_TIMEOUT(ofType(toChrome, QStringLiteral("startApp")).size(), 1, 3000);
        QVERIFY(elapsed.elapsed() >= 250);
        const QJsonObject answer = ofType(toChrome, QStringLiteral("startApp")).at(0);
        QCOMPARE(answer.value(QLatin1String("replyTo")).toString(), QStringLiteral("ext-10"));
        QVERIFY(!answer.value(QLatin1String("running")).toBool());
        // Many failed polls, still one appStatus.
        QCOMPARE(statuses(toChrome), QList<bool>{false});

        // After the time limit, a new request launches again.
        relay.fromChrome(request("startApp", "ext-11"));
        QCOMPARE(launched, 2);
    }

    void linesAboveChromesLimit()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(app.clientCount(), 1);
        toChrome.clear();

        const QString big(static_cast<qsizetype>(framing::kMaxToChrome), QLatin1Char('x'));
        // With a replyTo: Chrome gets tooLarge instead.
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a message from the app above Chrome's limit");
        app.send(json(QJsonObject{{QStringLiteral("type"), QStringLiteral("listDestinations")},
                                  {QStringLiteral("replyTo"), QStringLiteral("ext-12")},
                                  {QStringLiteral("big"), big}})
                 + '\n');
        QTRY_COMPARE(toChrome.count(), 1);
        const QJsonObject error = messages(toChrome).at(0);
        QCOMPARE(error.value(QLatin1String("type")).toString(), QStringLiteral("error"));
        QCOMPARE(error.value(QLatin1String("replyTo")).toString(), QStringLiteral("ext-12"));
        QCOMPARE(error.value(QLatin1String("code")).toString(), QStringLiteral("tooLarge"));

        // Without one: dropped. The connection carries on.
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a message from the app above Chrome's limit");
        app.send(json(QJsonObject{{QStringLiteral("type"), QStringLiteral("openTabs")},
                                  {QStringLiteral("big"), big}})
                 + '\n');
        app.send(R"({"type":"workspaceChanged"})" "\n");
        QTRY_COMPARE(toChrome.count(), 2);
        QCOMPARE(toChrome.at(1).at(0).toByteArray(), QByteArray(R"({"type":"workspaceChanged"})"));
        QVERIFY(relay.isConnected());

        // Exactly at the limit passes.
        const QByteArray head = "{\"type\":\"x\",\"pad\":\"";
        const QByteArray tail = "\"}";
        const QByteArray atLimit = head
            + QByteArray(static_cast<qsizetype>(framing::kMaxToChrome) - head.size() - tail.size(), 'y') + tail;
        QCOMPARE(atLimit.size(), static_cast<qsizetype>(framing::kMaxToChrome));
        app.send(atLimit + '\n');
        QTRY_COMPARE(toChrome.count(), 3);
        QCOMPARE(toChrome.at(2).at(0).toByteArray(), atLimit);
    }

    void badJsonIsDropped()
    {
        const QString name = uniqueName();
        FakeApp app(name);
        QVERIFY(app.listen());
        HostRelay relay(name);
        shorten(relay);
        QSignalSpy toChrome(&relay, &HostRelay::toChrome);
        relay.start();
        QTRY_VERIFY(relay.isConnected());
        QTRY_COMPARE(app.clientCount(), 1);
        toChrome.clear();

        // From Chrome.
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a message from Chrome that is not a JSON object");
        relay.fromChrome("not json");
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a message from Chrome that is not a JSON object");
        relay.fromChrome("[1,2]");
        relay.fromChrome(request("listDestinations", "ext-13"));
        QTRY_COMPARE(app.lines().size(), 1);
        QCOMPARE(app.lines().at(0), request("listDestinations", "ext-13"));
        QCOMPARE(toChrome.count(), 0);

        // From the app.
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a line from the app that is not a JSON object");
        QTest::ignoreMessage(QtWarningMsg, "mirantepages-host: dropped a line from the app that is not a JSON object");
        app.send("garbage\n\"string\"\n{\"type\":\"workspaceChanged\"}\n");
        QTRY_COMPARE(toChrome.count(), 1);
        QCOMPARE(toChrome.at(0).at(0).toByteArray(), QByteArray(R"({"type":"workspaceChanged"})"));
        QVERIFY(relay.isConnected());
    }
};

QTEST_GUILESS_MAIN(TestHostRelay)
#include "tst_host_relay.moc"
