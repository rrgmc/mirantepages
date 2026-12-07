// Adapted from mirante-core src/core/DeviceSettings.cpp.
#include "core/DeviceSettings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace mirantepages {

namespace {

// Mirante's keys.
const QString lastWorkspaceKey = QStringLiteral("workspace/last");
const QString recentWorkspacesKey = QStringLiteral("workspace/recent");
const QString windowGeometryKey = QStringLiteral("window/geometry");
const QString windowSplitterKey = QStringLiteral("window/splitter");

const QString collapsedKey = QStringLiteral("collapsed");
const QString expandedKey = QStringLiteral("expanded");
const QString showClosedTasksKey = QStringLiteral("showClosedTasks");

constexpr int maxRecent = 10;
constexpr int maxRecentDestinations = 8;

// A key for one workspace under prefix. A path can hold characters a
// settings key cannot, so the key is named by a hash of the cleaned absolute
// path.
QString workspaceKey(const QString &prefix, const QString &workspace)
{
    const QString path = QDir::cleanPath(QFileInfo(workspace).absoluteFilePath());
    const QByteArray hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex();
    return prefix + QString::fromLatin1(hash);
}

// The group holding one workspace's sidebar state.
QString sidebarGroup(const QString &workspace) { return workspaceKey(QStringLiteral("sidebar/"), workspace); }

// The key holding one workspace's recent destinations.
QString destinationsKey(const QString &workspace)
{
    return workspaceKey(QStringLiteral("destinations/"), workspace);
}

} // namespace

struct DeviceSettings::Private
{
    std::unique_ptr<QSettings> settings;
};

DeviceSettings::DeviceSettings()
    : d(std::make_unique<Private>())
{
    d->settings = std::make_unique<QSettings>();
}

DeviceSettings::DeviceSettings(const QString &iniFile)
    : d(std::make_unique<Private>())
{
    d->settings = std::make_unique<QSettings>(iniFile, QSettings::IniFormat);
}

DeviceSettings::~DeviceSettings() = default;

QString DeviceSettings::lastWorkspace() const
{
    return d->settings->value(lastWorkspaceKey).toString();
}

void DeviceSettings::setLastWorkspace(const QString &dir)
{
    d->settings->setValue(lastWorkspaceKey, dir);
}

QStringList DeviceSettings::recentWorkspaces() const
{
    return d->settings->value(recentWorkspacesKey).toStringList();
}

void DeviceSettings::addRecentWorkspace(const QString &dir)
{
    if (dir.isEmpty())
        return;
    QStringList list = recentWorkspaces();
    list.removeAll(dir);
    list.prepend(dir);
    while (list.size() > maxRecent)
        list.removeLast();
    d->settings->setValue(recentWorkspacesKey, list);
}

void DeviceSettings::removeRecentWorkspace(const QString &dir)
{
    QStringList list = recentWorkspaces();
    list.removeAll(dir);
    d->settings->setValue(recentWorkspacesKey, list);
}

void DeviceSettings::clearRecentWorkspaces()
{
    d->settings->remove(recentWorkspacesKey);
}

QByteArray DeviceSettings::windowGeometry() const
{
    return d->settings->value(windowGeometryKey).toByteArray();
}

void DeviceSettings::setWindowGeometry(const QByteArray &geometry)
{
    d->settings->setValue(windowGeometryKey, geometry);
}

QByteArray DeviceSettings::splitterState() const
{
    return d->settings->value(windowSplitterKey).toByteArray();
}

void DeviceSettings::setSplitterState(const QByteArray &state)
{
    d->settings->setValue(windowSplitterKey, state);
}

SidebarState DeviceSettings::sidebarState(const QString &workspaceDir) const
{
    SidebarState state;
    if (workspaceDir.isEmpty())
        return state;
    QSettings &settings = *d->settings;
    settings.beginGroup(sidebarGroup(workspaceDir));
    state.collapsed = settings.value(collapsedKey).toStringList();
    state.expanded = settings.value(expandedKey).toStringList();
    state.showClosedTasks = settings.value(showClosedTasksKey, false).toBool();
    settings.endGroup();
    return state;
}

void DeviceSettings::setSidebarState(const QString &workspaceDir, const SidebarState &state)
{
    if (workspaceDir.isEmpty())
        return;
    QSettings &settings = *d->settings;
    settings.beginGroup(sidebarGroup(workspaceDir));
    settings.setValue(collapsedKey, state.collapsed);
    settings.setValue(expandedKey, state.expanded);
    settings.setValue(showClosedTasksKey, state.showClosedTasks);
    settings.endGroup();
}

QStringList DeviceSettings::recentDestinations(const QString &workspaceDir) const
{
    if (workspaceDir.isEmpty())
        return {};
    return d->settings->value(destinationsKey(workspaceDir)).toStringList();
}

void DeviceSettings::addRecentDestination(const QString &workspaceDir, const QString &tabGroupId)
{
    if (workspaceDir.isEmpty() || tabGroupId.isEmpty())
        return;
    QStringList list = recentDestinations(workspaceDir);
    list.removeAll(tabGroupId);
    list.prepend(tabGroupId);
    while (list.size() > maxRecentDestinations)
        list.removeLast();
    d->settings->setValue(destinationsKey(workspaceDir), list);
}

// Stubs from task T0 of the M3 plan.
OpenTabsState DeviceSettings::openTabs(const QString &) const { return {}; }
void DeviceSettings::setOpenTabs(const QString &, const OpenTabsState &) {}
int DeviceSettings::loadAtOnce() const { return 3; }
void DeviceSettings::setLoadAtOnce(int) {}
int DeviceSettings::hiddenPageLimit() const { return 12; }
void DeviceSettings::setHiddenPageLimit(int) {}

} // namespace mirantepages
