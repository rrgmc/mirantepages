#include "platform/base/HostRegistrationSystem.h"

#include <QStandardPaths>

namespace mirantepages::platform::hostregistration {

QString defaultManifestFolder()
{
    // Chrome keeps its folder under XDG_CONFIG_HOME, ~/.config by default.
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/google-chrome/NativeMessagingHosts");
}

} // namespace mirantepages::platform::hostregistration
