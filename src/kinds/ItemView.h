#pragma once

#include <QUrl>
#include <QWidget>

class QMenu;
class QWebEngineNewWindowRequest;

namespace mirantepages {

// The widget of one tab. Each kind makes its own with ItemKind::createView().
// The base class is a light view that does nothing, such as the placeholder
// of an unknown kind.
//
// Heavy views hold a web page. They start unloaded: the tab group view calls
// load() when the tab is shown or its turn in staged loading comes, and the
// view pool calls unload() for pages hidden too long. See
// docs/web-views.md#memory-policy and decision 0021.
class ItemView : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;

    // The bar shown under the tab strip, on the tab group's tint, while this
    // view is current: a web page's toolbar, or a note's Edit and Preview.
    // The view owns it. nullptr for none.
    virtual QWidget *toolbar() const { return nullptr; }

    // The item changed: the view reads ItemContext::config() again. Only
    // changes to its kind's viewKeys() reach a view; any other change makes
    // the view again.
    virtual void configChanged() {}
    // The tab group that shows the view changed: ItemContext::tabList() may
    // differ. It comes after every change, also one that leaves the list as
    // it was.
    virtual void tabListChanged() {}
    // Settings closed with OK: ItemContext::markdownFontSize() may differ.
    virtual void settingsChanged() {}

    virtual bool isHeavy() const { return false; }
    virtual bool isLoaded() const { return true; }
    // Whether a loaded heavy view holds a page now, which the pool of hidden
    // pages counts and may unload. A plugin tab's placeholder counts as
    // loaded but holds none. A change emits loadedChanged(isLoaded()).
    virtual bool holdsPage() const { return isLoaded(); }
    // Makes the page and loads its address: the address of the last unload,
    // else the saved one. loadFinished() follows, once.
    virtual void load() {}
    // Drops the page and keeps its current address.
    virtual void unload() {}

    // The address the view shows now, for Keep, Copy Address and Open in
    // Browser. Empty for none.
    virtual QUrl currentUrl() const { return {}; }
    // The title of the page the view shows now, for Rename to Page Title:
    // the last one loaded while the page is unloaded. Empty for none.
    virtual QString pageTitle() const { return {}; }

    // Opens a page's request for a new tab in this view, which must be a
    // new temporary tab's view: calls request.openIn() with its page and
    // returns true. Views without pages return false.
    virtual bool openRequest(QWebEngineNewWindowRequest &request)
    {
        (void)request;
        return false;
    }

    // Puts the focus in the address field, for a new web page.
    virtual void focusAddress() {}
    // Puts the focus in the body of the view, as View > Focus Page does: a
    // web page's page, or a note's editor or preview, whichever shows. The
    // default focuses the first visible child that takes the focus, else
    // the view.
    virtual void focusBody();

    // The commands of the tab menu, for one tab or several selected ones.
    // Whether the view shows an address other than its item's saved one,
    // as when its toolbar shows Back to saved.
    virtual bool isAwayFromSaved() const { return false; }
    // Goes back to the saved address: loads it now if the page is loaded,
    // else the next load starts there.
    virtual void backToSaved() {}
    // Reloads a loaded page. An unloaded one loads afresh when shown.
    virtual void reload() {}
    // Adds this view's own actions to its tab's menu, for one tab. The tab
    // group view calls it when it builds the menu; a plugin from a debugging
    // folder adds Inspect. The default adds none.
    virtual void fillTabMenu(QMenu *menu) { (void)menu; }

    // Writes edits not saved yet, such as a note's last typing, through
    // ItemContext::updateConfig() now. The window calls it before it saves
    // or leaves the workspace, and the tab group view before an item's tab
    // closes, so Undo brings the item back with them.
    virtual void savePending() {}

signals:
    // A load that load() started has ended, with success or not. Staged
    // loading then starts the next one.
    void loadFinished();
    // isLoaded() changed: the tab dims its icon while unloaded.
    void loadedChanged(bool loaded);
};

} // namespace mirantepages
