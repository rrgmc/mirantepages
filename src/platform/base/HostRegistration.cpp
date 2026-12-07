#include "platform/base/HostRegistration.h"

// T0 stub: task T3 implements this file.

namespace mirantepages::platform {

HostRegistration::HostRegistration(const QString &hostName, const QString &extensionId, const QString &hostExecutable)
    : m_hostName(hostName), m_extensionId(extensionId), m_hostExecutable(hostExecutable)
{
}

void HostRegistration::setManifestFolder(const QString &folder) { m_manifestFolder = folder; }
void HostRegistration::setRegistryKey(const QString &key) { m_registryKey = key; }
QString HostRegistration::hostName() const { return m_hostName; }
QString HostRegistration::hostExecutable() const { return m_hostExecutable; }
QString HostRegistration::manifestFolder() const { return m_manifestFolder; }
QString HostRegistration::manifestPath() const { return {}; }
QString HostRegistration::registryKey() const { return {}; }
HostRegistration::State HostRegistration::state() const { return State::NoHost; }
QString HostRegistration::registeredPath() const { return {}; }
bool HostRegistration::registerHost(QString *) const { return false; }
bool HostRegistration::unregisterHost(QString *) const { return false; }
QJsonObject HostRegistration::manifest() const { return {}; }
QString HostRegistration::defaultManifestFolder() { return {}; }

} // namespace mirantepages::platform
