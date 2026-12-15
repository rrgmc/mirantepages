// Tests ExtensionServer with QLocalSocket clients on a unique name: requests
// and answers as lines, two requests in one write and one split across
// writes, bad lines dropped, extensionConnected() after a hello with the
// app's protocol and not after one with another, openTabs to the latest
// such connection with and without a group, answers to openTabs dropped,
// workspaceChanged on a reset and a workspace change to connections that
// said hello, openInAppRequested passed on, a second server refused while
// the first listens, and a stale name taken.
#include "bridge/ExtensionServer.h"

#include "bridge/Protocol.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <vector>

using namespace mirantepages;

namespace {

const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString docsId = QStringLiteral("d0000000-0000-4000-8000-000000000001");

constexpr int kTimeout = 5000;

ModelData fixture(const QString &workspaceName = QStringLiteral("Office"))
{
    ModelData data;
    data.workspace.id = QStringLiteral("10000000-0000-4000-8000-000000000001");
    data.workspace.name = workspaceName;
    Group group;
    group.id = QStringLiteral("a0000000-0000-4000-8000-000000000001");
    group.name = QStringLiteral("Work");
    Project project;
    project.id = QStringLiteral("b0000000-0000-4000-8000-000000000001");
    project.groupId = group.id;
    project.name = QStringLiteral("Backend");
    Task task;
    task.id = taskId;
    task.projectId = project.id;
    task.title = QStringLiteral("Login");
    TabGroup docs;
    docs.id = docsId;
    docs.name = QStringLiteral("Docs");
    task.tabGroups.push_back(docs);
    data.groups.push_back(group);
    data.projects.push_back(project);
    data.tasks.push_back(task);
    return data;
}

QByteArray line(const QJsonObject &message)
{
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

QJsonObject hello(const QString &id, int protocolVersion = 1, const QString &version = QStringLiteral("0.1.0"))
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("hello")},
                       {QStringLiteral("id"), id},
                       {QStringLiteral("protocol"), protocolVersion},
                       {QStringLiteral("extensionVersion"), version}};
}

QJsonObject request(const QString &type, const QString &id, const QJsonObject &fields = {})
{
    QJsonObject result = fields;
    result.insert(QStringLiteral("type"), type);
    result.insert(QStringLiteral("id"), id);
    return result;
}

// A host's end: collects the lines the server writes.
class Client : public QObject {
public:
    explicit Client(const QString &name)
    {
        connect(&socket, &QLocalSocket::readyRead, this, [this] {
            buffer += socket.readAll();
            qsizetype end;
            while ((end = buffer.indexOf('\n')) >= 0) {
                messages.push_back(QJsonDocument::fromJson(buffer.left(end)).object());
                buffer.remove(0, end + 1);
            }
        });
        socket.connectToServer(name);
    }

    bool waitConnected()
    {
        return QTest::qWaitFor([this] { return socket.state() == QLocalSocket::ConnectedState; }, kTimeout);
    }

    void send(const QByteArray &bytes)
    {
        socket.write(bytes);
        socket.flush();
    }

    // Waits for the count of messages to reach count.
    bool waitFor(std::size_t count)
    {
        return QTest::qWaitFor([this, count] { return messages.size() >= count; }, kTimeout);
    }

    QLocalSocket socket;
    QByteArray buffer;
    std::vector<QJsonObject> messages;
};

} // namespace

class TestExtensionServer : public QObject {
    Q_OBJECT

    QTemporaryDir dir;
    int nameCount = 0;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<Model> model;
    std::unique_ptr<ExtensionServer> server;
    QString name;

    QString uniqueName()
    {
        return QStringLiteral("mp-test-%1-%2").arg(QCoreApplication::applicationPid()).arg(++nameCount);
    }

    // A client that said hello with protocolVersion and got its answer.
    std::unique_ptr<Client> helloClient(int protocolVersion = 1, const QString &version = QStringLiteral("0.1.0"))
    {
        auto client = std::make_unique<Client>(name);
        if (!client->waitConnected())
            return nullptr;
        client->send(line(hello(QStringLiteral("ext-1"), protocolVersion, version)));
        if (!client->waitFor(1))
            return nullptr;
        client->messages.clear();
        return client;
    }

private slots:
    void init()
    {
        QVERIFY(dir.isValid());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings-%1.ini").arg(nameCount)));
        model = std::make_unique<Model>();
        model->reset(fixture());
        server = std::make_unique<ExtensionServer>(*model, *settings);
        server->handler().setWorkspaceDir(dir.filePath(QStringLiteral("workspace")));
        name = uniqueName();
        QVERIFY(server->listen(name));
    }

    void cleanup()
    {
        server.reset();
        model.reset();
        settings.reset();
    }

    void listening()
    {
        QVERIFY(server->isListening());
        QCOMPARE(server->serverName(), name);
        QVERIFY(!server->extensionConnected());
        QVERIFY(server->extensionVersion().isEmpty());

        Model otherModel;
        ExtensionServer idle(otherModel, *settings);
        QVERIFY(!idle.isListening());
        QVERIFY(idle.serverName().isEmpty());
    }

    void requestAndAnswer()
    {
        Client client(name);
        QVERIFY(client.waitConnected());
        client.send(line(request(QStringLiteral("startApp"), QStringLiteral("ext-1"))));
        QVERIFY(client.waitFor(1));
        QCOMPARE(client.messages.at(0), (QJsonObject{{QStringLiteral("type"), QStringLiteral("startApp")},
                                                     {QStringLiteral("replyTo"), QStringLiteral("ext-1")},
                                                     {QStringLiteral("running"), true}}));
        // The line is compact JSON and ends with a newline.
        QVERIFY(client.buffer.isEmpty());
    }

    void twoRequestsInOneWriteAndOneSplit()
    {
        Client client(name);
        QVERIFY(client.waitConnected());
        client.send(line(request(QStringLiteral("startApp"), QStringLiteral("ext-1")))
                    + line(request(QStringLiteral("listDestinations"), QStringLiteral("ext-2"))));
        QVERIFY(client.waitFor(2));
        QCOMPARE(client.messages.at(0).value(QStringLiteral("replyTo")).toString(), QStringLiteral("ext-1"));
        QCOMPARE(client.messages.at(1).value(QStringLiteral("replyTo")).toString(), QStringLiteral("ext-2"));
        QCOMPARE(client.messages.at(1).value(QStringLiteral("groups")).toArray().size(), qsizetype(1));

        const QByteArray bytes = line(request(QStringLiteral("startApp"), QStringLiteral("ext-3")));
        client.send(bytes.left(5));
        QTest::qWait(50);
        QCOMPARE(client.messages.size(), std::size_t(2));
        client.send(bytes.mid(5));
        QVERIFY(client.waitFor(3));
        QCOMPARE(client.messages.at(2).value(QStringLiteral("replyTo")).toString(), QStringLiteral("ext-3"));
    }

    // Lines that are not JSON objects are dropped, and the connection goes on.
    void badLinesDropped()
    {
        Client client(name);
        QVERIFY(client.waitConnected());
        client.send("not json\n[1, 2]\n\n\"text\"\n"
                    + line(QJsonObject{{QStringLiteral("type"), QStringLiteral("startApp")}})
                    + line(request(QStringLiteral("startApp"), QStringLiteral("ext-9"))));
        QVERIFY(client.waitFor(1));
        QTest::qWait(50);
        QCOMPARE(client.messages.size(), std::size_t(1));
        QCOMPARE(client.messages.at(0).value(QStringLiteral("replyTo")).toString(), QStringLiteral("ext-9"));
        QCOMPARE(client.socket.state(), QLocalSocket::ConnectedState);
    }

    void extensionConnectedAfterHello()
    {
        QSignalSpy changed(server.get(), &ExtensionServer::extensionConnectedChanged);
        auto mismatched = helloClient(2, QStringLiteral("9.0.0"));
        QVERIFY(mismatched);
        QVERIFY(!server->extensionConnected());
        QCOMPARE(changed.count(), 0);

        auto extension = helloClient(1, QStringLiteral("0.1.0"));
        QVERIFY(extension);
        QVERIFY(server->extensionConnected());
        QCOMPARE(server->extensionVersion(), QStringLiteral("0.1.0"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toBool(), true);

        // A second extension connection: still connected, its version wins.
        auto later = helloClient(1, QStringLiteral("0.2.0"));
        QVERIFY(later);
        QCOMPARE(server->extensionVersion(), QStringLiteral("0.2.0"));
        QCOMPARE(changed.count(), 1);

        later.reset();
        QTRY_COMPARE_WITH_TIMEOUT(server->extensionVersion(), QStringLiteral("0.1.0"), kTimeout);
        QVERIFY(server->extensionConnected());

        extension.reset();
        QTRY_VERIFY_WITH_TIMEOUT(!server->extensionConnected(), kTimeout);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changed.at(1).at(0).toBool(), false);
        QVERIFY(server->extensionVersion().isEmpty());
    }

    // A connection that says hello again with another protocol stops counting.
    void helloWithAnotherProtocolStopsCounting()
    {
        auto client = helloClient(1);
        QVERIFY(client);
        QVERIFY(server->extensionConnected());
        client->send(line(hello(QStringLiteral("ext-2"), 2)));
        QTRY_VERIFY_WITH_TIMEOUT(!server->extensionConnected(), kTimeout);
        client->send(line(request(QStringLiteral("listDestinations"), QStringLiteral("ext-3"))));
        QVERIFY(client->waitFor(2));
        QCOMPARE(client->messages.at(1).value(QStringLiteral("code")).toString(),
                 QLatin1String(protocol::kProtocolMismatch));
    }

    void openTabsGoesToTheLatestExtension()
    {
        // Without an extension, nothing is sent.
        auto plain = std::make_unique<Client>(name);
        QVERIFY(plain->waitConnected());
        const QList<QUrl> urls{QUrl(QStringLiteral("https://one.example/")), QUrl(QStringLiteral("http://two.example/a?b=1"))};
        server->openTabs(urls, QStringLiteral("Work"), QStringLiteral("blue"));

        auto first = helloClient();
        auto mismatched = helloClient(2);
        auto second = helloClient();
        QVERIFY(first && mismatched && second);

        server->openTabs(urls, QStringLiteral("Work"), QStringLiteral("blue"));
        QVERIFY(second->waitFor(1));
        const QJsonObject message = second->messages.at(0);
        QCOMPARE(message.value(QStringLiteral("type")).toString(), QStringLiteral("openTabs"));
        const QString firstId = message.value(QStringLiteral("id")).toString();
        QVERIFY(firstId.startsWith(QStringLiteral("app-")));
        QCOMPARE(message.value(QStringLiteral("urls")).toArray(),
                 (QJsonArray{QStringLiteral("https://one.example/"), QStringLiteral("http://two.example/a?b=1")}));
        QCOMPARE(message.value(QStringLiteral("group")).toObject(),
                 (QJsonObject{{QStringLiteral("name"), QStringLiteral("Work")}, {QStringLiteral("colour"), QStringLiteral("blue")}}));

        // A single page has no group; a "#rrggbb" colour goes as the nearest Chrome colour.
        server->openTabs({QUrl(QStringLiteral("https://three.example/"))}, QString(), QString());
        server->openTabs(urls, QStringLiteral("Odd"), QStringLiteral("#ff0000"));
        QVERIFY(second->waitFor(3));
        QVERIFY(!second->messages.at(1).contains(QStringLiteral("group")));
        QVERIFY(second->messages.at(1).value(QStringLiteral("id")).toString() != firstId);
        QCOMPARE(second->messages.at(2).value(QStringLiteral("group")).toObject().value(QStringLiteral("colour")).toString(),
                 QStringLiteral("red"));

        // The answer to openTabs is dropped, and the connection goes on.
        second->send(line(QJsonObject{{QStringLiteral("type"), QStringLiteral("openTabs")},
                                      {QStringLiteral("replyTo"), firstId},
                                      {QStringLiteral("opened"), 2}}));
        second->send(line(request(QStringLiteral("startApp"), QStringLiteral("ext-5"))));
        QVERIFY(second->waitFor(4));
        QCOMPARE(second->messages.at(3).value(QStringLiteral("replyTo")).toString(), QStringLiteral("ext-5"));

        // When it leaves, the first extension connection gets them.
        second.reset();
        QTest::qWait(100);
        server->openTabs(urls, QStringLiteral("Work"), QStringLiteral("blue"));
        QVERIFY(first->waitFor(1));
        QCOMPARE(first->messages.at(0).value(QStringLiteral("type")).toString(), QStringLiteral("openTabs"));

        QTest::qWait(50);
        QVERIFY(plain->messages.empty());
        QVERIFY(mismatched->messages.empty());
    }

    // A newer connection with another version becomes the latest without a
    // change of the connected state; the version signal reports it.
    void extensionVersionChanged()
    {
        QSignalSpy versions(server.get(), &ExtensionServer::extensionVersionChanged);
        auto first = helloClient(1, QStringLiteral("0.1.0"));
        QVERIFY(first);
        QTRY_COMPARE(versions.count(), 1);
        QCOMPARE(versions.at(0).at(0).toString(), QStringLiteral("0.1.0"));

        QSignalSpy connected(server.get(), &ExtensionServer::extensionConnectedChanged);
        auto second = helloClient(1, QStringLiteral("0.2.0"));
        QVERIFY(second);
        QTRY_COMPARE(versions.count(), 2);
        QCOMPARE(versions.at(1).at(0).toString(), QStringLiteral("0.2.0"));
        QCOMPARE(server->extensionVersion(), QStringLiteral("0.2.0"));
        QCOMPARE(connected.count(), 0);

        second.reset();
        QTRY_COMPARE(versions.count(), 3);
        QCOMPARE(versions.at(2).at(0).toString(), QStringLiteral("0.1.0"));
        first.reset();
        QTRY_COMPARE(versions.count(), 4);
        QCOMPARE(versions.at(3).at(0).toString(), QString());
    }

    void workspaceChangedToConnectionsThatSaidHello()
    {
        auto silent = std::make_unique<Client>(name);
        QVERIFY(silent->waitConnected());
        auto mismatched = helloClient(2);
        auto extension = helloClient();
        QVERIFY(mismatched && extension);

        const QJsonObject event{{QStringLiteral("type"), QStringLiteral("workspaceChanged")}};
        model->reset(fixture());
        QVERIFY(extension->waitFor(1));
        QVERIFY(mismatched->waitFor(1));
        QCOMPARE(extension->messages.at(0), event);
        QCOMPARE(mismatched->messages.at(0), event);

        WorkspaceInfo info = model->workspace();
        info.name = QStringLiteral("Renamed");
        model->setWorkspace(info);
        QVERIFY(extension->waitFor(2));
        QCOMPARE(extension->messages.at(1), event);

        QTest::qWait(50);
        QVERIFY(silent->messages.empty());
    }

    void openInAppRequestedIsPassedOn()
    {
        QSignalSpy requested(server.get(), &ExtensionServer::openInAppRequested);
        auto client = helloClient();
        QVERIFY(client);
        client->send(line(request(QStringLiteral("openInApp"), QStringLiteral("ext-2"),
                                  {{QStringLiteral("tabGroupId"), docsId}})));
        QVERIFY(client->waitFor(1));
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), docsId);

        QSignalSpy inbox(server.get(), &ExtensionServer::openInboxRequested);
        client->send(line(request(QStringLiteral("openInApp"), QStringLiteral("ext-3"), {{QStringLiteral("inbox"), true}})));
        QVERIFY(client->waitFor(2));
        QCOMPARE(inbox.count(), 1);
    }

    void addItemsChangesTheModel()
    {
        auto client = helloClient();
        QVERIFY(client);
        client->send(line(request(
            QStringLiteral("addItems"), QStringLiteral("ext-2"),
            {{QStringLiteral("target"), QJsonObject{{QStringLiteral("tabGroupId"), docsId}}},
             {QStringLiteral("items"), QJsonArray{QJsonObject{{QStringLiteral("url"), QStringLiteral("https://a.example/")},
                                                              {QStringLiteral("title"), QStringLiteral("A")}}}}})));
        QVERIFY(client->waitFor(1));
        QCOMPARE(client->messages.at(0).value(QStringLiteral("added")), QJsonValue(1));
        QCOMPARE(model->tabGroup(docsId)->items.size(), std::size_t(1));
    }

    // Only the first instance on a computer serves the extension.
    void secondServerRefused()
    {
        Model otherModel;
        ExtensionServer second(otherModel, *settings);
        QVERIFY(!second.listen(name));
        QVERIFY(!second.isListening());
        QVERIFY(second.serverName().isEmpty());

        // The first still serves.
        Client client(name);
        QVERIFY(client.waitConnected());
        client.send(line(request(QStringLiteral("startApp"), QStringLiteral("ext-1"))));
        QVERIFY(client.waitFor(1));

        // Once the first closes, the name can be taken.
        server.reset();
        QVERIFY(second.listen(name));
        QVERIFY(second.isListening());
    }

    // A name left behind by an app that quit without closing it is taken. On
    // macOS and Linux a crash leaves the socket's file behind. Windows names
    // pipes apart from files, so there the file changes nothing and the name
    // is simply free.
    void staleNameTaken()
    {
        const QString stale = uniqueName();
        // A file where the socket would be, as a crash leaves it.
        const QString path = QDir(QDir::tempPath()).filePath(stale);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();

        Model otherModel;
        ExtensionServer taker(otherModel, *settings);
        QVERIFY(taker.listen(stale));
        QVERIFY(taker.isListening());
        Client client(stale);
        QVERIFY(client.waitConnected());
        // On Windows the file is still there.
        QFile::remove(path);
    }
};

QTEST_GUILESS_MAIN(TestExtensionServer)
#include "tst_extension_server.moc"
