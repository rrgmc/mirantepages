#pragma once

#include "kinds/TabList.h"

#include <QIcon>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

class QWebEngineNewWindowRequest;
class QWebEngineProfile;

namespace mirantepages {

// What an item's view may use: its item's configuration and the services
// around its tab. The tab group view makes one per tab, as a child of the
// tab's view. It is deleted with the view, after the view's own destructor
// has run, so the view can use it until then, such as to save its last
// edits. See docs/item-kinds.md#the-kind-interface.
//
// A temporary tab has a context too: its config is {"url": the address it
// opened}, it has no item, updateConfig() does nothing, and the page's title
// is the tab's title.
class ItemContext {
public:
    virtual ~ItemContext() = default;

    virtual QString itemId() const = 0;   // empty for a temporary tab
    bool isTemporary() const { return itemId().isEmpty(); }

    // The item's configuration now.
    virtual QJsonObject config() const = 0;
    // Replaces the item's configuration. The view calls it for its own keys,
    // such as the saved address, the zoom or a note's text. Nothing happens
    // when it is equal, or for a temporary tab.
    virtual void updateConfig(const QJsonObject &config) = 0;
    // Whether updateConfig() would be written now, without telling the user:
    // false while the item's task file cannot be changed, or in a read-only
    // workspace. A plugin's data.set replies "unavailable" then.
    virtual bool canUpdateConfig() const { return true; }

    // The text size of Markdown notes from Settings, in points; 0 for the
    // system's sizes. ItemView::settingsChanged() tells the view when it may
    // differ.
    virtual int markdownFontSize() const { return 0; }

    // The page's own title, after a load. The item takes it while its
    // titleFromPage is set; a temporary tab shows it.
    virtual void setPageTitle(const QString &title) = 0;
    // The page's own icon. The tab shows it, and the icon cache keeps it for
    // the host of the view's current address.
    virtual void setPageIcon(const QIcon &icon) = 0;

    // The login profile of the item. Null when no profile manager is given,
    // as in tests: a page then uses QWebEngineProfile::defaultProfile().
    virtual QWebEngineProfile *profile() const = 0;

    // A line icon of resources/icons, such as "back", for the view's toolbar.
    virtual QIcon lineIcon(const QString &name) const = 0;

    // Opens the addresses in the browser. See BrowserOpener.
    virtual void openInBrowser(const QList<QUrl> &urls) = 0;
    // Whether openInChrome() can open pages now: the extension is connected.
    // The default, for contexts without it, is false.
    virtual bool canOpenInChrome() const { return false; }
    // Opens the addresses in Chrome through the extension, as Open in Chrome
    // does. The default does nothing.
    virtual void openInChrome(const QList<QUrl> &urls) { (void)urls; }

    // Opens a temporary tab, opened from this tab, and loads url in it, as
    // for a link in a Markdown preview.
    virtual void openTemporaryTab(const QUrl &url) = 0;
    // Opens a temporary tab, opened from this tab, for a page's request, in
    // this tab's profile, and calls request.openIn() with its page.
    virtual void openNewWindow(QWebEngineNewWindowRequest &request) = 0;

    // Whether addLink() adds items: true in a tab group, false in the
    // Inbox's previews. The page's menu offers Add Link to Tab Group then.
    virtual bool canAddLink() const = 0;
    // Adds a web page item for url right of this tab's item, in this tab's
    // profile, without showing it, where Keep would put a temporary tab that
    // this tab opened.
    virtual void addLink(const QUrl &url) = 0;

    // The tabs of the tab group that shows this view, for a plugin's
    // app.tabs. The default, for contexts without a tab group such as the
    // Inbox's previews, is nothing. ItemView::tabListChanged() tells the
    // view when it may differ.
    virtual std::optional<TabList> tabList() const { return std::nullopt; }
};

} // namespace mirantepages
