#include "bridge/Protocol.h"

#include "host/ExtensionNames.h"

// T0 stub: task T2 implements this file.

namespace mirantepages {

namespace protocol {
QJsonObject errorReply(const QJsonValue &, const QString &, const QString &) { return {}; }
} // namespace protocol

bool ConnectionInfo::mismatch() const { return helloDone && protocol != extension::kProtocol; }

struct ProtocolHandler::Private {};

ProtocolHandler::ProtocolHandler(Model &, DeviceSettings &, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
}
ProtocolHandler::~ProtocolHandler() = default;
void ProtocolHandler::setStore(const Store *) {}
void ProtocolHandler::setWorkspaceDir(const QString &) {}
QJsonObject ProtocolHandler::handle(const QJsonObject &, ConnectionInfo &) { return {}; }

} // namespace mirantepages
