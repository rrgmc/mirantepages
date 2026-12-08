// Adapted from mirante-core src/ui/MainWindow.h.
#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "ui/PageServices.h"

#include <QList>

#include <functional>
#include <memory>

class QCloseEvent;
class QEvent;
class QShowEvent;

namespace mirantepages {

class DetachedWindow;
class DeviceSettings;
class EntityActions;
class ExtensionServer;
class KindRegistry;
class Model;
class Sidebar;
class Store;
class TabArea;
class TabGroupView;
class TopTabBar;
namespace platform {
class HostRegistration;
}

// The sidebar, the top tab bar, the open tab groups, the Inbox and the
// Trash, and the warning, conflict and Undo bars. Every command that changes
// the workspace goes through its EntityActions. It also owns the detached
// windows, and saves and restores the open tabs of each workspace. See
// docs/plans/m3-tabs-and-pages.md#mainwindow.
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

    // Makes the tab group's open tab current, in the window that has it, or
    // opens it in the main window.
    void openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    void openInbox();
    void openTrash();
    void closeTab(const QString &id);   // tab group id, kInboxId or kTrashId
    QStringList openTabs() const;       // the main window's, in tab order
    QString currentTab() const;

    // Moves an open tab group to a new window. nullptr if it is not open.
    DetachedWindow *detachTab(const QString &id);
    QList<DetachedWindow *> detachedWindows() const;   // in the order made
    TabArea *tabArea() const;

    Sidebar *sidebar() const;
    TopTabBar *topTabBar() const;
    EntityActions *entityActions() const;   // tests replace its dialogs and confirmations
    // In any window. nullptr if not open.
    TabGroupView *tabGroupView(const QString &tabGroupId) const;
    QString warningText() const;        // empty when the warning bar is hidden
    // The browser extension's server and the host's registration, for
    // Settings…, and so the extension's openInApp opens a tab group and
    // brings the window to the front. Either may be null. They must outlive
    // the window. See docs/plans/m4-browser-extension.md#mainwindow.
    void setExtension(ExtensionServer *server, platform::HostRegistration *registration);
    // Shows the window, restoring it if minimised, raises and activates it.
    void bringToFront();

    // Asks the user to confirm, as before quitting with changes that could
    // not be saved. The default shows a message box; tests answer instead.
    void setConfirm(std::function<bool(const QString &question)> confirm);
    // Ask for the folder and the name of File > New Workspace…. The defaults
    // show a folder dialog and a text prompt; tests answer instead. An empty
    // answer cancels.
    void setChooseFolder(std::function<QString(const QString &title, const QString &start)> choose);
    void setAskName(std::function<QString(const QString &title, const QString &name)> ask);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
