// Adapted from mirante-core src/core/DeviceSettings.h.
#pragma once

#include <QByteArray>
#include <QString>
#include <QHash>
#include <QStringList>

#include <memory>
#include <vector>

namespace mirantepages {

struct SidebarState {
    QStringList collapsed;   // groups and projects, which start expanded
    QStringList expanded;    // tasks and tab groups, which start collapsed
    bool showClosedTasks = false;
};

// The top tabs of one window: ids of tab groups, kInboxId and kTrashId, in
// tab order, and the current one.
struct WindowTabs {
    QStringList tabs;
    QString current;
    QByteArray geometry;   // detached windows only: QWidget::saveGeometry()
};

// The open tab groups of one workspace, restored at the next start. See
// docs/ui.md#open-tab-groups.
struct OpenTabsState {
    WindowTabs main;
    std::vector<WindowTabs> detached;      // in the order the windows were made
    QHash<QString, QString> currentItems;  // tab group id -> its current item id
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

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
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

    // The open tabs, per workspace. Saved whenever they change.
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

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
