#include "bridge/ExtensionServer.h"

#include "bridge/Protocol.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "host/ExtensionNames.h"
#include "host/NativeFraming.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLocalServer>
#include <QLocalSocket>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace mirantepages {

namespace {

// How long listen() waits for another server to answer on the name.
constexpr int kProbeMs = 500;

QByteArray line(const QJsonObject &message)
{
    return framing::frameLine(QJsonDocument(message).toJson(QJsonDocument::Compact));
}

} // namespace

struct ExtensionServer::Private {
    Private(Model &model, DeviceSettings &settings) : handler(model, settings) {}

    // One connection from a host.
    struct Connection {
        QLocalSocket *socket = nullptr;   // a child of the server
        framing::LineDecoder decoder;
        ConnectionInfo info;
        // When its latest hello made it count as the extension; 0 if never.
        std::uint64_t helloSerial = 0;
        bool isExtension() const { return info.helloDone && !info.mismatch(); }
    };

    ProtocolHandler handler;
    std::unique_ptr<QLocalServer> server;
    std::vector<std::unique_ptr<Connection>> connections;
    std::uint64_t helloCounter = 0;
    int openTabsCounter = 0;
    bool connected = false;

    Connection *find(const QLocalSocket *socket) const
    {
        for (const auto &connection : connections) {
            if (connection->socket == socket)
                return connection.get();
        }
        return nullptr;
    }

    // The connection that most recently said hello with the app's protocol.
    Connection *latestExtension() const
    {
        Connection *latest = nullptr;
        for (const auto &connection : connections) {
            if (connection->isExtension() && (!latest || connection->helloSerial > latest->helloSerial))
                latest = connection.get();
        }
        return latest;
    }

    void send(Connection &connection, const QJsonObject &message)
    {
        connection.socket->write(line(message));
    }

    void closeAll()
    {
        for (const auto &connection : connections) {
            QObject::disconnect(connection->socket, nullptr, nullptr, nullptr);
            connection->socket->abort();
            connection->socket->deleteLater();
        }
        connections.clear();
        server.reset();
    }
};

ExtensionServer::ExtensionServer(Model &model, DeviceSettings &settings, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(model, settings))
{
    connect(&d->handler, &ProtocolHandler::openInAppRequested, this, &ExtensionServer::openInAppRequested);
    const auto tellWorkspaceChanged = [this] {
        const QJsonObject event{{QStringLiteral("type"), QStringLiteral("workspaceChanged")}};
        for (const auto &connection : d->connections) {
            if (connection->info.helloDone)
                d->send(*connection, event);
        }
    };
    connect(&model, &Model::modelReset, this, tellWorkspaceChanged);
    connect(&model, &Model::workspaceChanged, this, tellWorkspaceChanged);
}

ExtensionServer::~ExtensionServer()
{
    // The sockets' signals must not reach this half-destroyed object.
    d->closeAll();
}

ProtocolHandler &ExtensionServer::handler() { return d->handler; }

void ExtensionServer::setStore(const Store *store) { d->handler.setStore(store); }

bool ExtensionServer::listen(const QString &name)
{
    const bool wasConnected = d->connected;
    d->closeAll();
    d->connected = false;
    if (wasConnected)
        emit extensionConnectedChanged(false);

    const QString chosen = name.isEmpty() ? extension::serverName() : name;
    if (chosen.isEmpty())
        return false;

    // Another instance that answers keeps the name. Asking before listening
    // also covers a system where listening on a name in use succeeds.
    {
        QLocalSocket probe;
        probe.connectToServer(chosen);
        if (probe.waitForConnected(kProbeMs)) {
            probe.abort();
            return false;
        }
        probe.abort();
    }

    auto server = std::make_unique<QLocalServer>();
    server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!server->listen(chosen)) {
        if (server->serverError() != QAbstractSocket::AddressInUseError)
            return false;
        // Nothing answered, so the name is left over from an app that quit
        // without closing it.
        QLocalServer::removeServer(chosen);
        if (!server->listen(chosen))
            return false;
    }

    connect(server.get(), &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = d->server->nextPendingConnection()) {
            auto added = std::make_unique<Private::Connection>();
            added->socket = socket;
            d->connections.push_back(std::move(added));

            connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
                Private::Connection *connection = d->find(socket);
                if (!connection)
                    return;
                connection->decoder.append(socket->readAll());
                QByteArray bytes;
                while (connection->decoder.next(&bytes)) {
                    QJsonParseError error;
                    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
                    if (error.error != QJsonParseError::NoError || !document.isObject())
                        continue;
                    const QJsonObject message = document.object();
                    const QJsonObject answer = d->handler.handle(message, connection->info);
                    if (message.value(QStringLiteral("type")).toString() == QLatin1String("hello")
                        && answer.value(QStringLiteral("type")).toString() == QLatin1String("hello"))
                        connection->helloSerial = ++d->helloCounter;
                    if (!answer.isEmpty())
                        d->send(*connection, answer);
                    const bool connected = d->latestExtension() != nullptr;
                    if (connected != d->connected) {
                        d->connected = connected;
                        emit extensionConnectedChanged(connected);
                    }
                    // A slot of a signal above may have closed the connection.
                    connection = d->find(socket);
                    if (!connection)
                        return;
                }
                if (connection->decoder.failed())
                    socket->abort();
            });
            connect(socket, &QLocalSocket::disconnected, this, [this, socket] {
                const auto it = std::find_if(d->connections.begin(), d->connections.end(),
                                             [socket](const auto &connection) { return connection->socket == socket; });
                if (it == d->connections.end())
                    return;
                d->connections.erase(it);
                socket->deleteLater();
                const bool connected = d->latestExtension() != nullptr;
                if (connected != d->connected) {
                    d->connected = connected;
                    emit extensionConnectedChanged(connected);
                }
            });
        }
    });
    d->server = std::move(server);
    return true;
}

bool ExtensionServer::isListening() const { return d->server && d->server->isListening(); }

QString ExtensionServer::serverName() const { return isListening() ? d->server->serverName() : QString(); }

bool ExtensionServer::extensionConnected() const { return d->connected; }

void ExtensionServer::openTabs(const QList<QUrl> &urls, const QString &groupName, const QString &colour)
{
    Private::Connection *connection = d->latestExtension();
    if (!connection || urls.isEmpty())
        return;
    QJsonArray list;
    for (const QUrl &url : urls)
        list.append(url.toString());
    QJsonObject message{
        {QStringLiteral("type"), QStringLiteral("openTabs")},
        {QStringLiteral("id"), QStringLiteral("app-%1").arg(++d->openTabsCounter)},
        {QStringLiteral("urls"), list},
    };
    if (!groupName.isEmpty()) {
        message.insert(QStringLiteral("group"),
                       QJsonObject{
                           {QStringLiteral("name"), groupName},
                           {QStringLiteral("colour"),
                            tabgroupcolours::isKnown(colour) ? colour : QStringLiteral("grey")},
                       });
    }
    d->send(*connection, message);
}

QString ExtensionServer::extensionVersion() const
{
    const Private::Connection *connection = d->latestExtension();
    return connection ? connection->info.extensionVersion : QString();
}

} // namespace mirantepages
