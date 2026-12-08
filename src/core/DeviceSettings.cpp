// Adapted from mirante-core src/core/DeviceSettings.cpp.
#include "core/DeviceSettings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <algorithm>

namespace mirantepages {

namespace {

// Mirante's keys.
const QString lastWorkspaceKey = QStringLiteral("workspace/last");
const QString recentWorkspacesKey = QStringLiteral("workspace/recent");
const QString windowGeometryKey = QStringLiteral("window/geometry");
const QString windowSplitterKey = QStringLiteral("window/splitter");
const QString sidebarShownKey = QStringLiteral("window/sidebarShown");

const QString collapsedKey = QStringLiteral("collapsed");
const QString expandedKey = QStringLiteral("expanded");
const QString showClosedTasksKey = QStringLiteral("showClosedTasks");

constexpr int maxRecent = 10;
constexpr int maxRecentDestinations = 8;

const QString loadAtOnceKey = QStringLiteral("pages/loadAtOnce");
const QString hiddenPageLimitKey = QStringLiteral("pages/hiddenPageLimit");
constexpr int defaultLoadAtOnce = 3;
constexpr int minLoadAtOnce = 1;
constexpr int maxLoadAtOnce = 10;
constexpr int defaultHiddenPageLimit = 12;
constexpr int minHiddenPageLimit = 0;
constexpr int maxHiddenPageLimit = 100;

const QString hostRegistrationOffKey = QStringLiteral("extension/hostRegistrationOff");

const QString globalHotkeyKey = QStringLiteral("window/globalHotkey");
const QString closeToTrayKey = QStringLiteral("window/closeToTray");

const QString tabsKey = QStringLiteral("tabs");
const QString currentKey = QStringLiteral("current");
const QString geometryKey = QStringLiteral("geometry");
const QString tabGroupKey = QStringLiteral("tabGroup");
const QString itemKey = QStringLiteral("item");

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

// The group holding one workspace's open tabs.
QString tabsGroup(const QString &workspace) { return workspaceKey(QStringLiteral("tabs/"), workspace); }

// The key holding one workspace's recent destinations.
QString destinationsKey(const QString &workspace)
{
    return workspaceKey(QStringLiteral("destinations/"), workspace);
}

// One window's tabs, in the current group of settings.
WindowTabs readWindow(const QSettings &settings)
{
    WindowTabs window;
    window.tabs = settings.value(tabsKey).toStringList();
    window.current = settings.value(currentKey).toString();
    window.geometry = settings.value(geometryKey).toByteArray();
    return window;
}

void writeWindow(QSettings &settings, const WindowTabs &window)
{
    settings.setValue(tabsKey, window.tabs);
    settings.setValue(currentKey, window.current);
    if (!window.geometry.isEmpty())
        settings.setValue(geometryKey, window.geometry);
}

// A count read from the settings, or the default, kept within its limits.
int readCount(const QSettings &settings, const QString &key, int fallback, int min, int max)
{
    bool ok = false;
    const int value = settings.value(key, fallback).toInt(&ok);
    return std::clamp(ok ? value : fallback, min, max);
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

bool DeviceSettings::sidebarShown() const
{
    return d->settings->value(sidebarShownKey, true).toBool();
}

void DeviceSettings::setSidebarShown(bool shown)
{
    d->settings->setValue(sidebarShownKey, shown);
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

OpenTabsState DeviceSettings::openTabs(const QString &workspaceDir) const
{
    OpenTabsState state;
    if (workspaceDir.isEmpty())
        return state;
    QSettings &settings = *d->settings;
    settings.beginGroup(tabsGroup(workspaceDir));

    settings.beginGroup(QStringLiteral("main"));
    state.main = readWindow(settings);
    settings.endGroup();

    const int detached = settings.beginReadArray(QStringLiteral("detached"));
    for (int i = 0; i < detached; ++i) {
        settings.setArrayIndex(i);
        state.detached.push_back(readWindow(settings));
    }
    settings.endArray();

    // Pairs in an array, since an id read from a file may hold characters
    // a settings key cannot.
    const int items = settings.beginReadArray(QStringLiteral("currentItems"));
    for (int i = 0; i < items; ++i) {
        settings.setArrayIndex(i);
        const QString tabGroup = settings.value(tabGroupKey).toString();
        const QString item = settings.value(itemKey).toString();
        if (!tabGroup.isEmpty() && !item.isEmpty())
            state.currentItems.insert(tabGroup, item);
    }
    settings.endArray();

    settings.endGroup();
    return state;
}

void DeviceSettings::setOpenTabs(const QString &workspaceDir, const OpenTabsState &state)
{
    if (workspaceDir.isEmpty())
        return;
    QSettings &settings = *d->settings;
    settings.beginGroup(tabsGroup(workspaceDir));
    // Cleared first, so fewer windows or items than before leave nothing behind.
    settings.remove(QString());
    // The path itself, so a person reading the settings can tell the groups apart.
    settings.setValue(QStringLiteral("path"), QDir::cleanPath(QFileInfo(workspaceDir).absoluteFilePath()));

    settings.beginGroup(QStringLiteral("main"));
    writeWindow(settings, state.main);
    settings.endGroup();

    settings.beginWriteArray(QStringLiteral("detached"), int(state.detached.size()));
    for (int i = 0; i < int(state.detached.size()); ++i) {
        settings.setArrayIndex(i);
        writeWindow(settings, state.detached[size_t(i)]);
    }
    settings.endArray();

    // Sorted, so the same state always writes the same file.
    QStringList tabGroups = state.currentItems.keys();
    tabGroups.sort();
    settings.beginWriteArray(QStringLiteral("currentItems"), int(tabGroups.size()));
    for (int i = 0; i < tabGroups.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(tabGroupKey, tabGroups[i]);
        settings.setValue(itemKey, state.currentItems.value(tabGroups[i]));
    }
    settings.endArray();

    settings.endGroup();
}

int DeviceSettings::loadAtOnce() const
{
    return readCount(*d->settings, loadAtOnceKey, defaultLoadAtOnce, minLoadAtOnce, maxLoadAtOnce);
}

void DeviceSettings::setLoadAtOnce(int pages)
{
    d->settings->setValue(loadAtOnceKey, std::clamp(pages, minLoadAtOnce, maxLoadAtOnce));
}

int DeviceSettings::hiddenPageLimit() const
{
    return readCount(*d->settings, hiddenPageLimitKey, defaultHiddenPageLimit, minHiddenPageLimit,
                     maxHiddenPageLimit);
}

void DeviceSettings::setHiddenPageLimit(int pages)
{
    d->settings->setValue(hiddenPageLimitKey, std::clamp(pages, minHiddenPageLimit, maxHiddenPageLimit));
}

bool DeviceSettings::hostRegistrationOff() const
{
    return d->settings->value(hostRegistrationOffKey, false).toBool();
}

void DeviceSettings::setHostRegistrationOff(bool off)
{
    // Off is the exception, so the key is kept only while it is on.
    if (off)
        d->settings->setValue(hostRegistrationOffKey, true);
    else
        d->settings->remove(hostRegistrationOffKey);
}

QString DeviceSettings::globalHotkey(const QString &standard) const
{
    return d->settings->value(globalHotkeyKey, standard).toString();
}

void DeviceSettings::setGlobalHotkey(const QString &sequence)
{
    d->settings->setValue(globalHotkeyKey, sequence);
}

bool DeviceSettings::closeToTray() const
{
    return d->settings->value(closeToTrayKey, false).toBool();
}

void DeviceSettings::setCloseToTray(bool on)
{
    d->settings->setValue(closeToTrayKey, on);
}

} // namespace mirantepages
