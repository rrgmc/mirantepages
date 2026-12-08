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
class TabGroupView;
struct PageServices;

// The main window's breadcrumb and the shown tab group, the Inbox or the
// Trash. One of them shows at a time. The others opened stay loaded out of
// sight, so showing one again does not reload its pages. The breadcrumb
// shows the shown tab group's group, project and task, then its name and
// colour dot. See docs/ui.md#open-tab-groups and decision 0038.
//
// A click on the group, project or task of the breadcrumb asks to reveal it
// in the sidebar. A click on the last segment, or a right click on the
// breadcrumb, opens the menu of what is shown: Show in Sidebar, Open in
// Browser, Copy All Addresses, Edit Tab Group… and Close for a tab group,
// and Close for the Inbox and the Trash.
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
    // Puts widget before the breadcrumb, such as the main window's button
    // that shows a hidden sidebar. The area takes it.
    void setLeadingWidget(QWidget *widget);

    // Shows the tab group, opening it if it is not open yet, and selects
    // itemId if given. nullptr for an unknown tab group, or one whose task
    // is in the trash.
    TabGroupView *openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    // Adds a view made elsewhere, such as the Inbox, and shows it. A
    // TabGroupView's breadcrumb comes from the model; any other view shows
    // icon and text.
    void addTab(const QString &id, QWidget *view, const QIcon &icon = {}, const QString &text = {});
    // Drops the view, deleted later. Nothing in the workspace changes. When
    // it was shown, the empty state shows.
    void closeTab(const QString &id);
    void closeAll();
    // Calls TabGroupView::savePending() on every open tab group.
    void savePending();

    QStringList openTabs() const;   // ids of the open views, in the order opened
    QString currentTab() const;     // the shown one; empty for none
    void setCurrentTab(const QString &id);
    QWidget *view(const QString &id) const;
    TabGroupView *tabGroupView(const QString &id) const;
    TabGroupView *currentTabGroupView() const;

signals:
    // A view opened or closed, another view or item became current: the
    // window saves what is shown.
    void tabsChanged();
    // A click on the breadcrumb's group, project or task, or Show in Sidebar.
    void revealRequested(const QString &id);

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
