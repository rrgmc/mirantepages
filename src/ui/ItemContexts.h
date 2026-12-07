#pragma once

#include <QIcon>
#include <QString>
#include <QUrl>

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
};

// Makes the view of an item of a tab group, through its kind, with an
// ItemContext that the view owns, so the context outlives the view's own
// destructor. The context writes through EntityActions: updateConfig() with
// setItemConfig(), setPageTitle() with setTitleFromPage(). Its profile is
// profiles::ofItem(). setPageIcon() stores the icon for the host of the
// view's current address and passes it to the host. An item of a kind this
// build does not know gets an ItemPlaceholder. nullptr for an unknown item.
ItemView *createItemView(PageServices &services, const QString &itemId, TabHost &host);

// Makes the view of a temporary tab: a web page at url, in the profile
// profileId (empty: the workspace's default). Its config is {"url": url}.
// The view is not loaded: call load(), or openRequest() for a page's
// request.
ItemView *createTemporaryView(PageServices &services, const QUrl &url, const QString &profileId, TabHost &host);

} // namespace mirantepages
