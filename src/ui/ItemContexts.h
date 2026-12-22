#pragma once

#include "kinds/TabList.h"

#include <QIcon>
#include <QString>
#include <QUrl>

#include <optional>

class QWebEngineNewWindowRequest;

namespace mirantepages {

class ItemView;
struct PageServices;

// What a tab's context reports to the widget that shows its tab: a
// TabGroupView, or the InboxView's preview tabs.
class TabHost {
public:
    virtual ~TabHost() = default;
    // The page's title, for a temporary tab. An item's title changes in the
    // model instead, when its titleFromPage is set.
    virtual void setTabTitle(ItemView *view, const QString &title) = 0;
    virtual void setTabIcon(ItemView *view, const QIcon &icon) = 0;
    // See ItemContext::openTemporaryTab() and openNewWindow().
    virtual void openTemporaryTab(ItemView *opener, const QUrl &url) = 0;
    virtual void openNewWindow(ItemView *opener, QWebEngineNewWindowRequest &request) = 0;
    // See ItemContext::canAddLink() and addLink(). By default links are not
    // added, as in the Inbox's previews.
    virtual bool canAddLink() const { return false; }
    virtual void addLink(ItemView * /*opener*/, const QUrl & /*url*/) {}
    // See ItemContext::tabList(). By default there is no tab group.
    virtual std::optional<TabList> tabList() const { return std::nullopt; }
};

// Makes the view of an item of a tab group, through its kind, with an
// ItemContext that the view owns, so the context outlives the view's own
// destructor. The context writes through EntityActions: updateConfig() with
// setItemConfig(), setPageTitle() with setTitleFromPage(). Its profile is
// profiles::ofItem(). setPageIcon() stores the icon for the host of the
// view's current address and passes it to the host. An item of a kind this
// build does not know gets an ItemPlaceholder. The item may be a task's or an
// Inbox entry's (Model::anyItem()), as a focus tab group shows both. nullptr
// for an unknown item.
ItemView *createItemView(PageServices &services, const QString &itemId, TabHost &host);

// Makes the view of a temporary tab: a web page at url, in the profile
// profileId (empty: the workspace's default). Its config is {"url": url}.
// The view is not loaded: call load(), or openRequest() for a page's
// request.
ItemView *createTemporaryView(PageServices &services, const QUrl &url, const QString &profileId, TabHost &host);

// Makes a temporary tab's view the view of the item itemId, as Keep does,
// without making it again: its context reads and writes that item from now
// on. Nothing happens for a view made otherwise.
void adoptTemporaryView(ItemView *view, const QString &itemId);

// The view's context reports to host from now on, as when PageOwners moves a
// page to another tab group view. Nothing happens for a view made otherwise.
void setViewHost(ItemView *view, TabHost &host);

} // namespace mirantepages
