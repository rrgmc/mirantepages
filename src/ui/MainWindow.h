// Adapted from mirante-core src/ui/MainWindow.h.
#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

class QCloseEvent;
class QEvent;

namespace mirantepages {

class DeviceSettings;
class EntityActions;
class KindRegistry;
class Model;
class Sidebar;
class Store;
class TabGroupView;
class TopTabBar;

// The sidebar, the top tab bar, the open tab groups, the Inbox and the
// Trash, and the warning, conflict and Undo bars. Every command that changes
// the workspace goes through its EntityActions.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
               QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openWorkspace(const QString &path);   // folder or its workspace.mirantepages
    void openSampleWorkspace();
    // At start: requested, else the last workspace if it is still one, else
    // the sample. If the workspace is refused, the sample opens and the
    // warning bar keeps the refusal.
    void openStartWorkspace(const QString &requested = {});
    QString workspace() const;

    void openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    void openInbox();
    void openTrash();
    void closeTab(const QString &id);   // tab group id, kInboxId or kTrashId
    QStringList openTabs() const;       // in tab order
    QString currentTab() const;

    Sidebar *sidebar() const;
    TopTabBar *topTabBar() const;
    EntityActions *entityActions() const;   // tests replace its dialogs and confirmations
    TabGroupView *tabGroupView(const QString &tabGroupId) const;   // nullptr if not open
    QString warningText() const;        // empty when the warning bar is hidden
    // Asks the user to confirm, as before quitting with changes that could
    // not be saved. The default shows a message box; tests answer instead.
    void setConfirm(std::function<bool(const QString &question)> confirm);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
