// Adapted from mirante-core src/ui/MainWindow.h.
#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "ui/PageServices.h"

#include <QList>
#include <QUrl>

#include <functional>
#include <memory>

class QCloseEvent;
class QEvent;
class QShowEvent;

namespace mirantepages {

class Breadcrumb;
class DeviceSettings;
class EntityActions;
class ExtensionServer;
class GroupFilter;
class KindRegistry;
class Model;
class PluginLibrary;
class PluginAccounts;
class PluginSecrets;
struct AccountRequest;
class Sidebar;
class Store;
class TabArea;
class TabGroupView;
class TabHistory;
class UpdateChecks;
namespace platform {
class HostRegistration;
}

// The sidebar, the breadcrumb, the open tab groups, the Inbox, Favorites and the Trash,
// and the warning, conflict, Undo and update bars. Every command that changes the
// workspace goes through its EntityActions. It saves and restores what each
// workspace shows. See docs/plans/m3-tabs-and-pages.md#mainwindow and
// decision 0038.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
               WebServices web = {}, QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openWorkspace(const QString &path);   // folder or its workspace.mirantepages
    void openSampleWorkspace();
    // At start: requested, else the last workspace if it is still one, else
    // the sample. If the workspace is refused, the sample opens and the
    // warning bar keeps the refusal.
    void openStartWorkspace(const QString &requested = {});
    QString workspace() const;

    // Shows the tab group, opening it if it is not open yet.
    void openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    // Shows the focus tab group, at itemId if given. See docs/ui.md#focus.
    void openFocusGroup(const QString &focusGroupId, const QString &itemId = {});
    void openInbox();
    // Web addresses opened from outside the app, as a link handed over by
    // the system: the window comes to the front, the destination picker asks
    // where, starting at the Inbox, and the tab group shows the first new
    // page, or the Inbox shows with the new entries selected. See decisions
    // 0042 and 0065, and docs/ui.md#links-from-other-apps.
    void addOpenedPages(const QList<QUrl> &urls);
    void openTrash();
    // The list of favorite items, in the page area. Opening one of its items
    // shows its tab group at that tab and selects its row in the sidebar.
    // See docs/ui.md#favorites.
    void openFavorites();
    // The items changed and opened last, in the page area, in two tabs.
    // Opening one of its items works as in Favorites. See docs/ui.md#recent.
    void openRecent();
    // History > Back and Forward, and the toolbar's buttons: show what the
    // page area showed before, or after, skipping what is gone. See
    // docs/ui.md#back-and-forward.
    void goBack();
    void goForward();
    // History > Switch to Last Tab: shows what was shown before the current
    // tab, so pressing it again comes back. Nothing when that is gone. See
    // docs/ui.md#switch-to-last-tab.
    void switchToLastTab();
    TabHistory *tabHistory() const;   // for tests
    void closeTab(const QString &id);   // tab group id, kInboxId, kFavoritesId, kRecentId or kTrashId
    QStringList openTabs() const;       // the open views, in the order opened
    QString currentTab() const;         // the shown one
    TabArea *tabArea() const;

    Sidebar *sidebar() const;
    Breadcrumb *breadcrumb() const;
    EntityActions *entityActions() const;   // tests replace its dialogs and confirmations
    // The toolbar's group filter, which every view follows. Each workspace
    // keeps its choice on this computer. See docs/ui.md#group-filter.
    GroupFilter *groupFilter() const;
    // As a choice in the toolbar's group box: a group id, or empty for all
    // groups. The choice is saved for the workspace.
    void chooseGroupFilter(const QString &groupId);
    // nullptr if not open.
    TabGroupView *tabGroupView(const QString &tabGroupId) const;
    QString warningText() const;        // empty when the warning bar is hidden
    // The browser extension's server and the host's registration, for
    // Settings…, and so the extension's openInApp opens a tab group and
    // brings the window to the front. Either may be null. They must outlive
    // the window. See docs/plans/m4-browser-extension.md#mainwindow.
    void setExtension(ExtensionServer *server, platform::HostRegistration *registration);
    // The update checks, which Help > Check for Updates… runs and whose
    // updates show on the update bar. Set once; it must outlive the window.
    // Without it, as in most tests, the menu item is disabled. See
    // docs/ui.md#updates.
    void setUpdateChecks(UpdateChecks *updates);
    // The plugins of this computer, for Settings, the Plugins dialog, the
    // workspace's plugin list, plugin icons and the notice bar. Set once,
    // as setExtension(); it must outlive the window. Without it, as in most
    // tests, Settings has no Plugins group. See docs/plans/m7-plugins.md.
    // secrets, when given, serve the Plugins dialog's Forget Secrets and
    // learn the open workspace's id. See docs/plans/m8-plugins-network.md.
    // accounts, when given, serve its Accounts… and requestAccount().
    void setPlugins(PluginLibrary *library, PluginSecrets *secrets = nullptr, PluginAccounts *accounts = nullptr);
    // Asks for an account that a plugin page wants, in a dialog over the
    // window, and calls done with whether one was saved. False, without
    // calling done, while another such dialog is open.
    bool requestAccount(const AccountRequest &request, std::function<void(bool saved)> done);
    // Settings…, and the Plugins dialog: one, not modal, raised when open.
    // The plugin kind's placeholders call them through main.cpp, so Settings
    // opens on its Plugins tab. The Plugins dialog opens only while plugins
    // are on.
    void showPluginSettings();
    void showPlugins();
    // The Downloads window: one, raised when open. Nothing without a
    // DownloadList in the web services.
    void showDownloads();
    // File > Find Duplicate Pages…: the Duplicate Pages window. See
    // docs/ui.md#duplicate-pages.
    void showDuplicates();
    // Opens an address that came from synced data, such as a workspace
    // entry's updateUrl, in the browser: only https, and only after the
    // user agrees to its host.
    void openUntrustedUrl(const QUrl &url);
    // Shows the window, restoring it if minimised, raises and activates it.
    // A hidden app comes back from the tray with the windows hidden with it.
    // An open modal dialog comes to the front too.
    void bringToFront();

    // The tray icon and the global hotkey. main() calls this once; tests do
    // not, so they touch neither. It waits for a tray that is not there yet,
    // as at sign-in. See docs/ui.md#tray-and-global-hotkey.
    void startTrayAndHotkey();
    // Started at sign-in: main() leaves the window hidden in the tray until
    // it is called. With no tray after the wait for one, the window shows
    // minimised.
    void startHidden();
    // Whether a tray exists to hide into. With one, the app no longer quits
    // with its last window, so it quits through QApplication::quit(). Tests
    // set it without a tray icon.
    void setTrayPresent(bool present);

    // Started with --web-data: an instance of its own, beside the usual one,
    // such as a build being tried. The window title and the tray name its
    // web data folder, so the two can be told apart, and Settings does not
    // offer starting at sign-in, which the system keeps once for the app.
    // main() calls it before startTrayAndHotkey(). See decision 0102.
    void setOwnWebDataFolder(const QString &folder);
    // The app's name as the title and the tray show it: with the web data
    // folder of an instance of its own.
    QString shownAppName() const;

    // Keeps a log of the window's places in that file, from now on. See
    // WindowPlaceLog.
    void setWindowPlaceLog(const QString &path);
    // Hides this window and its other open windows, such as dialogs, to the
    // tray, freezing its pages, or minimises it if there is no tray. The
    // edits, the window's place and what is shown are saved first.
    void hideToTray();
    // The global hotkey and a click on the tray icon: hides the app if it is
    // in front, else brings it back. On Windows a click on the tray icon
    // hides the app if its window shows on the current virtual desktop.
    void toggleVisible();
    // macOS: the app was opened again, by a click on its Dock icon or from the
    // Finder. Brings a window that is hidden or minimised back; false when it
    // already shows.
    bool reopen();
    bool isInTray() const;
    QString hotkeyError() const;   // empty when the hotkey registered, or has not started

    // Asks the user to confirm, as before quitting with changes that could
    // not be saved. The default shows a message box; tests answer instead.
    void setConfirm(std::function<bool(const QString &question)> confirm);
    // Ask for the folder and the name of File > New Workspace…. The defaults
    // show a folder dialog and a text prompt; tests answer instead. An empty
    // answer cancels.
    void setChooseFolder(std::function<QString(const QString &title, const QString &start)> choose);
    void setAskName(std::function<QString(const QString &title, const QString &name)> ask);
    // Opens a folder for File > Show Workspace Folder. The default asks the
    // system, which shows it in Explorer, Finder or the file manager; tests
    // record it instead.
    void setFolderOpener(std::function<void(const QString &folder)> opener);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void moveEvent(QMoveEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
