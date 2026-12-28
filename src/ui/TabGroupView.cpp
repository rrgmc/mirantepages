#include "ui/TabGroupView.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/BrowserActions.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/ItemContexts.h"
#include "ui/ItemPlaceholder.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/NewItemMenu.h"
#include "ui/PageOwners.h"
#include "ui/PageServices.h"
#include "ui/TabLoader.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "web/IconCache.h"
#include "web/PageUnloader.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"
#include "web/WebPage.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QMenu>
#include <QPalette>
#include <QPointer>
#include <QSet>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QToolButton>
#include <QVariant>
#include <QVBoxLayout>
#include <QWebEngineNewWindowRequest>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

namespace mirantepages {

namespace {

const QString webKind = QStringLiteral("web");
const QString markdownKind = QStringLiteral("markdown");

// The config without the keys a view saves itself: a change here makes the
// view again.
QJsonObject withoutKeys(QJsonObject config, const QStringList &keys)
{
    for (const QString &key : keys)
        config.remove(key);
    return config;
}

// The item's saved address as a plugin may read it: http or https only, and
// without the user name and password, which are secrets.
QString plainAddress(const Item &item, const ItemKind *kind)
{
    QUrl url(kind ? kind->address(item.config) : QString());
    const QString scheme = url.scheme();
    if (!url.isValid() || url.host().isEmpty()
        || (scheme != QLatin1String("http") && scheme != QLatin1String("https")))
        return {};
    url.setUserInfo({});
    return url.toString(QUrl::FullyEncoded);
}

// The addresses on the clipboard, as TabStrip reads a paste.
QList<QUrl> clipboardAddresses() { return TabStrip::addressesOf(QGuiApplication::clipboard()->mimeData()); }

// Reports the show and hide events of the views it watches.
class ViewWatcher : public QObject {
public:
    std::function<void(ItemView *view, bool shown)> visibilityChanged;

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const QEvent::Type type = event->type();
        if (type == QEvent::Show || type == QEvent::Hide) {
            if (auto *view = qobject_cast<ItemView *>(watched); view && visibilityChanged)
                visibilityChanged(view, type == QEvent::Show);
        }
        return false;
    }
};

} // namespace

namespace {

// The dynamic properties a released view carries to the view that takes it:
// what its Tab knew, so the taker knows whether to make it again.
const char *const kindProperty = "mirantepagesTabKind";
const char *const profileProperty = "mirantepagesTabProfile";
const char *const configProperty = "mirantepagesTabConfig";
const char *const pageIconProperty = "mirantepagesTabPageIcon";

} // namespace

struct TabGroupView::Private : TabHost, PageHolder {
    // One tab: an item's or a temporary one's.
    struct Tab {
        ItemView *view = nullptr;
        QString kind;          // an item's kind when its view was made
        QString profile;       // the effective profile when the view was made
        QJsonObject config;    // the item's config that the view knows
        QString opener;        // a temporary tab's: the tab whose page opened it, an item's or a
                               // temporary one's; empty for none. See openerItem().
        QUrl url;              // a temporary tab's first address
        QString title;         // a temporary tab's page title
        QIcon pageIcon;        // the page's own icon, once reported
    };

    Private(TabGroupView *q, PageServices &services, const QString &tabGroupId, Source source)
        : q(q), services(services), model(services.model), kinds(services.kinds), tabGroupId(tabGroupId),
          source(source)
    {
    }

    TabGroupView *q;
    PageServices &services;
    const Model &model;
    const KindRegistry &kinds;
    const QString tabGroupId;   // a tab group's id, or a focus tab group's
    const Source source;

    bool focus() const { return source == Source::Focus; }
    // A focus tab group's pages are never unloaded by the pool, and do not
    // count towards its limit: they are not added to it
    // (docs/web-views.md#memory-policy). They unload only while the app is
    // hidden, as every page does.
    ViewPool *pool() const { return focus() ? nullptr : services.web.pool; }
    // Where the tab group was at the last sync, to know which signals concern it.
    QString taskId;
    QString projectId;
    QString groupId;
    // What the breadcrumb shows: the tab group's name and colour, and the
    // names above it.
    QStringList shown;
    QString currentTab;    // the current tab's id, an item's or a temporary one's
    QString currentItem;   // empty while a temporary tab is current
    bool removed = false;
    bool checkQueued = false;   // gone from every task: checked again on the next turn
    bool syncing = false;
    bool syncAgain = false;
    bool started = false;       // shown once, or startLoading(): staged loading has begun
    // remakeView() is taking a current view out of the stack: the stack shows
    // another view meanwhile, which must not load for it.
    bool remaking = false;
    bool constructed = false;   // the constructor has returned: the owner can hear signals

    QWidget *header = nullptr;
    TabStrip *strip = nullptr;
    QToolButton *addButton = nullptr;
    QStackedWidget *toolbars = nullptr;
    QStackedWidget *stack = nullptr;
    TabLoader *loader = nullptr;
    ViewWatcher *watcher = nullptr;
    QHash<QString, Tab> tabs;      // by tab id
    QHash<QString, QString> kept;  // Keep: the new item's id, to the temporary tab that becomes it

    // TabHost.

    void setTabTitle(ItemView *view, const QString &title) override
    {
        const QString id = idOf(view);
        if (!TabStrip::isTemporaryId(id))
            return;
        tabs[id].title = title;
        refreshTab(id);
    }

    void setTabIcon(ItemView *view, const QIcon &icon) override
    {
        const QString id = idOf(view);
        if (id.isEmpty())
            return;
        tabs[id].pageIcon = icon;
        refreshTab(id);
    }

    void openTemporaryTab(ItemView *opener, const QUrl &url) override
    {
        const QString openerId = idOf(opener);
        const QString id = addTemporary(openerId, url, tabs.value(openerId).profile);
        if (id.isEmpty())
            return;
        tabs[id].view->load();
        select(id);
    }

    void openNewWindow(ItemView *opener, QWebEngineNewWindowRequest &request) override
    {
        const QString openerId = idOf(opener);
        const QString id = addTemporary(openerId, request.requestedUrl(), tabs.value(openerId).profile);
        if (id.isEmpty())
            return;
        ItemView *view = tabs[id].view;
        if (!view->openRequest(request))
            view->load();
        if (showsNewTab(request))
            select(id);
    }

    bool canAddLink() const override { return true; }

    // A new item right of the opener's item, as Keep places a temporary tab
    // the opener opened. The current tab stays.
    void addLink(ItemView *opener, const QUrl &url) override
    {
        const QString openerId = idOf(opener);
        if (strip->indexOfItem(openerId) < 0)
            return;
        addItemFrom(openerItem(openerId), url, {}, tabs.value(openerId).profile, edits::newId());
    }

    std::optional<TabList> tabList() const override
    {
        TabList list;
        list.focus = focus();
        const auto add = [&](const Item &item) {
            list.tabs.push_back({item.id, item.kind, item.titlePrefix.trimmed(), item.title,
                                 plainAddress(item, kinds.find(item.kind))});
        };
        if (focus()) {
            const FocusGroup *group = model.focusGroup(tabGroupId);
            if (!group)
                return std::nullopt;
            list.groupName = group->name;
            for (const Item *item : model.focusItems(tabGroupId))
                add(*item);
        } else {
            const TabGroup *group = model.tabGroup(tabGroupId);
            if (!group)
                return std::nullopt;
            list.groupName = group->name;
            for (const Item &item : group->items)
                add(item);
        }
        return list;
    }

    // PageHolder: another view takes the item's page. Tab groups and focus
    // tab groups have each their own PageOwners (owners()), so a taker is
    // always of the same source: an item in a focus tab group has one page
    // there and another in its home tab group (decision 0083).
    //
    // A tab group gives it up only when its tab group no longer holds the
    // item, as after a move the new home syncs first, and only to that home.
    // So two tab groups that hold the same id, as after changes on two
    // computers, or the two ends of a move whose destination file arrives
    // first, each keep their own page.
    //
    // A focus tab group gives it up to the focus tab group that now shows
    // the item. In both cases the tab goes, as the sync that follows would
    // drop it.
    ItemView *releaseView(const QString &itemId, const PageHolder *taker) override
    {
        const auto it = tabs.find(itemId);
        if (it == tabs.end() || !it->view)
            return nullptr;
        ItemView *view = it->view;
        if (!focus()) {
            const auto *other = dynamic_cast<const Private *>(taker);
            if (holdsInModel(itemId) || !other || other->focus() || !other->holdsInModel(itemId))
                return nullptr;
        }
        {
            const QSignalBlocker blocker(strip);
            const QStringList before = tabIds();
            reopen({itemId});
            strip->removeTab(strip->indexOfItem(itemId));
            const Tab tab = tabs.take(itemId);
            detachView(tab);
            QSet<QString> remaining;
            for (const QString &id : tabIds())
                remaining.insert(id);
            keepCurrent(before, remaining);
        }
        showCurrent();
        // Asked while this view syncs, as when a page it drops saves into the
        // model: the sync runs again on what is left.
        if (syncing)
            syncAgain = true;
        return view;
    }

    // Lookups.

    // Whether the model shows the item here: in the tab group, or among the
    // focus tab group's visible references.
    bool holdsInModel(const QString &itemId) const
    {
        if (focus()) {
            const std::vector<const Item *> items = model.focusItems(tabGroupId);
            return std::any_of(items.begin(), items.end(), [&itemId](const Item *item) { return item->id == itemId; });
        }
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        return tabGroup
            && std::any_of(tabGroup->items.begin(), tabGroup->items.end(),
                           [&itemId](const Item &item) { return item.id == itemId; });
    }

    QString idOf(const ItemView *view) const
    {
        if (!view)
            return {};
        for (auto it = tabs.begin(); it != tabs.end(); ++it) {
            if (it->view == view)
                return it.key();
        }
        return {};
    }

    QStringList tabIds() const
    {
        QStringList ids;
        for (int i = 0; i < strip->count(); ++i)
            ids << strip->itemAt(i);
        return ids;
    }

    QStringList itemTabIds() const
    {
        QStringList ids;
        for (int i = 0; i < strip->count(); ++i) {
            if (!strip->isTemporary(i))
                ids << strip->itemAt(i);
        }
        return ids;
    }

    // The first item tab at index or right of it: what a new item goes
    // before. Empty for the end.
    QString itemFrom(int index) const
    {
        for (int i = std::max(0, index); i < strip->count(); ++i) {
            if (!strip->isTemporary(i))
                return strip->itemAt(i);
        }
        return {};
    }

    QString profileOfItem(const QString &itemId) const { return profiles::ofItem(model, itemId); }

    // The address a tab shows: its page's, else its saved or first one.
    QUrl addressOf(const QString &id) const
    {
        const Tab tab = tabs.value(id);
        if (tab.view && !tab.view->currentUrl().isEmpty())
            return tab.view->currentUrl();
        if (TabStrip::isTemporaryId(id))
            return tab.url;
        const Item *item = model.anyItem(id);
        const ItemKind *kind = item ? kinds.find(item->kind) : nullptr;
        return kind ? QUrl(kind->address(item->config)) : QUrl();
    }

    // Tabs.

    // The item's icon (ItemIcons), or without ItemIcons the page's icon when
    // known, else the cached icon of its page or host, else the kind's line icon. A
    // tab whose page is unloaded looks as a loaded one does.
    QIcon iconOf(const QString &id) const
    {
        const Tab tab = tabs.value(id);
        const Item *item = TabStrip::isTemporaryId(id) ? nullptr : model.anyItem(id);
        QIcon icon;
        if (services.itemIcons) {
            icon = item ? services.itemIcons->icon(*item, addressOf(id), tab.pageIcon)
                        : services.itemIcons->pageIcon(webKind, addressOf(id), tab.pageIcon);
        } else {
            icon = tab.pageIcon;
            if (icon.isNull() && services.web.icons)
                icon = services.web.icons->icon(addressOf(id));
            if (icon.isNull()) {
                const ItemKind *kind = kinds.find(item ? item->kind : webKind);
                icon = lineIcon(kind ? kind->iconName() : QStringLiteral("unknown"));
            }
        }
        return icon;
    }

    QString textOf(const QString &id) const
    {
        if (TabStrip::isTemporaryId(id)) {
            const Tab tab = tabs.value(id);
            if (!tab.title.isEmpty())
                return tab.title;
            const QUrl url = addressOf(id);
            return url.isEmpty() ? TabGroupView::tr("New Tab") : url.toDisplayString();
        }
        const Item *item = model.anyItem(id);
        return item ? displaynames::itemTitle(*item, kinds.find(item->kind)) : QString();
    }

    void refreshTab(const QString &id)
    {
        const int index = strip->indexOfItem(id);
        if (index < 0)
            return;
        strip->setTabText(index, textOf(id));
        strip->setTabIcon(index, iconOf(id));
        strip->setTabToolTip(index, addressOf(id).toDisplayString());
    }

    // Adds a tab at the end of the strip for a view made already. The caller
    // arranges the strip after.
    void addTab(const QString &id, Tab tab)
    {
        tabs.insert(id, tab);
        const int index = strip->addTab(QString());
        strip->setTabData(index, id);
        // placeItemView() puts its view in the stack already.
        if (tab.view && stack->indexOf(tab.view) < 0)
            attachView(tab.view, -1);
        refreshTab(id);
    }

    // Listens to a view and puts it in the stack at index (-1: the end).
    // Listening comes first: the first view of an empty stack becomes its
    // current one, and so shows, as it goes in, and that show loads it.
    void attachView(ItemView *view, int index)
    {
        view->installEventFilter(watcher);
        QObject::connect(view, &ItemView::loadedChanged, q, [this, view](bool loaded) { loadedChanged(view, loaded); });
        stack->insertWidget(index < 0 ? stack->count() : index, view);
    }

    // Takes a view out of the stack and the pool, and stops listening to it.
    // Its toolbar goes back to it first, so it goes with the view, which owns
    // it.
    void unhookView(ItemView *view)
    {
        if (services.web.pool)
            services.web.pool->remove(view);
        view->removeEventFilter(watcher);
        QObject::disconnect(view, nullptr, q, nullptr);
        if (QWidget *toolbar = view->toolbar(); toolbar && toolbars->indexOf(toolbar) >= 0) {
            toolbars->removeWidget(toolbar);
            toolbar->hide();
            toolbar->setParent(view);
        }
        stack->removeWidget(view);
    }

    // Deletes a view, out of the stack and the pool. A view made again is
    // deleted later, since the change that makes it again may come from
    // inside it.
    void dropView(ItemView *view, bool later)
    {
        if (!view)
            return;
        unhookView(view);
        if (later) {
            view->hide();
            view->setParent(nullptr);
            view->deleteLater();
            return;
        }
        delete view;
    }

    // Takes a tab's view out, hidden and without a parent, for another view
    // to take through owners(). What the tab knew goes with it.
    void detachView(const Tab &tab)
    {
        ItemView *view = tab.view;
        unhookView(view);
        view->hide();
        view->setParent(nullptr);
        view->setProperty(kindProperty, tab.kind);
        view->setProperty(profileProperty, tab.profile);
        view->setProperty(configProperty, QVariant::fromValue(tab.config));
        view->setProperty(pageIconProperty, QVariant::fromValue(tab.pageIcon));
    }

    // Deletes a tab's view, as its tab closes. In a focus tab group, a view
    // whose item is still in the workspace may be another focus tab group's
    // to take, as when Add to Focus moves the item there: it is released to
    // owners(), which deletes it if no one takes it in this turn of the
    // event loop. In a tab group, a tab closes when its item goes elsewhere,
    // and its view is deleted as before.
    void dropTab(const QString &id, const Tab &tab)
    {
        if (!tab.view)
            return;
        PageOwners *pageOwners = owners();
        if (pageOwners && focus() && model.anyItem(id)) {
            detachView(tab);
            pageOwners->release(id, this, tab.view);
            return;
        }
        if (pageOwners)
            pageOwners->drop(id, this);
        dropView(tab.view, false);
    }

    // The PageOwners of this view's source: tab groups hand pages only to
    // tab groups, and focus tab groups only to focus tab groups.
    PageOwners *owners() const { return focus() ? services.focusOwners : services.owners; }

    // Gives the tab its item's view at index in the stack (-1: the end): the
    // one another view released or holds, through owners(), else a new
    // one. Says whether there is one. A view taken comes with what its tab
    // knew there, so updateItemTab() makes it again if its kind or profile
    // changed on the way.
    bool placeItemView(Tab &tab, const Item &item, int index)
    {
        PageOwners *pageOwners = owners();
        if (ItemView *taken = pageOwners ? pageOwners->take(item.id, this) : nullptr) {
            tab.view = taken;
            tab.kind = taken->property(kindProperty).toString();
            tab.profile = taken->property(profileProperty).toString();
            tab.config = taken->property(configProperty).toJsonObject();
            tab.pageIcon = taken->property(pageIconProperty).value<QIcon>();
            setViewHost(taken, *this);
            attachView(taken, index);
            addToPool(taken);
        } else {
            tab.view = createItemView(services, item.id, *this);
            if (!tab.view)
                return false;
            tab.kind = item.kind;
            tab.profile = profileOfItem(item.id);
            tab.config = item.config;
            attachView(tab.view, index);
        }
        if (pageOwners)
            pageOwners->hold(item.id, this);
        return true;
    }

    // The temporary tabs whose opening item goes take the item left of it
    // that stays, or none, so Keep still puts them near where they came from.
    void reopen(const QSet<QString> &gone)
    {
        const QStringList order = itemTabIds();
        for (auto it = tabs.begin(); it != tabs.end(); ++it) {
            if (!TabStrip::isTemporaryId(it.key()) || !gone.contains(it->opener))
                continue;
            QString opener;
            for (int i = int(order.indexOf(it->opener)) - 1; i >= 0; --i) {
                if (!gone.contains(order.at(i))) {
                    opener = order.at(i);
                    break;
                }
            }
            it->opener = opener;
        }
    }

    // The item a tab stands for as an opener: an item's tab its own item, a
    // temporary tab the item that opened it, through the temporary tabs
    // between them; empty for none. Keep puts a temporary tab's item right of
    // it.
    QString openerItem(const QString &tabId) const
    {
        QString id = tabId;
        // A chain is never longer than the tabs; the bound guards a loop.
        for (qsizetype steps = 0; TabStrip::isTemporaryId(id) && steps <= tabs.size(); ++steps)
            id = tabs.value(id).opener;
        return TabStrip::isTemporaryId(id) ? QString() : id;
    }

    // What a new item right of itemId goes before: the item after it. Empty,
    // the end of the items, for the last item or for none.
    QString rightOf(const QString &itemId) const
    {
        if (itemId.isEmpty())
            return {};
        const QStringList items = itemTabIds();
        const qsizetype index = items.indexOf(itemId);
        return index >= 0 && index + 1 < items.size() ? items.at(index + 1) : QString();
    }

    // Puts the tabs in order: the items in the order given, then the
    // temporary tabs, in the order the strip shows them, after the strip's
    // separator. See decision 0048.
    void arrange(const QStringList &items)
    {
        QStringList order;
        for (const QString &id : items) {
            if (tabs.contains(id))
                order << id;
        }
        for (const QString &id : tabIds()) {
            if (!order.contains(id))
                order << id;
        }
        for (int i = 0; i < order.size(); ++i) {
            const int at = strip->indexOfItem(order.at(i));
            if (at >= 0 && at != i)
                strip->moveTab(at, i);
        }
        strip->updateSeparator();
    }

    // Views.

    // A new item tab, with its view taken from another view or made.
    void makeItemTab(const Item &item)
    {
        Tab tab;
        tab.kind = item.kind;
        tab.profile = profileOfItem(item.id);
        tab.config = item.config;
        if (!placeItemView(tab, item, -1))
            return;
        addTab(item.id, tab);
        // A view taken from another view may need making again.
        updateItemTab(item);
    }

    // Makes an item's view again at the same place, current if it was, and
    // loaded if it was.
    void remakeView(const Item &item)
    {
        Tab &tab = tabs[item.id];
        ItemView *old = tab.view;
        const int at = stack->indexOf(old);
        const bool wasCurrent = stack->currentWidget() == old;
        const bool wasLoaded = old && old->isHeavy() && old->isLoaded();
        remaking = true;
        dropView(old, true);
        tab.view = nullptr;
        ItemView *view = createItemView(services, item.id, *this);
        if (!view) {
            remaking = false;
            if (PageOwners *pageOwners = owners())
                pageOwners->drop(item.id, this);
            tabs.remove(item.id);
            strip->removeTab(strip->indexOfItem(item.id));
            return;
        }
        tab.view = view;
        tab.kind = item.kind;
        tab.profile = profileOfItem(item.id);
        tab.config = item.config;
        tab.pageIcon = QIcon();
        attachView(view, at);
        remaking = false;
        if (wasCurrent) {
            stack->setCurrentWidget(view);
            showToolbar(view);
        }
        // A focus tab group keeps all its pages loaded, as a page that was
        // a light view, such as one that opened only in the browser.
        const bool focusLoads = focus() && started && view->isHeavy()
            && !(services.web.unloader && services.web.unloader->hasUnloaded());
        if ((wasLoaded || focusLoads) && !view->isLoaded())
            view->load();
    }

    // Brings an item's tab up to date with the item.
    void updateItemTab(const Item &item)
    {
        Tab &tab = tabs[item.id];
        if (!tab.view)
            return;
        const ItemKind *kind = kinds.find(item.kind);
        if (auto *placeholder = qobject_cast<ItemPlaceholder *>(tab.view); placeholder && !kind) {
            if (item.kind == tab.kind) {
                placeholder->setItem(item, kind);
                tab.config = item.config;
                return;
            }
        }
        const QString profile = profileOfItem(item.id);
        const QStringList keys = kind ? kind->viewKeys() : QStringList();
        const bool profileChanged = kind && kind->usesProfile() && profile != tab.profile;
        const bool otherKeysChanged = withoutKeys(item.config, keys) != withoutKeys(tab.config, keys);
        if (item.kind != tab.kind || profileChanged || otherKeysChanged) {
            remakeView(item);
            return;
        }
        tab.profile = profile;
        if (item.config != tab.config) {
            tab.config = item.config;
            tab.view->configChanged();
        }
    }

    // Keep: the temporary tab becomes the item's tab, with its view. The
    // sync's arrange() then moves it among the items.
    void adopt(const QString &temporary, const Item &item)
    {
        const int index = strip->indexOfItem(temporary);
        if (index < 0 || !tabs.contains(temporary))
            return;
        Tab tab = tabs.take(temporary);
        tab.opener.clear();
        // The tabs it opened now come from the item.
        for (auto it = tabs.begin(); it != tabs.end(); ++it) {
            if (it->opener == temporary)
                it->opener = item.id;
        }
        tab.url.clear();
        tab.title.clear();
        tab.kind = item.kind;
        tab.profile = profileOfItem(item.id);
        tab.config = item.config;
        adoptTemporaryView(tab.view, item.id);
        if (PageOwners *pageOwners = owners())
            pageOwners->hold(item.id, this);
        tabs.insert(item.id, tab);
        strip->setTabData(index, item.id);
        strip->setKeepButton(index, false);
        if (currentTab == temporary)
            currentTab = item.id;
    }

    // A temporary tab at the end of the strip, opened from the tab
    // openerTab: an item's, a temporary one's, or none.
    QString addTemporary(const QString &openerTab, const QUrl &url, const QString &profileId)
    {
        const QString profile = profileId.isEmpty() ? profiles::defaultProfile(model) : profileId;
        Tab tab;
        tab.view = createTemporaryView(services, url, profile, *this);
        if (!tab.view)
            return {};
        tab.opener = openerTab;
        tab.url = url;
        tab.profile = profile;
        const QString id = TabStrip::temporaryId();
        {
            const QSignalBlocker blocker(strip);
            addTab(id, tab);
            strip->setKeepButton(strip->indexOfItem(id), true);
            arrange(itemTabIds());
        }
        showCurrent();
        return id;
    }

    void select(const QString &id)
    {
        const int index = strip->indexOfItem(id);
        if (index >= 0)
            strip->setCurrentIndex(index);
    }

    // Matches the tabs and views to the tab group's items by id: tabs of
    // items that are gone are removed with their views, the others are moved
    // into the items' order, and new items get a tab and a view. The views of
    // items that remain are kept. Temporary tabs stay after the items. See
    // docs/architecture.md#data-flow.
    void sync()
    {
        if (removed)
            return;
        // A view deleted here may save into the model, which calls back.
        if (syncing) {
            syncAgain = true;
            return;
        }
        syncing = true;
        do {
            syncAgain = false;
            syncOnce();
        } while (syncAgain && !removed);
        syncing = false;
    }

    void syncOnce()
    {
        // The items, copied, since a view deleted below may change the model.
        std::vector<Item> items;
        QStringList nowShown;
        if (focus()) {
            const FocusGroup *group = model.focusGroup(tabGroupId);
            if (!group) {
                queueCheckGone();
                return;
            }
            // The visible references only: an item of a task in the trash, or
            // one an earlier focus tab group shows, has no tab here.
            for (const Item *item : model.focusItems(tabGroupId))
                items.push_back(*item);
            nowShown = {group->name, group->colour};
        } else {
            const TabGroup *tabGroup = model.tabGroup(tabGroupId);
            const Task *task = model.taskOfTabGroup(tabGroupId);
            // Gone from every task: a move made elsewhere may arrive as two task
            // files, the source first. The view keeps its tabs, and closes on the
            // next turn of the event loop only if the tab group is still gone.
            if (!tabGroup || !task) {
                queueCheckGone();
                return;
            }
            // A tab group whose task, or its project, goes to the trash closes,
            // as docs/ui.md#trash says.
            if (model.taskInTrash(task->id)) {
                remove();
                return;
            }
            const Project *project = model.project(task->projectId);
            const Group *group = project ? model.group(project->groupId) : nullptr;
            taskId = task->id;
            projectId = project ? project->id : QString();
            groupId = group ? group->id : QString();
            items = tabGroup->items;
            nowShown = {tabGroup->name, tabGroup->colour, group ? group->name : QString(),
                        project ? project->name : QString(), task->title, task->colour};
        }

        bool added = false;
        {
            // The strip's current tab is read once, at the end.
            const QSignalBlocker blocker(strip);
            const QStringList before = tabIds();
            QStringList order;
            QSet<QString> wanted;
            for (const Item &item : items) {
                order << item.id;
                wanted.insert(item.id);
                if (kept.contains(item.id) && !tabs.contains(item.id))
                    adopt(kept.take(item.id), item);
            }
            QSet<QString> gone;
            for (const QString &id : tabIds()) {
                if (!TabStrip::isTemporaryId(id) && !wanted.contains(id))
                    gone.insert(id);
            }
            reopen(gone);
            for (const QString &id : std::as_const(gone)) {
                strip->removeTab(strip->indexOfItem(id));
                dropTab(id, tabs.take(id));
            }
            for (const Item &item : items) {
                if (!tabs.contains(item.id)) {
                    makeItemTab(item);
                    added = true;
                } else {
                    updateItemTab(item);
                }
                refreshTab(item.id);
            }
            arrange(order);
            QSet<QString> remaining;
            for (const QString &id : tabIds())
                remaining.insert(id);
            keepCurrent(before, remaining);
        }
        showCurrent();
        tint();
        // A focus tab group keeps all its pages loaded: a tab added after its
        // loading began loads too, with those not loaded yet.
        if (added && focus() && started)
            startLoading();

        if (nowShown != shown) {
            const bool first = shown.isEmpty();
            shown = nowShown;
            if (!first)
                emit q->tabGroupChanged();
        }
        for (const Tab &tab : std::as_const(tabs)) {
            if (tab.view)
                tab.view->tabListChanged();
        }
    }

    // Gone from the model: checked again on the next turn of the event loop.
    void queueCheckGone()
    {
        if (checkQueued)
            return;
        checkQueued = true;
        QMetaObject::invokeMethod(q, [this] { checkGone(); }, Qt::QueuedConnection);
    }

    // Inside the constructor, no one hears the signal yet, so it comes on
    // the next turn of the event loop.
    void remove()
    {
        removed = true;
        loader->stop();
        if (constructed)
            emit q->tabGroupRemoved();
        else
            QMetaObject::invokeMethod(q, [this] { emit q->tabGroupRemoved(); }, Qt::QueuedConnection);
    }

    void checkGone()
    {
        checkQueued = false;
        if (removed)
            return;
        if (focus() ? model.focusGroup(tabGroupId) != nullptr : model.taskOfTabGroup(tabGroupId) != nullptr)
            sync();
        else
            remove();
    }

    // Keeps the current tab current. When it is gone, the tab after it in
    // the order before the change becomes current, else the one before it,
    // else the first.
    void keepCurrent(const QStringList &before, const QSet<QString> &remaining)
    {
        if (strip->count() == 0)
            return;
        QString next;
        const int at = int(before.indexOf(currentTab));
        if (remaining.contains(currentTab)) {
            next = currentTab;
        } else if (at >= 0) {
            for (int i = at + 1; i < before.size() && next.isEmpty(); ++i) {
                if (remaining.contains(before.at(i)))
                    next = before.at(i);
            }
            for (int i = at - 1; i >= 0 && next.isEmpty(); --i) {
                if (remaining.contains(before.at(i)))
                    next = before.at(i);
            }
        }
        const int index = strip->indexOfItem(next);
        strip->setCurrentIndex(index >= 0 ? index : 0);
    }

    void showToolbar(ItemView *view)
    {
        QWidget *toolbar = view ? view->toolbar() : nullptr;
        if (toolbar) {
            if (toolbars->indexOf(toolbar) < 0)
                toolbars->addWidget(toolbar);
            toolbars->setCurrentWidget(toolbar);
        }
        toolbars->setHidden(!toolbar);
    }

    // Shows the view of the strip's current tab, and reports a new current item.
    void showCurrent()
    {
        const QString id = strip->itemAt(strip->currentIndex());
        const Tab tab = tabs.value(id);
        if (tab.view)
            stack->setCurrentWidget(tab.view);
        showToolbar(tab.view);
        currentTab = id;
        const QString item = TabStrip::isTemporaryId(id) ? QString() : id;
        if (item != currentItem) {
            currentItem = item;
            emit q->currentItemChanged(item);
        }
    }

    // Loading and the pool.

    void visibilityChanged(ItemView *view, bool visible)
    {
        if (remaking || !view->isHeavy())
            return;
        if (visible && !view->isLoaded()) {
            // While the pages are unloaded, resumed() loads the shown one.
            if (!services.web.unloader || !services.web.unloader->hasUnloaded())
                view->load();
            return;
        }
        if (pool() && view->isLoaded())
            pool()->setVisible(view, visible);
    }

    void loadedChanged(ItemView *view, bool loaded)
    {
        if (loaded && view->holdsPage())
            addToPool(view);
        else if (pool())
            pool()->remove(view);
        refreshTab(idOf(view));
    }

    // A loaded page joins the pool, as visible or hidden, so it may be
    // unloaded once hidden too long. Not in a focus tab group.
    void addToPool(ItemView *view)
    {
        ViewPool *viewPool = pool();
        if (!viewPool || !view->isHeavy() || !view->holdsPage())
            return;
        QPointer<ItemView> guarded(view);
        viewPool->add(view, [guarded] {
            if (guarded)
                guarded->unload();
        });
        viewPool->setVisible(view, view->isVisible());
    }

    // Staged loading: the current tab first, which has loaded already if it
    // was shown, then those right of it, then those left of it. A focus tab
    // group starts it without being shown.
    void startLoading()
    {
        // Nothing loads while the app is hidden with its pages unloaded, not
        // even a focus tab group's new tab; resumed() starts it again.
        if (services.web.unloader && services.web.unloader->hasUnloaded())
            return;
        QList<ItemView *> views;
        const int current = strip->currentIndex();
        if (current >= 0)
            views << tabs.value(strip->itemAt(current)).view;
        for (int i = current + 1; i < strip->count(); ++i)
            views << tabs.value(strip->itemAt(i)).view;
        for (int i = 0; i < current; ++i)
            views << tabs.value(strip->itemAt(i)).view;
        loader->setAtOnce(services.settings.loadAtOnce());
        loader->start(views);
    }

    void profileClearing(const QString &profileId)
    {
        for (const Tab &tab : std::as_const(tabs)) {
            if (tab.profile == profileId && tab.view && tab.view->isHeavy() && tab.view->isLoaded())
                tab.view->unload();
        }
    }

    // Only a shown view loads: a hidden one loads when it is shown. A focus
    // tab group keeps all its pages loaded, shown or not: its staged loading
    // starts again, and loads those the clearing unloaded.
    void profileCleared(const QString &profileId)
    {
        if (focus()) {
            const bool unloaded = std::any_of(tabs.cbegin(), tabs.cend(), [&profileId](const Tab &tab) {
                return tab.profile == profileId && tab.view && tab.view->isHeavy() && !tab.view->isLoaded();
            });
            if (started && unloaded)
                startLoading();
            return;
        }
        const Tab tab = tabs.value(currentTab);
        if (q->isVisible() && tab.profile == profileId && tab.view && tab.view->isHeavy() && !tab.view->isLoaded())
            tab.view->load();
    }

    // The app stayed hidden: every page unloads, a focus tab group's too, and
    // staged loading stops, so nothing loads again while it is hidden.
    // See decision 0064.
    void unloadAll()
    {
        loader->stop();
        for (const Tab &tab : std::as_const(tabs)) {
            if (tab.view && tab.view->isHeavy() && tab.view->isLoaded())
                tab.view->unload();
        }
    }

    // The app shows again. A focus tab group loads all its pages again, in
    // stages. Another loads only its current page, if it is shown; the others
    // load when they are shown.
    void resumeAfterUnload()
    {
        if (focus()) {
            if (started)
                startLoading();
            return;
        }
        const Tab tab = tabs.value(currentTab);
        if (q->isVisible() && tab.view && tab.view->isHeavy() && !tab.view->isLoaded())
            tab.view->load();
    }

    // A removed profile's temporary tabs close. Items' views are made again
    // by the sync that follows the workspace's change of their profile.
    void profileRemoved(const QString &profileId)
    {
        QStringList gone;
        for (auto it = tabs.cbegin(); it != tabs.cend(); ++it) {
            if (TabStrip::isTemporaryId(it.key()) && it->profile == profileId)
                gone << it.key();
        }
        for (const QString &id : std::as_const(gone))
            closeTab(strip->indexOfItem(id));
    }

    // Commands.

    // In a tab group, only a temporary tab closes. An item's tab stays: an
    // item is removed from the sidebar only, so a slip on the tab strip
    // loses nothing. In a focus tab group, closing an item's tab removes the
    // reference, without a question; the item stays in its home (decision 0056).
    void closeTab(int index)
    {
        if (index < 0 || index >= strip->count())
            return;
        const QString id = strip->itemAt(index);
        if (!TabStrip::isTemporaryId(id)) {
            if (focus())
                services.actions.removeFromFocus(tabGroupId, {id});
            return;
        }
        // The current tab closing: the next temporary tab takes its place, or
        // else the one before it, or else the item that opened it.
        QString next;
        if (id == currentTab) {
            for (int i = index + 1; i < strip->count() && next.isEmpty(); ++i) {
                if (strip->isTemporary(i))
                    next = strip->itemAt(i);
            }
            for (int i = index - 1; i >= 0 && next.isEmpty(); --i) {
                if (strip->isTemporary(i))
                    next = strip->itemAt(i);
            }
            if (next.isEmpty())
                next = openerItem(id);
        }
        {
            const QSignalBlocker blocker(strip);
            const QStringList before = tabIds();
            const Tab closed = tabs.take(id);
            // The tabs it opened now come from its own opener.
            for (auto it = tabs.begin(); it != tabs.end(); ++it) {
                if (it->opener == id)
                    it->opener = closed.opener;
            }
            strip->removeTab(index);
            dropView(closed.view, false);
            QSet<QString> remaining;
            for (const QString &other : tabIds())
                remaining.insert(other);
            keepCurrent(before, remaining);
            if (const int at = strip->indexOfItem(next); at >= 0)
                strip->setCurrentIndex(at);
        }
        showCurrent();
    }

    // Closes the temporary tabs among these, as the selected ones, and in a
    // focus tab group the items' references, in one command.
    void closeTabs(const QStringList &ids)
    {
        QStringList items;
        for (const QString &id : ids) {
            if (!TabStrip::isTemporaryId(id))
                items << id;
        }
        if (focus() && !items.isEmpty())
            services.actions.removeFromFocus(tabGroupId, items);
        for (const QString &id : ids) {
            if (TabStrip::isTemporaryId(id))
                closeTab(strip->indexOfItem(id));
        }
    }

    void keep(int index)
    {
        if (index < 0 || index >= strip->count() || !strip->isTemporary(index))
            return;
        const QString temporary = strip->itemAt(index);
        const Tab tab = tabs.value(temporary);
        const QUrl url = addressOf(temporary);
        const QString itemId = edits::newId();
        kept.insert(itemId, temporary);
        addItemFrom(openerItem(temporary), url, tab.title, tab.profile, itemId);
        // Found by the sync that the new item caused, or refused.
        kept.remove(itemId);
    }

    // Keep and Add Link to Tab Group: a web page item for url, right of the
    // item opener. In a tab group, it goes into the tab group. In a focus tab
    // group, it goes into the opener's home tab group, right of the opener
    // there, and is then added to the focus tab group right of the opener's
    // tab (docs/ui.md#focus). An opener in the Inbox, or none, has no home
    // tab group: the item goes in a new Inbox entry, as + makes one, and the
    // focus tab group gets it right of the opener's tab, or at the end.
    void addItemFrom(const QString &opener, const QUrl &url, const QString &title, const QString &profile,
                     const QString &itemId)
    {
        if (!focus()) {
            addPageItem(tabGroupId, false, url, title, profile, rightOf(opener), itemId);
            return;
        }
        const QString focusBefore = rightOf(opener);
        const TabGroup *home = opener.isEmpty() ? nullptr : model.tabGroupOfItem(opener);
        if (!home) {
            addPageItem(tabGroupId, true, url, title, profile, focusBefore, itemId);
            return;
        }
        // Both files are checked before either changes: the focus file
        // here, the home task's by addPage() or addItem(), which change
        // nothing when it is refused. The temporary tab then stays.
        if (!services.actions.canChangeFocusGroup(tabGroupId))
            return;
        QString homeBefore;
        for (std::size_t i = 0; i + 1 < home->items.size(); ++i) {
            if (home->items[i].id == opener)
                homeBefore = home->items[i + 1].id;
        }
        addPageItem(home->id, false, url, title, profile, homeBefore, itemId);
        if (model.anyItem(itemId))
            services.actions.addToFocus(tabGroupId, {itemId}, focusBefore);
    }

    // A web page item for url, before beforeId: in the tab group targetId,
    // or, with toFocus, in a new Inbox entry referenced by the focus tab
    // group targetId. A page opened from an item with its own profile is in
    // that profile: the new item names it, unless it would inherit it.
    void addPageItem(const QString &targetId, bool toFocus, const QUrl &url, const QString &title,
                     const QString &profile, const QString &beforeId, const QString &itemId)
    {
        const QString inherited = toFocus ? profiles::defaultProfile(model) : profiles::ofTabGroup(model, targetId);
        if (profile.isEmpty() || profile == inherited) {
            if (toFocus)
                services.actions.addPageToFocus(targetId, url, title, beforeId, itemId);
            else
                services.actions.addPage(targetId, url, title, beforeId, itemId);
        } else if (const ItemKind *kind = kindFor(url)) {
            const QJsonObject config = kind->configFromUrl(url);
            Item item = edits::newItem(kind->id(), title.isEmpty() ? kind->defaultTitle(config) : title, config);
            item.id = itemId;
            item.titleFromPage = true;
            item.profile = profile;
            if (toFocus)
                services.actions.addItemToFocus(targetId, item, beforeId);
            else
                services.actions.addItem(targetId, item, beforeId);
        }
    }

    // The first kind that accepts the address, as EntityActions::addPage() finds it.
    const ItemKind *kindFor(const QUrl &url) const
    {
        if (!url.isValid() || url.isEmpty())
            return nullptr;
        for (const ItemKind *kind : kinds.all()) {
            if (kind->acceptsUrl(url))
                return kind;
        }
        return nullptr;
    }

    // The user dragged a tab and let it go: the strip shows the order made.
    // A temporary tab keeps its place among the temporary tabs, and goes
    // back after the items if it was let go among them. A dragged item goes
    // before the next item tab right of it, or last among the items, when
    // the items' order changed.
    void tabDragged(const QString &id)
    {
        const int index = strip->indexOfItem(id);
        if (index < 0)
            return;
        // A temporary tab stays among the temporary tabs, in the order made.
        if (TabStrip::isTemporaryId(id)) {
            const QSignalBlocker blocker(strip);
            arrange(itemTabIds());
            return;
        }
        const QStringList modelOrder = itemsInModel();
        // The other selected items go with the dragged one, all in their
        // order, before the first other item right of where it was let go.
        QStringList block;
        const QStringList selected = strip->selectedIds();
        if (selected.contains(id)) {
            for (const QString &each : std::as_const(modelOrder)) {
                if (selected.contains(each))
                    block << each;
            }
        }
        if (block.size() > 1) {
            QString before;
            for (int i = index + 1; i < strip->count() && before.isEmpty(); ++i) {
                const QString each = strip->itemAt(i);
                if (!TabStrip::isTemporaryId(each) && !block.contains(each))
                    before = each;
            }
            // A focus tab group moves ids already in it to the place given.
            if (focus()) {
                services.actions.addToFocus(tabGroupId, block, before);
            } else {
                for (const QString &each : std::as_const(block))
                    services.actions.moveItem(each, tabGroupId, before);
            }
            sync();
            return;
        }
        if (itemTabIds() != modelOrder) {
            if (focus())
                services.actions.addToFocus(tabGroupId, {id}, itemFrom(index + 1));
            else
                services.actions.moveItem(id, tabGroupId, itemFrom(index + 1));
        }
        // Puts the strip back in the model's order if the move was refused.
        sync();
    }

    // The ids of the items the view shows, in the model's order.
    QStringList itemsInModel() const
    {
        QStringList ids;
        if (focus()) {
            for (const Item *item : model.focusItems(tabGroupId))
                ids << item->id;
        } else if (const TabGroup *tabGroup = model.tabGroup(tabGroupId)) {
            for (const Item &item : tabGroup->items)
                ids << item.id;
        }
        return ids;
    }

    // Dropped or pasted addresses become web page items before the tab at
    // index. In a focus tab group, each item goes in a new Inbox entry, as +
    // makes one.
    void addUrls(int index, const QList<QUrl> &urls)
    {
        const QString before = itemFrom(index);
        QString first;
        for (const QUrl &url : urls) {
            const QString id = focus() ? services.actions.addPageToFocus(tabGroupId, url, QString(), before)
                                       : services.actions.addPage(tabGroupId, url, QString(), before);
            if (first.isEmpty())
                first = id;
        }
        if (!first.isEmpty())
            select(first);
    }

    void copyAddress(const QString &id)
    {
        const QUrl url = addressOf(id);
        if (!url.isEmpty())
            QGuiApplication::clipboard()->setText(url.toString());
    }

    // The tabs' addresses, in their order, in one call, so the extension
    // opens them together.
    void openInBrowser(const QStringList &ids, BrowserOpener::Target target)
    {
        QList<QUrl> urls;
        for (const QString &id : ids) {
            if (const QUrl url = addressOf(id); !url.isEmpty())
                urls << url;
        }
        if (services.web.opener && !urls.isEmpty())
            services.web.opener->open(urls, {}, {}, target);
    }

    void copyAddresses(const QStringList &ids)
    {
        QStringList lines;
        for (const QString &id : ids) {
            if (const QUrl url = addressOf(id); !url.isEmpty())
                lines << url.toString();
        }
        if (!lines.isEmpty())
            QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    }

    // The tabs a menu acts on: the selected ones when the tab clicked is
    // one of them, else that tab alone.
    QStringList menuTargets(int index) const
    {
        return strip->isSelected(index) ? strip->selectedIds() : QStringList{strip->itemAt(index)};
    }

    // The loaded views of tabs, for Reload and Back to Saved.
    QList<ItemView *> viewsOf(const QStringList &ids) const
    {
        QList<ItemView *> views;
        for (const QString &id : ids) {
            if (ItemView *view = tabs.value(id).view)
                views << view;
        }
        return views;
    }

    // The items among ids, temporary tabs left out, whose page shows a
    // title other than the item's, with that title.
    QHash<QString, QString> pageTitles(const QStringList &ids) const
    {
        QHash<QString, QString> titles;
        for (const QString &id : ids) {
            const Item *item = TabStrip::isTemporaryId(id) ? nullptr : model.item(id);
            const ItemView *view = item ? tabs.value(id).view : nullptr;
            const QString title = view ? view->pageTitle() : QString();
            if (!title.isEmpty() && title != item->title)
                titles.insert(id, title);
        }
        return titles;
    }

    void reload(const QStringList &ids)
    {
        for (ItemView *view : viewsOf(ids))
            view->reload();
    }

    void backToSaved(const QStringList &ids)
    {
        for (ItemView *view : viewsOf(ids))
            view->backToSaved();
    }

    // The kinds' new-item entries of the + menus. A focus tab group offers
    // web pages and notes only: an item it makes goes in a new Inbox entry.
    void fillNewMenu(QMenu *menu)
    {
        const QPointer<TabGroupView> view(q);
        NewItemMenu::fill(
            menu, kinds,
            [view](const NewItemChoice &choice) {
                if (view)
                    view->addChoice(choice);
            },
            focus() ? QStringList{webKind, markdownKind} : QStringList());
    }

    // Open in Browser, and Open in Chrome while the extension is connected,
    // enabled when a tab has an address. Without an opener, a disabled Open
    // in Browser.
    void addOpenInBrowserActions(QMenu *menu, const QStringList &ids, bool hasAddress)
    {
        if (!services.web.opener) {
            menu->addAction(TabGroupView::tr("Open in Browser"))->setEnabled(false);
            return;
        }
        for (QAction *action : mirantepages::addOpenInBrowserActions(
                 menu, services.web.opener, q,
                 [this, ids](BrowserOpener::Target target) { openInBrowser(ids, target); }))
            action->setEnabled(hasAddress);
    }

    // The tab's context menu, or the empty strip's for index -1. Commands
    // find their tab again by id, since the menu lets the model change.
    //
    // In a focus tab group, an item's tab has Show in Sidebar, which shows
    // its home row, Move to Focus, which moves it to another focus tab
    // group, and Close Tab, which removes the reference; it has no
    // Duplicate. A tab group's item tabs have Add to Focus.
    void fillMenu(QMenu *menu, int index)
    {
        if (index < 0 || index >= strip->count()) {
            fillNewMenu(menu);
            menu->addSeparator();
            menu->addAction(TabGroupView::tr("Paste Address"), q, [this] { q->pasteAddress(); })
                ->setEnabled(!clipboardAddresses().isEmpty());
            return;
        }
        const QStringList ids = menuTargets(index);
        if (ids.size() > 1) {
            fillSelectionMenu(menu, ids);
            return;
        }
        const QString id = strip->itemAt(index);
        const bool hasAddress = !addressOf(id).isEmpty();
        if (TabStrip::isTemporaryId(id)) {
            menu->addAction(TabGroupView::tr("Keep"), q, [this, id] { keep(strip->indexOfItem(id)); });
            menu->addSeparator();
        } else if (focus()) {
            // Its home row; an Inbox entry's item has none in the sidebar.
            menu->addAction(TabGroupView::tr("Show in Sidebar"), q, [this, id] { emit q->revealRequested(id); })
                ->setEnabled(model.tabGroupOfItem(id) != nullptr);
            menu->addAction(TabGroupView::tr("Rename…"), q, [this, id] { services.actions.editItem(id); });
            menu->addSeparator();
        } else {
            menu->addAction(TabGroupView::tr("Duplicate"), q, [this, id] { services.actions.duplicateItem(id); });
            menu->addAction(TabGroupView::tr("Rename…"), q, [this, id] { services.actions.editItem(id); });
            menu->addSeparator();
        }
        addPageActions(menu, ids);
        // The view's own actions, such as a plugin page's Inspect.
        if (ItemView *view = q->viewOf(id))
            view->fillTabMenu(menu);
        menu->addAction(TabGroupView::tr("Copy Address"), q, [this, id] { copyAddress(id); })->setEnabled(hasAddress);
        addOpenInBrowserActions(menu, {id}, hasAddress);
        if (!TabStrip::isTemporaryId(id)) {
            // Moves the item's home, or files its Inbox entry, keeping its
            // id; in a focus tab group its tab stays.
            menu->addAction(TabGroupView::tr("Move to…"), q, [this, id] { services.actions.moveItemTo(id); });
            if (focus())
                services.actions.addMoveToFocusMenu(menu, {id});
            else
                services.actions.addFocusMenu(menu, {id});
            services.actions.addFavoriteAction(menu, {id});
            if (!focus())
                return;
        }
        menu->addSeparator();
        menu->addAction(TabGroupView::tr("Close Tab"), q, [this, id] { closeTab(strip->indexOfItem(id)); });
    }

    // The items among ids whose kind passes the test. Temporary tabs have
    // no item, so they keep no settings.
    QStringList itemsWhoseKind(const QStringList &ids, bool (ItemKind::*test)() const) const
    {
        QStringList items;
        for (const QString &id : ids) {
            if (TabStrip::isTemporaryId(id))
                continue;
            const Item *item = model.anyItem(id);
            const ItemKind *kind = item ? kinds.find(item->kind) : nullptr;
            if (kind && (kind->*test)())
                items << id;
        }
        return items;
    }

    // Returns the items to the default zoom. The views follow the config.
    void resetZoom(const QStringList &items)
    {
        for (const QString &id : items) {
            if (const Item *item = model.anyItem(id))
                services.actions.setItemConfig(id, withoutZoom(item->config));
        }
    }

    // Puts every item in the mobile version, or every one back in the
    // desktop version. The views follow the config and reload.
    void setMobile(const QStringList &items, bool on)
    {
        for (const QString &id : items) {
            const Item *item = model.anyItem(id);
            if (!item)
                continue;
            services.actions.setItemConfig(id, withMobileVersion(item->config, on));
        }
    }

    // Reports a newer Chrome version for every item, or none of them. The
    // views follow the config and reload.
    void setNewerChrome(const QStringList &items, bool on)
    {
        for (const QString &id : items) {
            const Item *item = model.anyItem(id);
            if (!item)
                continue;
            services.actions.setItemConfig(id, withNewerChrome(item->config, on));
        }
    }

    // Opens every item only in the browser, or none of them. Their views
    // are made again, since browserOnly is not one of the view's keys.
    void setBrowserOnly(const QStringList &items, bool on)
    {
        for (const QString &id : items) {
            const Item *item = model.anyItem(id);
            if (!item)
                continue;
            services.actions.setItemConfig(id, withBrowserOnly(item->config, on));
        }
    }

    // Reload, Back to Saved while a page is away from its saved address, and
    // Rename to Page Title while an item's page shows another title, for
    // pages; Reset Zoom, enabled while an item keeps a zoom; and
    // Mobile Version, Report Newer Chrome and Open Only in Browser for the
    // items that have them, each checked when all of them have it on
    // (decisions 0041, 0058 and 0089).
    void addPageActions(QMenu *menu, const QStringList &ids)
    {
        const QList<ItemView *> views = viewsOf(ids);
        const bool heavy = std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isHeavy(); });
        const bool away =
            std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isAwayFromSaved(); });
        const QStringList zoomItems = itemsWhoseKind(ids, &ItemKind::hasZoom);
        const QStringList mobileItems = itemsWhoseKind(ids, &ItemKind::hasMobileVersion);
        const QStringList chromeItems = itemsWhoseKind(ids, &ItemKind::hasNewerChrome);
        const QStringList browserOnlyItems = itemsWhoseKind(ids, &ItemKind::hasBrowserOnly);
        if (!heavy && zoomItems.isEmpty() && mobileItems.isEmpty() && chromeItems.isEmpty()
            && browserOnlyItems.isEmpty())
            return;
        if (heavy) {
            menu->addAction(TabGroupView::tr("Reload"), q, [this, ids] { reload(ids); });
            menu->addAction(TabGroupView::tr("Back to Saved"), q, [this, ids] { backToSaved(ids); })->setEnabled(away);
            const qsizetype items = std::count_if(ids.begin(), ids.end(),
                                                  [](const QString &id) { return !TabStrip::isTemporaryId(id); });
            if (items > 0) {
                const QHash<QString, QString> titles = pageTitles(ids);
                QAction *rename = menu->addAction(items == 1 ? TabGroupView::tr("Rename to Page Title")
                                                             : TabGroupView::tr("Rename to Page Titles"),
                                                  q, [this, titles] { services.actions.renameToPageTitles(titles); });
                rename->setObjectName(QStringLiteral("renameToPageTitleAction"));
                rename->setEnabled(!titles.isEmpty());
            }
        }
        if (!zoomItems.isEmpty()) {
            const bool zoomed = std::any_of(zoomItems.begin(), zoomItems.end(), [this](const QString &id) {
                const Item *item = model.anyItem(id);
                return item && hasSavedZoom(item->config);
            });
            QAction *reset =
                menu->addAction(TabGroupView::tr("Reset Zoom"), q, [this, zoomItems] { resetZoom(zoomItems); });
            reset->setObjectName(QStringLiteral("resetZoomAction"));
            reset->setEnabled(zoomed);
        }
        if (!mobileItems.isEmpty()) {
            const bool allMobile = std::all_of(mobileItems.begin(), mobileItems.end(), [this](const QString &id) {
                const Item *item = model.anyItem(id);
                return item && showsMobileVersion(item->config);
            });
            QAction *mobile = menu->addAction(TabGroupView::tr("Mobile Version"), q,
                                              [this, mobileItems, allMobile] { setMobile(mobileItems, !allMobile); });
            mobile->setObjectName(QStringLiteral("mobileVersionAction"));
            mobile->setCheckable(true);
            mobile->setChecked(allMobile);
        }
        if (!chromeItems.isEmpty()) {
            const bool allNewer = std::all_of(chromeItems.begin(), chromeItems.end(), [this](const QString &id) {
                const Item *item = model.anyItem(id);
                return item && reportsNewerChrome(item->config);
            });
            QAction *newer = menu->addAction(TabGroupView::tr("Report Newer Chrome Version"), q,
                                             [this, chromeItems, allNewer] { setNewerChrome(chromeItems, !allNewer); });
            newer->setObjectName(QStringLiteral("newerChromeAction"));
            newer->setCheckable(true);
            newer->setChecked(allNewer);
        }
        if (!browserOnlyItems.isEmpty()) {
            const bool allBrowser =
                std::all_of(browserOnlyItems.begin(), browserOnlyItems.end(), [this](const QString &id) {
                    const Item *item = model.anyItem(id);
                    return item && opensOnlyInBrowser(item->config);
                });
            QAction *browserOnly =
                menu->addAction(TabGroupView::tr("Open Only in Browser"), q, [this, browserOnlyItems, allBrowser] {
                    setBrowserOnly(browserOnlyItems, !allBrowser);
                });
            browserOnly->setObjectName(QStringLiteral("browserOnlyAction"));
            browserOnly->setCheckable(true);
            browserOnly->setChecked(allBrowser);
        }
        menu->addSeparator();
    }

    // The menu of several selected tabs. Commands that make sense for one
    // tab only, such as Rename, are left out; Move to… moves the items, and
    // files those of Inbox entries, to one tab group, and leaves the
    // temporary tabs, which only close. In a tab group, Add to Focus adds
    // the items; in a focus tab group, Move to Focus moves them.
    void fillSelectionMenu(QMenu *menu, const QStringList &ids)
    {
        QStringList items;
        QStringList temporary;
        bool hasAddress = false;
        for (const QString &id : ids) {
            (TabStrip::isTemporaryId(id) ? temporary : items) << id;
            hasAddress = hasAddress || !addressOf(id).isEmpty();
        }
        addPageActions(menu, ids);
        menu->addAction(TabGroupView::tr("Copy Addresses"), q, [this, ids] { copyAddresses(ids); })
            ->setEnabled(hasAddress);
        addOpenInBrowserActions(menu, ids, hasAddress);
        if (!items.isEmpty())
            menu->addAction(TabGroupView::tr("Move to…"), q, [this, items] { services.actions.moveItemsTo(items); });
        // In a focus tab group every selected tab closes, the items' tabs by
        // removing their references.
        if (focus()) {
            services.actions.addMoveToFocusMenu(menu, items);
            services.actions.addFavoriteAction(menu, items);
            menu->addSeparator();
            menu->addAction(TabGroupView::tr("Close %1 Tabs").arg(ids.size()), q, [this, ids] { closeTabs(ids); });
            return;
        }
        if (!items.isEmpty()) {
            services.actions.addFocusMenu(menu, items);
            services.actions.addFavoriteAction(menu, items);
        }
        if (temporary.isEmpty())
            return;
        menu->addSeparator();
        menu->addAction(temporary.size() == 1 ? TabGroupView::tr("Close Temporary Tab")
                                              : TabGroupView::tr("Close %1 Temporary Tabs").arg(temporary.size()),
                        q, [this, temporary] { closeTabs(temporary); });
    }

    void showMenu(int index, const QPoint &globalPos)
    {
        QMenu menu(q);
        menu.setObjectName(QStringLiteral("tabMenu"));
        fillMenu(&menu, index);
        menu.exec(globalPos);
    }

    // Sets the header's palette only when its colour differs, so a palette
    // change does not lead to another.
    //
    // A tab group's header takes its group's colour; a focus tab group's
    // takes its own colour, mixed the same way.
    void tint()
    {
        QColor colour;
        if (!focus())
            colour = QColor(groupcolours::ofTabGroup(model, tabGroupId));
        else if (const FocusGroup *group = model.focusGroup(tabGroupId))
            colour = tints::tabGroupColour(group->colour, QApplication::palette());
        const QPalette app = QApplication::palette();
        const QColor wanted = tints::mix(app.color(QPalette::Window),
                                         colour.isValid() ? colour : app.color(QPalette::Highlight),
                                         tints::itemStripStrength);
        if (header->autoFillBackground() && header->palette().color(QPalette::Window) == wanted)
            return;
        tints::tintHeader(header, tints::itemStripStrength, colour);
    }
};

TabGroupView::TabGroupView(PageServices &services, const QString &id, Source source, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, services, id, source))
{
    d->header = new QWidget(this);
    d->header->setObjectName(QStringLiteral("tabGroupHeader"));
    d->strip = new TabStrip(d->header);
    // A focus tab group's tabs close by removing their references.
    d->strip->setClosable(d->focus());
    d->addButton = new QToolButton(d->header);
    d->addButton->setObjectName(QStringLiteral("addButton"));
    d->addButton->setIcon(lineIcon(QStringLiteral("add")));
    d->addButton->setAutoRaise(true);
    d->addButton->setToolTip(tr("New Web Page"));
    d->addButton->setPopupMode(QToolButton::MenuButtonPopup);
    auto *addMenu = new QMenu(d->addButton);
    addMenu->setObjectName(QStringLiteral("addMenu"));
    // Filled as it opens, so plugins installed since are listed.
    connect(addMenu, &QMenu::aboutToShow, this, [this, addMenu] {
        addMenu->clear();
        d->fillNewMenu(addMenu);
    });
    d->fillNewMenu(addMenu);
    d->addButton->setMenu(addMenu);
    connect(d->addButton, &QToolButton::clicked, this, [this] { addBlankPage(); });
    d->toolbars = new QStackedWidget(d->header);
    d->toolbars->setObjectName(QStringLiteral("toolbars"));
    d->toolbars->hide();

    auto *stripRow = new QHBoxLayout;
    stripRow->setContentsMargins(0, 0, 0, 0);
    stripRow->setSpacing(2);
    stripRow->addWidget(d->strip, 1);
    stripRow->addWidget(d->addButton);
    auto *headerLayout = new QVBoxLayout(d->header);
    headerLayout->setContentsMargins(6, 4, 6, 4);
    headerLayout->setSpacing(2);
    headerLayout->addLayout(stripRow);
    headerLayout->addWidget(d->toolbars);

    d->stack = new QStackedWidget(this);
    d->stack->setObjectName(QStringLiteral("views"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->header);
    layout->addWidget(d->stack, 1);

    if (services.itemIcons) {
        connect(services.itemIcons, &ItemIcons::changed, this, [this] {
            for (auto it = d->tabs.cbegin(); it != d->tabs.cend(); ++it)
                d->refreshTab(it.key());
        });
    }

    d->loader = new TabLoader(this);
    // A focus tab group loads all its pages: they do not count towards the pool.
    d->loader->setFull([this] { return d->pool() && d->pool()->isFull(); });
    d->watcher = new ViewWatcher;
    d->watcher->setParent(this);
    d->watcher->visibilityChanged = [this](ItemView *view, bool shown) { d->visibilityChanged(view, shown); };

    connect(d->strip, &QTabBar::currentChanged, this, [this] { d->showCurrent(); });
    connect(d->strip, &TabStrip::closeRequested, this, [this](int index) { d->closeTab(index); });
    connect(d->strip, &TabStrip::keepRequested, this, [this](int index) { d->keep(index); });
    // A temporary tab has no item to edit.
    connect(d->strip, &TabStrip::editRequested, this, [this](int index) {
        const QString id = d->strip->itemAt(index);
        if (!TabStrip::isTemporaryId(id))
            d->services.actions.editItem(id);
    });
    connect(d->strip, &TabStrip::tabDragged, this, [this](const QString &id) { d->tabDragged(id); });
    connect(d->strip, &TabStrip::urlsDropped, this,
            [this](int index, const QList<QUrl> &urls) { d->addUrls(index, urls); });
    connect(d->strip, &TabStrip::menuRequested, this,
            [this](int index, const QPoint &pos) { d->showMenu(index, pos); });

    // Only the tab group's own task, project and group matter, but a task
    // that gains it, as when it moves, is found through the model. A focus
    // tab group's items may be in any task, any project may go to the trash
    // with them, and any Inbox entry may hold one: it syncs on each change.
    // A task added, as a task file that arrives from sync, may hold items a
    // focus tab group names, or this tab group after a move.
    const Model &model = services.model;
    const auto taskAddedOrChanged = [this](const QString &taskId) {
        const Task *task = d->model.taskOfTabGroup(d->tabGroupId);
        if (d->focus() || taskId == d->taskId || (task && task->id == taskId))
            d->sync();
    };
    connect(&model, &Model::taskAdded, this, taskAddedOrChanged);
    connect(&model, &Model::taskChanged, this, taskAddedOrChanged);
    connect(&model, &Model::taskRemoved, this, [this](const QString &taskId) {
        if (d->focus() || taskId == d->taskId)
            d->sync();
    });
    const auto projectOrGroup = [this](const QString &placeId) {
        if (d->focus() || placeId == d->projectId || placeId == d->groupId)
            d->sync();
    };
    connect(&model, &Model::projectChanged, this, projectOrGroup);
    connect(&model, &Model::projectRemoved, this, projectOrGroup);
    connect(&model, &Model::groupChanged, this, projectOrGroup);
    connect(&model, &Model::groupRemoved, this, projectOrGroup);
    // The workspace's default profile is the items' too.
    connect(&model, &Model::workspaceChanged, this, [this] { d->sync(); });
    connect(&model, &Model::modelReset, this, [this] { d->sync(); });
    // Focus tab groups decide which items a focus tab group shows. A tab
    // group shows its items whether or not they are in focus.
    const auto anyFocusGroup = [this] {
        if (d->focus())
            d->sync();
    };
    connect(&model, &Model::focusGroupAdded, this, anyFocusGroup);
    connect(&model, &Model::focusGroupChanged, this, anyFocusGroup);
    connect(&model, &Model::focusGroupRemoved, this, anyFocusGroup);
    const auto inboxEntry = [this] {
        if (d->focus())
            d->sync();
    };
    connect(&model, &Model::inboxEntryAdded, this, inboxEntry);
    connect(&model, &Model::inboxEntryChanged, this, inboxEntry);
    connect(&model, &Model::inboxEntryRemoved, this, inboxEntry);

    if (ProfileManager *profiles = services.web.profiles) {
        connect(profiles, &ProfileManager::profileClearing, this,
                [this](const QString &id) { d->profileClearing(id); });
        connect(profiles, &ProfileManager::profileCleared, this, [this](const QString &id) { d->profileCleared(id); });
        connect(profiles, &ProfileManager::profileRemoved, this, [this](const QString &id) { d->profileRemoved(id); });
    }
    if (PageUnloader *unloader = services.web.unloader) {
        connect(unloader, &PageUnloader::unloadRequested, this, [this] { d->unloadAll(); });
        connect(unloader, &PageUnloader::resumed, this, [this] { d->resumeAfterUnload(); });
    }

    d->sync();
    d->constructed = true;
}

// The views go first, while this view can still hear them: a view's
// destructor may save into the model.
TabGroupView::~TabGroupView()
{
    d->removed = true;
    disconnect(&d->model, nullptr, this, nullptr);
    d->loader->stop();
    // Its pages go with it: no other view may take them any more.
    if (PageOwners *owners = d->owners())
        owners->dropAll(d.get());
    const QList<QString> ids = d->tabs.keys();
    for (const QString &id : ids)
        d->dropView(d->tabs.take(id).view, false);
}

QString TabGroupView::tabGroupId() const { return d->tabGroupId; }

TabGroupView::Source TabGroupView::source() const { return d->source; }

void TabGroupView::startLoading()
{
    if (d->started || d->removed)
        return;
    d->started = true;
    d->startLoading();
}

void TabGroupView::savePending()
{
    for (const auto &tab : std::as_const(d->tabs))
        if (tab.view)
            tab.view->savePending();
}

QString TabGroupView::currentItemId() const { return d->currentItem; }

void TabGroupView::setCurrentItem(const QString &itemId)
{
    if (!itemId.isEmpty())
        d->select(itemId);
}

TabStrip *TabGroupView::strip() const { return d->strip; }

QWidget *TabGroupView::header() const { return d->header; }

ItemView *TabGroupView::viewOf(const QString &itemId) const { return d->tabs.value(itemId).view; }

ItemView *TabGroupView::currentView() const { return d->tabs.value(d->currentTab).view; }

QUrl TabGroupView::currentAddress() const { return d->currentTab.isEmpty() ? QUrl() : d->addressOf(d->currentTab); }

int TabGroupView::temporaryCount() const
{
    int count = 0;
    for (int i = 0; i < d->strip->count(); ++i) {
        if (d->strip->isTemporary(i))
            ++count;
    }
    return count;
}

void TabGroupView::addBlankPage()
{
    const QString id = d->focus() ? d->services.actions.addNewToFocus(d->tabGroupId, webKind)
                                  : d->services.actions.addBlankPage(d->tabGroupId);
    if (id.isEmpty())
        return;
    setCurrentItem(id);
    if (ItemView *view = viewOf(id))
        view->focusAddress();
}

void TabGroupView::addMarkdownNote()
{
    const QString id = d->focus() ? d->services.actions.addNewToFocus(d->tabGroupId, markdownKind)
                                  : d->services.actions.newItem(d->tabGroupId, markdownKind);
    if (!id.isEmpty())
        setCurrentItem(id);
}

bool TabGroupView::isFocus() const { return d->focus(); }

void TabGroupView::addChoice(const NewItemChoice &choice)
{
    if (choice.kindId == webKind) {
        addBlankPage();
        return;
    }
    if (choice.kindId == markdownKind) {
        addMarkdownNote();
        return;
    }
    // addNewToFocus() makes web pages and notes only.
    if (d->focus())
        return;
    const QString id = d->services.actions.addChoice(d->tabGroupId, choice);
    if (!id.isEmpty())
        setCurrentItem(id);
}

// The selected tabs, which hold the current one. In a tab group, only the
// temporary ones close.
void TabGroupView::closeCurrent() { d->closeTabs(d->strip->selectedIds()); }

void TabGroupView::keepCurrent() { d->keep(d->strip->currentIndex()); }

void TabGroupView::selectNext()
{
    const int count = d->strip->count();
    if (count > 0)
        d->strip->setCurrentIndex((d->strip->currentIndex() + 1) % count);
}

void TabGroupView::selectPrevious()
{
    const int count = d->strip->count();
    if (count > 0)
        d->strip->setCurrentIndex((d->strip->currentIndex() - 1 + count) % count);
}

void TabGroupView::selectIndex(int index)
{
    const int count = d->strip->count();
    if (count == 0)
        return;
    if (index < 0)
        d->strip->setCurrentIndex(count - 1);
    else if (index < count)
        d->strip->setCurrentIndex(index);
}

void TabGroupView::pasteAddress()
{
    const QList<QUrl> urls = clipboardAddresses();
    if (!urls.isEmpty())
        d->addUrls(d->strip->currentIndex() + 1, urls);
}

void TabGroupView::openTemporaryTab(const QUrl &url)
{
    const QString opener = d->currentTab;
    const QString id = d->addTemporary(opener, url, d->tabs.value(opener).profile);
    if (id.isEmpty())
        return;
    d->tabs[id].view->load();
    d->select(id);
}

// The current view loads as it is shown, before this; the others load in
// stages from the first show on.
void TabGroupView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    startLoading();
}

// The header's tint is mixed into the application's window colour, so it is
// mixed again when the system changes between light and dark. Such a change
// reaches changeEvent() as PaletteChange; ApplicationPaletteChange is handled
// too, in case a later Qt delivers it.
void TabGroupView::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        d->tint();
    QWidget::changeEvent(event);
}

} // namespace mirantepages
