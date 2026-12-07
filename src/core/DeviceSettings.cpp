// Stub from task T0. Task T3 implements it.
#include "core/DeviceSettings.h"

namespace mirantepages {

struct DeviceSettings::Private {};

DeviceSettings::DeviceSettings() : d(std::make_unique<Private>()) {}
DeviceSettings::DeviceSettings(const QString &) : d(std::make_unique<Private>()) {}
DeviceSettings::~DeviceSettings() = default;

QString DeviceSettings::lastWorkspace() const { return {}; }
void DeviceSettings::setLastWorkspace(const QString &) {}
QStringList DeviceSettings::recentWorkspaces() const { return {}; }
void DeviceSettings::addRecentWorkspace(const QString &) {}
void DeviceSettings::removeRecentWorkspace(const QString &) {}
void DeviceSettings::clearRecentWorkspaces() {}

QByteArray DeviceSettings::windowGeometry() const { return {}; }
void DeviceSettings::setWindowGeometry(const QByteArray &) {}
QByteArray DeviceSettings::splitterState() const { return {}; }
void DeviceSettings::setSplitterState(const QByteArray &) {}

SidebarState DeviceSettings::sidebarState(const QString &) const { return {}; }
void DeviceSettings::setSidebarState(const QString &, const SidebarState &) {}

} // namespace mirantepages
