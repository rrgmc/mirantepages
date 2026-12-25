#include "ui/ItemContexts.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/ItemPlaceholder.h"
#include "ui/LineIcons.h"
#include "ui/PageServices.h"
#include "web/IconCache.h"
#include "web/ProfileManager.h"

#include <QObject>
#include <QPointer>
#include <QVariant>

namespace mirantepages {

namespace {

const QString webKind = QStringLiteral("web");

// The context of a tab: an item's, or a temporary tab's while itemId is
// empty. It is a QObject child of its view, so it lives as long as the view.
//
// Keep turns a temporary tab into an item without making its view again:
// adoptTemporaryView() finds this object as the view's child named
// "mirantepagesItemContext" and sets its dynamic property "itemId", and the
// context reads and writes the item from then on. setViewHost() finds it the
// same way when a page moves to another tab group view.
//
// The item is found with Model::anyItem(), so a focus tab group's tab of an
// Inbox entry's item reads it too.
class TabContext : public QObject, public ItemContext {
public:
    TabContext(PageServices &services, TabHost &host, const QString &itemId, const QUrl &url, const QString &profileId)
        : services(services), host(&host), url(url), profileId(profileId)
    {
        setObjectName(QStringLiteral("mirantepagesItemContext"));
        setProperty("itemId", itemId);
    }

    void attach(ItemView *value)
    {
        view = value;
        setParent(value);
    }

    void setHost(TabHost &value) { host = &value; }

    QString itemId() const override { return property("itemId").toString(); }

    QJsonObject config() const override
    {
        const QString id = itemId();
        if (id.isEmpty())
            return {{QStringLiteral("url"), url.toString()}};
        const Item *item = services.model.anyItem(id);
        return item ? item->config : QJsonObject();
    }

    void updateConfig(const QJsonObject &config) override
    {
        const QString id = itemId();
        if (!id.isEmpty())
            services.actions.setItemConfig(id, config);
    }

    bool canUpdateConfig() const override
    {
        const QString id = itemId();
        return !id.isEmpty() && services.actions.canSetItemConfig(id);
    }

    int markdownFontSize() const override { return services.settings.markdownFontSize(); }

    void setPageTitle(const QString &title) override
    {
        const QString id = itemId();
        if (id.isEmpty()) {
            if (view)
                host->setTabTitle(view, title);
            return;
        }
        services.actions.setTitleFromPage(id, title);
    }

    void setPageIcon(const QIcon &icon) override
    {
        if (!view)
            return;
        if (services.web.icons)
            services.web.icons->store(view->currentUrl(), icon);
        host->setTabIcon(view, icon);
    }

    QWebEngineProfile *profile() const override
    {
        if (!services.web.profiles)
            return nullptr;
        const QString id = itemId();
        if (!id.isEmpty())
            return services.web.profiles->profile(profiles::ofItem(services.model, id));
        return services.web.profiles->profile(profileId.isEmpty() ? profiles::defaultProfile(services.model)
                                                                  : profileId);
    }

    QIcon lineIcon(const QString &name) const override { return mirantepages::lineIcon(name); }

    void openInBrowser(const QList<QUrl> &urls) override
    {
        if (services.web.opener)
            services.web.opener->open(urls);
    }

    bool canOpenInChrome() const override { return services.web.opener && services.web.opener->chromeAvailable(); }

    void openInChrome(const QList<QUrl> &urls) override
    {
        if (services.web.opener)
            services.web.opener->open(urls, {}, {}, BrowserOpener::Target::Chrome);
    }

    void openTemporaryTab(const QUrl &address) override
    {
        if (view)
            host->openTemporaryTab(view, address);
    }

    void openNewWindow(QWebEngineNewWindowRequest &request) override
    {
        if (view)
            host->openNewWindow(view, request);
    }

    bool canAddLink() const override { return host->canAddLink(); }

    void addLink(const QUrl &address) override
    {
        if (view)
            host->addLink(view, address);
    }

    std::optional<TabList> tabList() const override { return host->tabList(); }

private:
    PageServices &services;
    TabHost *host;            // never null; see setViewHost()
    const QUrl url;           // a temporary tab's first address
    const QString profileId;  // a temporary tab's profile
    QPointer<ItemView> view;
};

// Makes the view through the kind, and gives the context to it.
ItemView *makeView(const ItemKind &kind, TabContext *context)
{
    ItemView *view = kind.createView(*context);
    if (!view) {
        delete context;
        return nullptr;
    }
    context->attach(view);
    return view;
}

} // namespace

ItemView *createItemView(PageServices &services, const QString &itemId, TabHost &host)
{
    const Item *item = services.model.anyItem(itemId);
    if (!item)
        return nullptr;
    const ItemKind *kind = services.kinds.find(item->kind);
    if (!kind)
        return new ItemPlaceholder(*item, nullptr);
    ItemView *view = makeView(*kind, new TabContext(services, host, itemId, QUrl(), QString()));
    return view ? view : new ItemPlaceholder(*item, kind);
}

ItemView *createTemporaryView(PageServices &services, const QUrl &url, const QString &profileId, TabHost &host)
{
    const ItemKind *kind = services.kinds.find(webKind);
    if (!kind)
        return nullptr;
    return makeView(*kind, new TabContext(services, host, QString(), url, profileId));
}

// The context is found by its name, then checked to be a TabContext.
void setViewHost(ItemView *view, TabHost &host)
{
    if (!view)
        return;
    QObject *child = view->findChild<QObject *>(QStringLiteral("mirantepagesItemContext"), Qt::FindDirectChildrenOnly);
    if (auto *context = dynamic_cast<TabContext *>(child))
        context->setHost(host);
}

void adoptTemporaryView(ItemView *view, const QString &itemId)
{
    if (!view)
        return;
    if (QObject *context = view->findChild<QObject *>(QStringLiteral("mirantepagesItemContext"),
                                                      Qt::FindDirectChildrenOnly))
        context->setProperty("itemId", itemId);
}

} // namespace mirantepages
