#include "bridge/ExtensionServer.h"

#include "bridge/Protocol.h"

// T0 stub: task T2 implements this file.

namespace mirantepages {

struct ExtensionServer::Private {
    Private(Model &model, DeviceSettings &settings) : handler(model, settings) {}
    ProtocolHandler handler;
};

ExtensionServer::ExtensionServer(Model &model, DeviceSettings &settings, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(model, settings))
{
    connect(&d->handler, &ProtocolHandler::openInAppRequested, this, &ExtensionServer::openInAppRequested);
}
ExtensionServer::~ExtensionServer() = default;
ProtocolHandler &ExtensionServer::handler() { return d->handler; }
void ExtensionServer::setStore(const Store *store) { d->handler.setStore(store); }
bool ExtensionServer::listen(const QString &) { return false; }
bool ExtensionServer::isListening() const { return false; }
QString ExtensionServer::serverName() const { return {}; }
bool ExtensionServer::extensionConnected() const { return false; }
void ExtensionServer::openTabs(const QList<QUrl> &, const QString &, const QString &) {}
QString ExtensionServer::extensionVersion() const { return {}; }

} // namespace mirantepages
