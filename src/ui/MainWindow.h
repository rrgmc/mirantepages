// Adapted from mirante-core src/ui/MainWindow.h.
#pragma once

#include <QMainWindow>
#include <QString>
#include <QStringList>

#include <memory>

class QCloseEvent;
class QEvent;

namespace mirantepages {

class DeviceSettings;
class KindRegistry;
class Model;
class Sidebar;
class Store;
class TabGroupView;
class TopTabBar;

// The sidebar, the top tab bar, the open tab groups and the warning bar.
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
    void closeTab(const QString &id);   // tab group id or kInboxId
    QStringList openTabs() const;       // in tab order
    QString currentTab() const;

    Sidebar *sidebar() const;
    TopTabBar *topTabBar() const;
    TabGroupView *tabGroupView(const QString &tabGroupId) const;   // nullptr if not open
    QString warningText() const;        // empty when the warning bar is hidden

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
