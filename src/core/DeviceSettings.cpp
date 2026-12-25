// Adapted from mirante-core src/core/DeviceSettings.cpp.
#include "core/DeviceSettings.h"

#include "core/GroupColours.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSet>
#include <QSettings>
#include <QUuid>

#include <algorithm>

namespace mirantepages {

namespace {

// Mirante's keys.
const QString lastWorkspaceKey = QStringLiteral("workspace/last");
const QString recentWorkspacesKey = QStringLiteral("workspace/recent");
// Qt's saveGeometry() bytes, saved by version 1.11.1 and earlier.
const QString oldWindowGeometryKey = QStringLiteral("window/geometry");
const QString windowSplitterKey = QStringLiteral("window/splitter");
const QString sidebarShownKey = QStringLiteral("window/sidebarShown");
// window/placements/<setup>/geometry and maximized: the window's place for
// each monitor setup, as in favdir; and the setup saved last.
const QString windowPlacementsGroup = QStringLiteral("window/placements/");
const QString windowLastSetupKey = QStringLiteral("window/lastSetup");
const QString placeGeometryKey = QStringLiteral("geometry");
const QString placeMaximizedKey = QStringLiteral("maximized");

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
const QString unloadHiddenAfterKey = QStringLiteral("pages/unloadHiddenAfter");
constexpr int defaultUnloadHiddenAfter = 5;
constexpr int minUnloadHiddenAfter = 0;
constexpr int maxUnloadHiddenAfter = 240;

const QString pageIconsKey = QStringLiteral("pages/pageIcons");
const QString markdownFontSizeKey = QStringLiteral("markdown/fontSize");
constexpr int minMarkdownFontSize = 6;
constexpr int maxMarkdownFontSize = 72;
const QString askWhereToSaveKey = QStringLiteral("downloads/askWhereToSave");
const QString downloadFolderKey = QStringLiteral("downloads/folder");

const QString hostRegistrationOffKey = QStringLiteral("extension/hostRegistrationOff");

const QString globalHotkeyKey = QStringLiteral("window/globalHotkey");
const QString closeToTrayKey = QStringLiteral("window/closeToTray");
const QString dockClickHidesKey = QStringLiteral("window/dockClickHides");
// "light" or "dark"; anything else follows the system.
const QString appearanceKey = QStringLiteral("window/appearance");
const QString windowColourKey = QStringLiteral("window/colour");
const QString windowColourOnTreeKey = QStringLiteral("window/colourOnTree");
const QString updatesEnabledKey = QStringLiteral("updates/enabled");
const QString updatesLastCheckKey = QStringLiteral("updates/lastCheck");
const QString updatesSkippedKey = QStringLiteral("updates/skippedVersion");
const QString pluginsEnabledKey = QStringLiteral("plugins/enabled");
const QString pluginsDeveloperModeKey = QStringLiteral("plugins/developerMode");
const QString pluginsDebugFoldersKey = QStringLiteral("plugins/debugFolders");
const QString pluginsSecretsIdKey = QStringLiteral("plugins/secretsId");
// plugins/secretNames/<workspace key>/<plugin id>: a list of names.
const QString pluginsSecretNamesGroup = QStringLiteral("plugins/secretNames/");
// plugins/accounts/<workspace key>: a JSON array, as text.
const QString pluginsAccountsGroup = QStringLiteral("plugins/accounts/");

const QString currentKey = QStringLiteral("current");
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

// The group holding one workspace's opened items.
QString openedGroup(const QString &workspace) { return workspaceKey(QStringLiteral("opened/"), workspace); }

const QString openedAtKey = QStringLiteral("openedAt");

// The group holding one workspace's open tabs.
QString tabsGroup(const QString &workspace) { return workspaceKey(QStringLiteral("tabs/"), workspace); }

// The key holding one workspace's recent destinations.
QString destinationsKey(const QString &workspace)
{
    return workspaceKey(QStringLiteral("destinations/"), workspace);
}

// The key holding one workspace's group filter.
QString groupFilterKey(const QString &workspace)
{
    return workspaceKey(QStringLiteral("groupFilter/"), workspace);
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

std::optional<SavedWindowPlace> DeviceSettings::windowPlace(const QString &setup) const
{
    if (setup.isEmpty())
        return std::nullopt;
    d->settings->beginGroup(windowPlacementsGroup + setup);
    const QRect geometry = d->settings->value(placeGeometryKey).toRect();
    const bool maximized = d->settings->value(placeMaximizedKey, false).toBool();
    d->settings->endGroup();
    if (!geometry.isValid())
        return std::nullopt;
    return SavedWindowPlace{geometry, maximized};
}

void DeviceSettings::setWindowPlace(const QString &setup, const SavedWindowPlace &place)
{
    if (setup.isEmpty())
        return;
    d->settings->beginGroup(windowPlacementsGroup + setup);
    d->settings->setValue(placeGeometryKey, place.normalGeometry);
    d->settings->setValue(placeMaximizedKey, place.maximized);
    d->settings->endGroup();
    d->settings->setValue(windowLastSetupKey, setup);
    d->settings->remove(oldWindowGeometryKey);
}

QString DeviceSettings::lastWindowSetup() const
{
    return d->settings->value(windowLastSetupKey).toString();
}

QByteArray DeviceSettings::oldWindowGeometry() const
{
    return d->settings->value(oldWindowGeometryKey).toByteArray();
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

QString DeviceSettings::groupFilter(const QString &workspaceDir) const
{
    if (workspaceDir.isEmpty())
        return {};
    return d->settings->value(groupFilterKey(workspaceDir)).toString();
}

void DeviceSettings::setGroupFilter(const QString &workspaceDir, const QString &groupId)
{
    if (workspaceDir.isEmpty())
        return;
    if (groupId.isEmpty())
        d->settings->remove(groupFilterKey(workspaceDir));
    else
        d->settings->setValue(groupFilterKey(workspaceDir), groupId);
}

OpenTabsState DeviceSettings::openTabs(const QString &workspaceDir) const
{
    OpenTabsState state;
    if (workspaceDir.isEmpty())
        return state;
    QSettings &settings = *d->settings;
    settings.beginGroup(tabsGroup(workspaceDir));
    state.current = settings.value(QStringLiteral("main/") + currentKey).toString();
    // Pairs in an array, since an id read from a file may hold characters
    // a settings key cannot. Settings written before decision 0038 hold one
    // pair per open tab group, and more windows, which are not read.
    const int items = settings.beginReadArray(QStringLiteral("currentItems"));
    for (int i = 0; i < items; ++i) {
        settings.setArrayIndex(i);
        if (!state.current.isEmpty() && settings.value(tabGroupKey).toString() == state.current)
            state.currentItem = settings.value(itemKey).toString();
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
    // Cleared first, so nothing of an earlier state is left behind.
    settings.remove(QString());
    // The path itself, so a person reading the settings can tell the groups apart.
    settings.setValue(QStringLiteral("path"), QDir::cleanPath(QFileInfo(workspaceDir).absoluteFilePath()));
    settings.setValue(QStringLiteral("main/") + currentKey, state.current);
    const bool hasItem = !state.current.isEmpty() && !state.currentItem.isEmpty();
    settings.beginWriteArray(QStringLiteral("currentItems"), hasItem ? 1 : 0);
    if (hasItem) {
        settings.setArrayIndex(0);
        settings.setValue(tabGroupKey, state.current);
        settings.setValue(itemKey, state.currentItem);
    }
    settings.endArray();
    settings.endGroup();
}

std::vector<OpenedItem> DeviceSettings::openedItems(const QString &workspaceDir) const
{
    std::vector<OpenedItem> list;
    if (workspaceDir.isEmpty())
        return list;
    QSettings &settings = *d->settings;
    settings.beginGroup(openedGroup(workspaceDir));
    // Pairs in an array, since an id read from a file may hold characters
    // a settings key cannot.
    const int count = settings.beginReadArray(QStringLiteral("items"));
    QSet<QString> seen;
    for (int i = 0; i < count && int(list.size()) < maxOpenedItems; ++i) {
        settings.setArrayIndex(i);
        OpenedItem entry;
        entry.itemId = settings.value(itemKey).toString();
        entry.openedAt = QDateTime::fromString(settings.value(openedAtKey).toString(), Qt::ISODate).toUTC();
        if (entry.itemId.isEmpty() || seen.contains(entry.itemId))
            continue;
        seen.insert(entry.itemId);
        list.push_back(std::move(entry));
    }
    settings.endArray();
    settings.endGroup();
    return list;
}

namespace {

void writeOpenedItems(QSettings &settings, const QString &group, const QString &workspaceDir,
                      const std::vector<OpenedItem> &list)
{
    settings.beginGroup(group);
    settings.remove(QString());
    settings.setValue(QStringLiteral("path"), QDir::cleanPath(QFileInfo(workspaceDir).absoluteFilePath()));
    settings.beginWriteArray(QStringLiteral("items"), int(list.size()));
    for (int i = 0; i < int(list.size()); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(itemKey, list[i].itemId);
        settings.setValue(openedAtKey, list[i].openedAt.toUTC().toString(Qt::ISODate));
    }
    settings.endArray();
    settings.endGroup();
}

} // namespace

void DeviceSettings::addOpenedItem(const QString &workspaceDir, const QString &itemId, const QDateTime &openedAt)
{
    if (workspaceDir.isEmpty() || itemId.isEmpty())
        return;
    std::vector<OpenedItem> list = openedItems(workspaceDir);
    std::erase_if(list, [&itemId](const OpenedItem &entry) { return entry.itemId == itemId; });
    list.insert(list.begin(), OpenedItem{itemId, openedAt.toUTC()});
    if (int(list.size()) > maxOpenedItems)
        list.resize(maxOpenedItems);
    writeOpenedItems(*d->settings, openedGroup(workspaceDir), workspaceDir, list);
}

void DeviceSettings::removeOpenedItems(const QString &workspaceDir, const QStringList &itemIds)
{
    if (workspaceDir.isEmpty() || itemIds.isEmpty())
        return;
    std::vector<OpenedItem> list = openedItems(workspaceDir);
    const auto before = list.size();
    std::erase_if(list, [&itemIds](const OpenedItem &entry) { return itemIds.contains(entry.itemId); });
    if (list.size() != before)
        writeOpenedItems(*d->settings, openedGroup(workspaceDir), workspaceDir, list);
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

int DeviceSettings::unloadHiddenAfter() const
{
    return readCount(*d->settings, unloadHiddenAfterKey, defaultUnloadHiddenAfter, minUnloadHiddenAfter,
                     maxUnloadHiddenAfter);
}

void DeviceSettings::setUnloadHiddenAfter(int minutes)
{
    d->settings->setValue(unloadHiddenAfterKey, std::clamp(minutes, minUnloadHiddenAfter, maxUnloadHiddenAfter));
}

bool DeviceSettings::pageIcons() const
{
    return d->settings->value(pageIconsKey, true).toBool();
}

bool DeviceSettings::askWhereToSave() const { return d->settings->value(askWhereToSaveKey, false).toBool(); }

void DeviceSettings::setAskWhereToSave(bool on)
{
    // Off is the default, so the key is kept only while it is on.
    if (on)
        d->settings->setValue(askWhereToSaveKey, true);
    else
        d->settings->remove(askWhereToSaveKey);
}

QString DeviceSettings::downloadFolder() const { return d->settings->value(downloadFolderKey).toString(); }

void DeviceSettings::setDownloadFolder(const QString &folder)
{
    // The system's folder is the default, so the key is kept only for
    // another one.
    if (folder.isEmpty())
        d->settings->remove(downloadFolderKey);
    else
        d->settings->setValue(downloadFolderKey, folder);
}

int DeviceSettings::markdownFontSize() const
{
    const int points = d->settings->value(markdownFontSizeKey).toInt();
    return points > 0 ? std::clamp(points, minMarkdownFontSize, maxMarkdownFontSize) : 0;
}

void DeviceSettings::setMarkdownFontSize(int points)
{
    if (points > 0)
        d->settings->setValue(markdownFontSizeKey, std::clamp(points, minMarkdownFontSize, maxMarkdownFontSize));
    else
        d->settings->remove(markdownFontSizeKey);
}

void DeviceSettings::setPageIcons(bool on)
{
    // On is the default, so the key is kept only while it is off.
    if (on)
        d->settings->remove(pageIconsKey);
    else
        d->settings->setValue(pageIconsKey, false);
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

bool DeviceSettings::dockClickHides() const
{
    return d->settings->value(dockClickHidesKey, false).toBool();
}

void DeviceSettings::setDockClickHides(bool on)
{
    d->settings->setValue(dockClickHidesKey, on);
}

Qt::ColorScheme DeviceSettings::appearance() const
{
    const QString value = d->settings->value(appearanceKey).toString();
    if (value == QLatin1String("light"))
        return Qt::ColorScheme::Light;
    if (value == QLatin1String("dark"))
        return Qt::ColorScheme::Dark;
    return Qt::ColorScheme::Unknown;
}

void DeviceSettings::setAppearance(Qt::ColorScheme scheme)
{
    switch (scheme) {
    case Qt::ColorScheme::Light:
        d->settings->setValue(appearanceKey, QStringLiteral("light"));
        break;
    case Qt::ColorScheme::Dark:
        d->settings->setValue(appearanceKey, QStringLiteral("dark"));
        break;
    default:
        d->settings->remove(appearanceKey);
        break;
    }
}

QString DeviceSettings::windowColour() const
{
    const QString colour = d->settings->value(windowColourKey).toString();
    return groupcolours::isValid(colour) ? colour.toLower() : QString();
}

void DeviceSettings::setWindowColour(const QString &colour)
{
    if (groupcolours::isValid(colour))
        d->settings->setValue(windowColourKey, colour.toLower());
    else
        d->settings->remove(windowColourKey);
}

bool DeviceSettings::windowColourOnTree() const { return d->settings->value(windowColourOnTreeKey, true).toBool(); }

void DeviceSettings::setWindowColourOnTree(bool on) { d->settings->setValue(windowColourOnTreeKey, on); }

bool DeviceSettings::checkForUpdates() const { return d->settings->value(updatesEnabledKey, true).toBool(); }

void DeviceSettings::setCheckForUpdates(bool on) { d->settings->setValue(updatesEnabledKey, on); }

// Kept as ISO 8601 text in UTC, so an INI file reads the same on every system.
QDateTime DeviceSettings::lastUpdateCheck() const
{
    return QDateTime::fromString(d->settings->value(updatesLastCheckKey).toString(), Qt::ISODate);
}

void DeviceSettings::setLastUpdateCheck(const QDateTime &time)
{
    if (time.isValid())
        d->settings->setValue(updatesLastCheckKey, time.toUTC().toString(Qt::ISODate));
    else
        d->settings->remove(updatesLastCheckKey);
}

QString DeviceSettings::skippedUpdate() const { return d->settings->value(updatesSkippedKey).toString(); }

void DeviceSettings::setSkippedUpdate(const QString &version)
{
    if (version.isEmpty())
        d->settings->remove(updatesSkippedKey);
    else
        d->settings->setValue(updatesSkippedKey, version);
}

bool DeviceSettings::pluginsEnabled() const { return d->settings->value(pluginsEnabledKey, false).toBool(); }

void DeviceSettings::setPluginsEnabled(bool on)
{
    if (on)
        d->settings->setValue(pluginsEnabledKey, true);
    else
        d->settings->remove(pluginsEnabledKey);
}

bool DeviceSettings::pluginDeveloperMode() const
{
    return d->settings->value(pluginsDeveloperModeKey, false).toBool();
}

void DeviceSettings::setPluginDeveloperMode(bool on)
{
    if (on)
        d->settings->setValue(pluginsDeveloperModeKey, true);
    else
        d->settings->remove(pluginsDeveloperModeKey);
}

QStringList DeviceSettings::debugPluginFolders() const
{
    return d->settings->value(pluginsDebugFoldersKey).toStringList();
}

void DeviceSettings::setDebugPluginFolders(const QStringList &dirs)
{
    if (dirs.isEmpty())
        d->settings->remove(pluginsDebugFoldersKey);
    else
        d->settings->setValue(pluginsDebugFoldersKey, dirs);
}

QString DeviceSettings::pluginSecretsId()
{
    QString id = d->settings->value(pluginsSecretsIdKey).toString();
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        d->settings->setValue(pluginsSecretsIdKey, id);
    }
    return id;
}

QStringList DeviceSettings::pluginSecretNames(const QString &wsKey, const QString &pluginId) const
{
    return d->settings->value(pluginsSecretNamesGroup + wsKey + QLatin1Char('/') + pluginId).toStringList();
}

void DeviceSettings::setPluginSecretNames(const QString &wsKey, const QString &pluginId, const QStringList &names)
{
    const QString group = pluginsSecretNamesGroup + wsKey;
    const QString key = group + QLatin1Char('/') + pluginId;
    if (!names.isEmpty()) {
        d->settings->setValue(key, names);
        return;
    }
    d->settings->remove(key);
    d->settings->beginGroup(group);
    const bool empty = d->settings->childKeys().isEmpty() && d->settings->childGroups().isEmpty();
    d->settings->endGroup();
    if (empty)
        d->settings->remove(group);
}

QStringList DeviceSettings::pluginSecretWorkspaces(const QString &pluginId) const
{
    QStringList result;
    d->settings->beginGroup(pluginsSecretNamesGroup.chopped(1));
    const QStringList workspaces = d->settings->childGroups();
    for (const QString &ws : workspaces) {
        if (!d->settings->value(ws + QLatin1Char('/') + pluginId).toStringList().isEmpty())
            result.append(ws);
    }
    d->settings->endGroup();
    return result;
}

QStringList DeviceSettings::pluginsWithSecretNames() const
{
    QStringList result;
    d->settings->beginGroup(pluginsSecretNamesGroup.chopped(1));
    const QStringList workspaces = d->settings->childGroups();
    for (const QString &ws : workspaces) {
        d->settings->beginGroup(ws);
        const QStringList plugins = d->settings->childKeys();
        for (const QString &plugin : plugins) {
            if (!result.contains(plugin) && !d->settings->value(plugin).toStringList().isEmpty())
                result.append(plugin);
        }
        d->settings->endGroup();
    }
    d->settings->endGroup();
    std::sort(result.begin(), result.end());
    return result;
}

QJsonArray DeviceSettings::pluginAccounts(const QString &wsKey) const
{
    return QJsonDocument::fromJson(d->settings->value(pluginsAccountsGroup + wsKey).toString().toUtf8()).array();
}

void DeviceSettings::setPluginAccounts(const QString &wsKey, const QJsonArray &accounts)
{
    if (accounts.isEmpty())
        d->settings->remove(pluginsAccountsGroup + wsKey);
    else
        d->settings->setValue(pluginsAccountsGroup + wsKey,
                              QString::fromUtf8(QJsonDocument(accounts).toJson(QJsonDocument::Compact)));
}

} // namespace mirantepages
