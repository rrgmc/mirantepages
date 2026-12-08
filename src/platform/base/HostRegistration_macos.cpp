#include "platform/base/HostRegistrationSystem.h"

#include <QDir>

namespace mirantepages::platform::hostregistration {

QString defaultManifestFolder()
{
    return QDir::homePath() + QStringLiteral("/Library/Application Support/Google/Chrome/NativeMessagingHosts");
}

} // namespace mirantepages::platform::hostregistration
