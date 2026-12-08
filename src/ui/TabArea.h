// Adapted from mirante-core src/ui/MainWindow.cpp, its root tab bar and pages.
#pragma once

#include <QIcon>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class TabGroupView;
class TopTabBar;
struct PageServices;

// The top tab bar and the page of its current tab, shared by the main
// window and detached windows. Each top tab is an open tab group, or in the
// main window the Inbox or the Trash. A tab group's top tab shows its Chrome
// colour as a dot, its name, and its group, project and task as the
// tooltip. See docs/ui.md#open-tab-groups.
//
// The area also holds the window's tab shortcuts, which act on the current
// tab group: Ctrl+T, Ctrl+W, Ctrl+Shift+W, Ctrl+S, the next and previous tab,
// and Ctrl+1 to Ctrl+9. See docs/plans/m3-tabs-and-pages.md#shortcuts.
//
// A top tab's context menu holds Close, Move to New Window, Move to Main
// Window (only in a detached window), Open in Browser, Copy All Addresses
// and Edit Tab Group….
class TabArea : public QWidget {
    Q_OBJECT
public:
    // isMain says whether this is the main window's area.
    TabArea(PageServices &services, bool isMain, QWidget *parent = nullptr);
    ~TabArea() override;

    TopTabBar *tabBar() const;
    // Puts widget before the top tab bar, such as the main window's button
    // that shows a hidden sidebar. The area takes it.
    void setLeadingWidget(QWidget *widget);

    // Opens the tab group in a new top tab after the current one, or makes
    // its open tab current, and selects itemId if given. nullptr for an
    // unknown tab group, or one whose task is in the trash.
    TabGroupView *openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    // Adds a top tab for a view made elsewhere, such as the Inbox, or a view
    // taken from another area, after the current tab, and makes it current.
    // A TabGroupView's tab takes its name, dot and tooltip from the model.
    void addTab(const QString &id, QWidget *view, const QIcon &icon = {}, const QString &text = {});
    // Removes the tab and deletes its view later. Nothing in the workspace
    // changes.
    void closeTab(const QString &id);
    // Removes the tab and gives its view back, not deleted, to put in
    // another area. nullptr if absent.
    QWidget *takeTab(const QString &id);
    void closeAll();
    // Calls TabGroupView::savePending() on every open tab group.
    void savePending();

    QStringList openTabs() const;   // ids in tab order
    QString currentTab() const;
    void setCurrentTab(const QString &id);
    QWidget *view(const QString &id) const;
    TabGroupView *tabGroupView(const QString &id) const;
    TabGroupView *currentTabGroupView() const;

signals:
    // A tab opened, closed or moved, another tab or item became current:
    // the window saves the open tabs.
    void tabsChanged();
    void detachRequested(const QString &id);      // Move to New Window, or dragged out
    void moveToMainRequested(const QString &id);  // Move to Main Window
    void emptied();                               // the last tab closed

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
