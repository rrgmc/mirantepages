// macOS and Linux: Chrome reads a host's manifest from a folder, with no
// registry.
#include "platform/base/HostRegistrationSystem.h"

namespace mirantepages::platform::hostregistration {

bool pathsIgnoreCase() { return false; }

QString registryKey(const QString &, const QString &) { return {}; }

QString foundManifestPath(const QString &, const QString &manifestPath) { return manifestPath; }

bool writeRegistryKey(const QString &, const QString &, QString *) { return true; }

bool deleteRegistryKey(const QString &, QString *) { return true; }

} // namespace mirantepages::platform::hostregistration
