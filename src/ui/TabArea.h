// Adapted from mirante-core src/ui/MainWindow.cpp, its root tab bar and pages.
#pragma once

#include <QIcon>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class Breadcrumb;
class ItemView;
class TabGroupView;
struct PageServices;

// The main window's breadcrumb and the shown tab group, the Inbox or the
// Trash. One of them shows at a time. The others opened stay loaded out of
// sight, so showing one again does not reload its pages. The breadcrumb
// shows the shown tab group's group, project and task, then its name and
// colour dot. See docs/ui.md#open-tab-groups and decision 0038.
//
// A left click on a segment of the breadcrumb asks to reveal it in the
// sidebar; on the last segment, what is shown. A right click on the
// breadcrumb opens the menu of what is shown: Show in Sidebar, Open in
// Browser, Copy All Addresses, Edit Tab Group… and Close for a tab group,
// and Close for the Inbox and the Trash.
//
// Focus tab groups (docs/ui.md#focus) are open all the time, so their pages
// stay loaded: openAllFocusGroups() makes a hidden view for each, and one for
// each focus tab group added later; a removed one's view closes. The
// breadcrumb shows "Focus › Name", and its menu has Show in Sidebar, Open in
// Browser, Copy All Addresses, Edit Focus Tab Group… and Close, which only
// hides the view. The area owns the two PageOwners that move pages between
// its tab groups and between its focus tab groups, and sets them in the
// PageServices it was given while it lives.
//
// The area also holds the window's tab shortcuts, which act on the shown
// tab group: Ctrl+T, Ctrl+W, Ctrl+Shift+W, Ctrl+S, the next and previous tab,
// and Ctrl+1 to Ctrl+9. See docs/plans/m3-tabs-and-pages.md#shortcuts.
class TabArea : public QWidget {
    Q_OBJECT
public:
    explicit TabArea(PageServices &services, QWidget *parent = nullptr);
    ~TabArea() override;

    Breadcrumb *breadcrumb() const;
    // Shows the tab group, opening it if it is not open yet, and selects
    // itemId if given. nullptr for an unknown tab group, or one whose task
    // is in the trash.
    TabGroupView *openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    // Shows the focus tab group, opening it if it is not open yet, and
    // selects itemId if given. nullptr for an unknown focus tab group.
    TabGroupView *openFocusGroup(const QString &focusGroupId, const QString &itemId = {});
    // Opens a hidden view for each focus tab group not open yet, and starts
    // loading its pages. From then on, a focus tab group added to the model
    // gets one too. The window calls it after a workspace opens.
    void openAllFocusGroups();
    // Adds a view made elsewhere, such as the Inbox, and shows it. A
    // TabGroupView's breadcrumb comes from the model; any other view shows
    // icon and text.
    void addTab(const QString &id, QWidget *view, const QIcon &icon = {}, const QString &text = {});
    // Drops the view, deleted later. Nothing in the workspace changes. When
    // it was shown, the empty state shows. The breadcrumb's Close on a focus
    // tab group only hides it instead.
    void closeTab(const QString &id);
    void closeAll();
    // Shows the empty state; the shown view stays open, with its pages, out
    // of sight. For the group filter (docs/ui.md#group-filter).
    void hideCurrent();
    // Calls TabGroupView::savePending() on every open tab group.
    void savePending();

    QStringList openTabs() const;   // ids of the open views, in the order opened
    QString currentTab() const;     // the shown one; empty for none
    void setCurrentTab(const QString &id);
    QWidget *view(const QString &id) const;
    TabGroupView *tabGroupView(const QString &id) const;
    TabGroupView *currentTabGroupView() const;
    // The item's page view in an open view, the first opened that has one:
    // its tab group's or its focus tab group's. nullptr when none has one.
    ItemView *itemView(const QString &itemId) const;

signals:
    // A view opened or closed, another view or item became current: the
    // window saves what is shown.
    void tabsChanged();
    // A click on the breadcrumb's group, project or task, or Show in Sidebar:
    // of what is shown, or of an item in a focus tab group's tab menu.
    void revealRequested(const QString &id);

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
