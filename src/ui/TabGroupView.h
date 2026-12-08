#pragma once

#include <QString>
#include <QUrl>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class ItemView;
class TabStrip;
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
class TabGroupView : public QWidget {
    Q_OBJECT
public:
    TabGroupView(PageServices &services, const QString &tabGroupId, QWidget *parent = nullptr);
    ~TabGroupView() override;

    QString tabGroupId() const;
    QString currentItemId() const;   // empty while a temporary tab is current
    void setCurrentItem(const QString &itemId);
    TabStrip *strip() const;
    QWidget *header() const;
    ItemView *viewOf(const QString &itemId) const;   // nullptr if absent
    ItemView *currentView() const;
    int temporaryCount() const;

    // The commands of the tab strip and the window's shortcuts.
    void addBlankPage();          // + and Ctrl+T: a web item without address, its address field focused
    void addMarkdownNote();       // the + menu
    void closeCurrent();          // Ctrl+W: the selected temporary tabs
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

protected:
    void changeEvent(QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
