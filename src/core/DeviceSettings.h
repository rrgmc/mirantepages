// Adapted from mirante-core src/core/DeviceSettings.h.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QRect>
#include <QString>
#include <QStringList>
#include <Qt>

#include <memory>
#include <optional>
#include <vector>

namespace mirantepages {

struct SidebarState {
    QStringList collapsed;   // groups and projects, which start expanded
    QStringList expanded;    // tasks and tab groups, which start collapsed
    bool showClosedTasks = false;
};

// What the main window shows for one workspace, restored at the next start:
// a tab group, the Inbox or the Trash. See docs/ui.md#open-tab-groups.
struct OpenTabsState {
    QString current;       // a tab group id, kInboxId or kTrashId; empty for none
    QString currentItem;   // the current item of that tab group; empty for none
};

// An item opened on this computer, for Recent's Opened tab. See
// docs/ui.md#recent.
struct OpenedItem {
    QString itemId;
    QDateTime openedAt;   // UTC
};

// The main window's place for one monitor setup: its geometry without the
// frame when it is neither maximised nor minimised, and whether it is
// maximised. See
// docs/decisions/0101-the-window-keeps-a-place-per-monitor-setup.md.
struct SavedWindowPlace {
    QRect normalGeometry;
    bool maximized = false;
};

// The settings of this computer, never synced: kept in QSettings.
class DeviceSettings {
public:
    DeviceSettings();                                  // the app's QSettings
    explicit DeviceSettings(const QString &iniFile);   // tests
    ~DeviceSettings();

    QString lastWorkspace() const;
    void setLastWorkspace(const QString &dir);
    QStringList recentWorkspaces() const;              // most recent first, at most 10
    void addRecentWorkspace(const QString &dir);       // moves it first
    void removeRecentWorkspace(const QString &dir);
    void clearRecentWorkspaces();

    // The main window's place for a monitor setup, named by
    // windowplacement::setupKey(); none when it was never saved there.
    std::optional<SavedWindowPlace> windowPlace(const QString &setup) const;
    // Saves the place and makes the setup the last one; drops the
    // saveGeometry() bytes of older versions.
    void setWindowPlace(const QString &setup, const SavedWindowPlace &place);
    // The monitor setup the place was last saved for; empty for none.
    QString lastWindowSetup() const;
    // The window's saveGeometry() bytes, saved by version 1.11.1 and earlier;
    // empty once a place is saved.
    QByteArray oldWindowGeometry() const;
    QByteArray splitterState() const;
    void setSplitterState(const QByteArray &state);
    bool sidebarShown() const;   // true until hidden with View > Sidebar
    void setSidebarShown(bool shown);

    // Per workspace, keyed by a hash of its cleaned path, as in Mirante.
    SidebarState sidebarState(const QString &workspaceDir) const;
    void setSidebarState(const QString &workspaceDir, const SidebarState &state);

    // The destination picker's recent tab groups, per workspace: ids, most
    // recent first, at most eight.
    QStringList recentDestinations(const QString &workspaceDir) const;
    void addRecentDestination(const QString &workspaceDir, const QString &tabGroupId);  // moves it first

    // The items opened last, per workspace, for Recent: most recent first,
    // each id once, at most maxOpenedItems.
    static constexpr int maxOpenedItems = 50;
    std::vector<OpenedItem> openedItems(const QString &workspaceDir) const;
    // Moves the item first, with the time given.
    void addOpenedItem(const QString &workspaceDir, const QString &itemId, const QDateTime &openedAt);
    // Takes the items out of the list.
    void removeOpenedItems(const QString &workspaceDir, const QStringList &itemIds);

    // The toolbar's group filter, per workspace: a group id, or empty for
    // all groups, the default. See docs/ui.md#group-filter.
    QString groupFilter(const QString &workspaceDir) const;
    void setGroupFilter(const QString &workspaceDir, const QString &groupId);

    // What is shown, per workspace. Saved whenever it changes.
    OpenTabsState openTabs(const QString &workspaceDir) const;
    void setOpenTabs(const QString &workspaceDir, const OpenTabsState &state);

    // How many pages of an opened tab group load at once: 3 by default,
    // kept between 1 and 10. See decision 0021.
    int loadAtOnce() const;
    void setLoadAtOnce(int pages);
    // How many hidden pages stay loaded: 12 by default, kept between 0 and
    // 100. See docs/web-views.md#memory-policy.
    int hiddenPageLimit() const;
    void setHiddenPageLimit(int pages);
    // How many minutes the main window stays hidden, to the tray, minimised
    // or with the app, before every page unloads: 5 by default, kept between
    // 0 and 240. 0 never unloads them. See decision 0064.
    int unloadHiddenAfter() const;
    void setUnloadHiddenAfter(int minutes);
    // Whether items show their pages' own icons (favicons): true by default.
    // See docs/data-model.md#icons.
    bool pageIcons() const;
    void setPageIcons(bool on);
    // The text size of Markdown notes, in points, in the editor and the
    // preview: 0, the default, for the system's sizes, else kept between 6
    // and 72. See docs/item-kinds.md#markdown.
    int markdownFontSize() const;
    void setMarkdownFontSize(int points);

    // Whether a download asks where to save it: false by default, so
    // downloads go straight to the download folder, as in Chrome. See
    // decision 0093.
    bool askWhereToSave() const;
    void setAskWhereToSave(bool on);
    // The folder downloads go to, chosen in Settings; empty, the default,
    // is the system's download folder. See decision 0094.
    QString downloadFolder() const;
    void setDownloadFolder(const QString &folder);

    // True after Unregister in Settings, so the next start does not register
    // the native messaging host again; false by default, and after Register.
    // See docs/plans/m4-browser-extension.md#at-start.
    bool hostRegistrationOff() const;
    void setHostRegistrationOff(bool off);

    // The global hotkey that shows or hides the app, in
    // QKeySequence::PortableText; standard when none is saved, and an empty
    // string when the user cleared it. The standard one is
    // platform::defaultGlobalHotkey(), which the core cannot call. See
    // docs/decisions/0034-tray-global-hotkey-and-start-at-sign-in.md.
    QString globalHotkey(const QString &standard) const;
    void setGlobalHotkey(const QString &sequence);
    // Whether closing the main window hides the app to the tray instead of
    // quitting: false by default.
    bool closeToTray() const;
    void setCloseToTray(bool on);
    // macOS only: whether a click on the Dock icon hides the app to the tray
    // when its window is already in front. False by default. See
    // docs/decisions/0082-a-dock-click-can-hide-the-app.md.
    bool dockClickHides() const;
    void setDockClickHides(bool on);
    // Light, dark, or Qt::ColorScheme::Unknown to follow the system, which is
    // the default. See docs/decisions/0043-appearance-setting.md.
    Qt::ColorScheme appearance() const;
    void setAppearance(Qt::ColorScheme scheme);
    // The colour of the main window's frame, as "#rrggbb" in lower case;
    // empty, the default, for the system's. See
    // docs/decisions/0109-a-colour-for-the-window-frame.md.
    QString windowColour() const;
    void setWindowColour(const QString &colour);
    // Whether the sidebar's tree takes the window colour too, and not only
    // the sidebar's header: true by default.
    bool windowColourOnTree() const;
    void setWindowColourOnTree(bool on);

    // Update checks. See
    // docs/decisions/0052-check-for-updates-with-personal-ai-shared.md.
    // Whether the app checks for a newer version once a day: true by default.
    bool checkForUpdates() const;
    void setCheckForUpdates(bool on);
    // When the last check read the release's manifest, in UTC; invalid for
    // never.
    QDateTime lastUpdateCheck() const;
    void setLastUpdateCheck(const QDateTime &time);
    // The version the user chose to skip; empty for none.
    QString skippedUpdate() const;
    void setSkippedUpdate(const QString &version);

    // Plugins. See docs/research/plugin-system.md#turning-plugins-on and
    // decision 0078.
    // Whether plugins are on: false by default, and when missing.
    bool pluginsEnabled() const;
    void setPluginsEnabled(bool on);
    // Whether plugin developer mode is on, which debugging folders need:
    // false by default, and when missing. See decision 0079.
    bool pluginDeveloperMode() const;
    void setPluginDeveloperMode(bool on);
    // The debugging folders, as added: absolute paths, in the order added.
    QStringList debugPluginFolders() const;
    void setDebugPluginFolders(const QStringList &dirs);

    // Plugin secrets. See docs/plans/m8-plugins-network.md#pluginsecrets.
    // The values are in the system's key store; these keep only names. A
    // workspace is named by workspaceKey() of its id.
    // The id that starts every key this settings file puts in the key
    // store: a UUID without braces, made and saved on the first call.
    QString pluginSecretsId();
    // The names kept for a plugin in a workspace, in the order first set.
    QStringList pluginSecretNames(const QString &workspaceKey, const QString &pluginId) const;
    // An empty list removes the key, and the workspace's group when it is
    // empty.
    void setPluginSecretNames(const QString &workspaceKey, const QString &pluginId, const QStringList &names);
    // The workspace keys that have names for a plugin.
    QStringList pluginSecretWorkspaces(const QString &pluginId) const;
    // The plugin ids that have names in any workspace, sorted.
    QStringList pluginsWithSecretNames() const;

    // The accounts that plugins share, without their tokens, by the
    // workspaceKey() of their workspace. plugins::accountsFromJson() reads
    // them. See decision 0106. An empty array removes the key.
    QJsonArray pluginAccounts(const QString &workspaceKey) const;
    void setPluginAccounts(const QString &workspaceKey, const QJsonArray &accounts);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
