#pragma once

#include <QString>
#include <QUrl>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class ItemView;
class TabStrip;
struct NewItemChoice;
struct PageServices;

// One open tab group: a tinted header with its TabStrip, its + button and
// the current view's toolbar, then a stack of the item views and temporary
// tabs. See docs/ui.md#tabs and docs/plans/m3-tabs-and-pages.md#tabgroupview.
//
// Tabs are matched to the tab group's items by id on every change, so loaded
// pages survive reloads and reorders. Temporary tabs stay after the items,
// behind the strip's separator; Keep puts the item right of the item that
// opened the tab (decision 0048). A view is made again when its item's kind, effective
// profile, or config keys other than its kind's viewKeys() change.
//
// The first time the view is shown, its current tab loads, then the others
// in staged loading. Heavy views report to the view pool when shown and
// hidden, and load when shown after an unload.
//
// The view shows a tab group, or a focus tab group (Source::Focus), whose
// tabs are the items of its visible references (Model::focusItems()). See
// docs/ui.md#focus and decision 0056. A focus view's tabs close: closing
// one removes the reference. Its pages are never added to the view pool, and
// its staged loading loads them all. An item in a focus tab group has one
// page there and another in its home tab group (decision 0083). A page
// moves without a reload between tab groups through PageServices::owners,
// and between focus tab groups through PageServices::focusOwners
// (PageOwners.h).
class TabGroupView : public QWidget {
    Q_OBJECT
public:
    enum class Source { TabGroup, Focus };

    TabGroupView(PageServices &services, const QString &id, Source source = Source::TabGroup,
                 QWidget *parent = nullptr);
    ~TabGroupView() override;

    QString tabGroupId() const;   // the tab group's or the focus tab group's id
    Source source() const;
    // Starts staged loading without waiting to be shown, as a focus tab
    // group does when it is made. Nothing after the first time.
    void startLoading();
    QString currentItemId() const;   // empty while a temporary tab is current
    void setCurrentItem(const QString &itemId);
    TabStrip *strip() const;
    QWidget *header() const;
    ItemView *viewOf(const QString &itemId) const;   // nullptr if absent
    ItemView *currentView() const;
    // The address the current tab shows: its page's, else a temporary tab's
    // first address or an item's saved one. Empty for a tab without one.
    QUrl currentAddress() const;
    int temporaryCount() const;

    // The commands of the tab strip and the window's shortcuts.
    // + and Ctrl+T: a web item without address, its address field focused.
    // In a focus tab group, it is made in the Inbox and added at the end.
    void addBlankPage();
    void addMarkdownNote();       // the + menu, made as addBlankPage() makes its item
    // An entry of the + menus (NewItemMenu): a web page as addBlankPage(),
    // a note as addMarkdownNote(), any other kind's choice through
    // EntityActions::addChoice(), its tab made current. A focus tab group
    // makes web pages and notes only, and ignores other choices.
    void addChoice(const NewItemChoice &choice);
    bool isFocus() const;         // source() is Source::Focus
    // Ctrl+W: the selected temporary tabs, and in a focus tab group the
    // selected items' references too.
    void closeCurrent();
    void keepCurrent();           // Ctrl+S: a temporary tab becomes an item
    void selectNext();            // Ctrl+Tab, wrapping
    void selectPrevious();        // Ctrl+Shift+Tab, wrapping
    void selectIndex(int index);  // Ctrl+1 to Ctrl+8; a negative index is the last tab (Ctrl+9)
    void pasteAddress();          // Ctrl+V on the strip: adds a web item after the current tab
    void openTemporaryTab(const QUrl &url);   // at the end, from the current tab, made current

    // Calls ItemView::savePending() on every view.
    void savePending();

signals:
    void currentItemChanged(const QString &itemId);
    void tabGroupChanged();   // name or colour: the window updates the breadcrumb
    void tabGroupRemoved();   // gone from the model: the window closes the view
    // Show in Sidebar in a focus tab group's tab menu: the item's home row.
    void revealRequested(const QString &itemId);

protected:
    void changeEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
