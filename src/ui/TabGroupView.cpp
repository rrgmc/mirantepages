#include "ui/TabGroupView.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/ItemContexts.h"
#include "ui/ItemPlaceholder.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/PageServices.h"
#include "ui/TabLoader.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "web/IconCache.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QMenu>
#include <QPalette>
#include <QPointer>
#include <QSet>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineNewWindowRequest>

#include <algorithm>
#include <functional>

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

struct TabGroupView::Private : TabHost {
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

    Private(TabGroupView *q, PageServices &services, const QString &tabGroupId)
        : q(q), services(services), model(services.model), kinds(services.kinds), tabGroupId(tabGroupId)
    {
    }

    TabGroupView *q;
    PageServices &services;
    const Model &model;
    const KindRegistry &kinds;
    const QString tabGroupId;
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
    bool started = false;       // shown once: staged loading has begun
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
        if (request.destination() != QWebEngineNewWindowRequest::InNewBackgroundTab)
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
        addPageItem(url, {}, tabs.value(openerId).profile, rightOf(openerItem(openerId)), edits::newId());
    }

    // Lookups.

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
        const Item *item = model.item(id);
        const ItemKind *kind = item ? kinds.find(item->kind) : nullptr;
        return kind ? QUrl(kind->address(item->config)) : QUrl();
    }

    // Tabs.

    // The item's icon (ItemIcons), or without ItemIcons the page's icon when
    // known, else the cached icon of its host, else the kind's line icon;
    // dimmed while a heavy view is unloaded.
    QIcon iconOf(const QString &id) const
    {
        const Tab tab = tabs.value(id);
        const Item *item = TabStrip::isTemporaryId(id) ? nullptr : model.item(id);
        QIcon icon;
        if (services.itemIcons) {
            icon = item ? services.itemIcons->icon(*item, addressOf(id), tab.pageIcon)
                        : services.itemIcons->pageIcon(webKind, addressOf(id), tab.pageIcon);
        } else {
            icon = tab.pageIcon;
            if (icon.isNull() && services.web.icons) {
                const QString host = addressOf(id).host();
                if (!host.isEmpty())
                    icon = services.web.icons->icon(host);
            }
            if (icon.isNull()) {
                const ItemKind *kind = kinds.find(item ? item->kind : webKind);
                icon = lineIcon(kind ? kind->iconName() : QStringLiteral("unknown"));
            }
        }
        if (tab.view && tab.view->isHeavy() && !tab.view->isLoaded()) {
            QIcon dimmed;
            dimmed.addPixmap(icon.pixmap(strip->iconSize(), strip->devicePixelRatioF(), QIcon::Disabled));
            return dimmed;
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
        const Item *item = model.item(id);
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
        ItemView *view = tab.view;
        tabs.insert(id, tab);
        const int index = strip->addTab(QString());
        strip->setTabData(index, id);
        stack->addWidget(view);
        view->installEventFilter(watcher);
        QObject::connect(view, &ItemView::loadedChanged, q, [this, view](bool loaded) { loadedChanged(view, loaded); });
        refreshTab(id);
    }

    // Takes a view out of the stack and the pool, and deletes it. Its toolbar
    // goes back to it first, so it goes with the view, which owns it. A view
    // made again is deleted later, since the change that makes it again may
    // come from inside it.
    void dropView(ItemView *view, bool later)
    {
        if (!view)
            return;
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
        if (later) {
            view->hide();
            view->setParent(nullptr);
            view->deleteLater();
            return;
        }
        delete view;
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

    void makeItemTab(const Item &item)
    {
        Tab tab;
        tab.view = createItemView(services, item.id, *this);
        if (!tab.view)
            return;
        tab.kind = item.kind;
        tab.profile = profileOfItem(item.id);
        tab.config = item.config;
        addTab(item.id, tab);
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
        dropView(old, true);
        tab.view = nullptr;
        ItemView *view = createItemView(services, item.id, *this);
        if (!view) {
            tabs.remove(item.id);
            strip->removeTab(strip->indexOfItem(item.id));
            return;
        }
        tab.view = view;
        tab.kind = item.kind;
        tab.profile = profileOfItem(item.id);
        tab.config = item.config;
        tab.pageIcon = QIcon();
        stack->insertWidget(at < 0 ? stack->count() : at, view);
        view->installEventFilter(watcher);
        QObject::connect(view, &ItemView::loadedChanged, q, [this, view](bool loaded) { loadedChanged(view, loaded); });
        if (wasCurrent) {
            stack->setCurrentWidget(view);
            showToolbar(view);
        }
        if (wasLoaded && !view->isLoaded())
            view->load();
    }

    // Brings an item's tab up to date with the item.
    void updateItemTab(const Item &item)
    {
        Tab &tab = tabs[item.id];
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
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        const Task *task = model.taskOfTabGroup(tabGroupId);
        // Gone from every task: a move made elsewhere may arrive as two task
        // files, the source first. The view keeps its tabs, and closes on the
        // next turn of the event loop only if the tab group is still gone.
        if (!tabGroup || !task) {
            if (!checkQueued) {
                checkQueued = true;
                QMetaObject::invokeMethod(q, [this] { checkGone(); }, Qt::QueuedConnection);
            }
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
        // The items, copied, since a view deleted below may change the model.
        const std::vector<Item> items = tabGroup->items;
        const QStringList nowShown{tabGroup->name, tabGroup->colour, group ? group->name : QString(),
                                   project ? project->name : QString(), task->title, task->colour};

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
                dropView(tabs.take(id).view, false);
            }
            for (const Item &item : items) {
                if (!tabs.contains(item.id))
                    makeItemTab(item);
                else
                    updateItemTab(item);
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

        if (nowShown != shown) {
            const bool first = shown.isEmpty();
            shown = nowShown;
            if (!first)
                emit q->tabGroupChanged();
        }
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
        if (model.taskOfTabGroup(tabGroupId))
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
        ItemView *view = tabs.value(id).view;
        if (view)
            stack->setCurrentWidget(view);
        showToolbar(view);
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
        if (!view->isHeavy())
            return;
        if (visible && !view->isLoaded()) {
            view->load();
            return;
        }
        if (services.web.pool && view->isLoaded())
            services.web.pool->setVisible(view, visible);
    }

    void loadedChanged(ItemView *view, bool loaded)
    {
        if (ViewPool *pool = services.web.pool) {
            if (loaded) {
                QPointer<ItemView> guarded(view);
                pool->add(view, [guarded] {
                    if (guarded)
                        guarded->unload();
                });
                pool->setVisible(view, view->isVisible());
            } else {
                pool->remove(view);
            }
        }
        refreshTab(idOf(view));
    }

    // The current tab has loaded by now, as it was shown: the others load
    // in stages, those right of it first, then those left of it.
    void startLoading()
    {
        QList<ItemView *> views;
        const int current = strip->currentIndex();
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

    // Only a shown view loads: a hidden one loads when it is shown.
    void profileCleared(const QString &profileId)
    {
        const Tab tab = tabs.value(currentTab);
        if (q->isVisible() && tab.profile == profileId && tab.view && tab.view->isHeavy() && !tab.view->isLoaded())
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

    // Only a temporary tab closes. An item's tab stays: an item is removed
    // from the sidebar only, so a slip on the tab strip loses nothing.
    void closeTab(int index)
    {
        if (index < 0 || index >= strip->count())
            return;
        const QString id = strip->itemAt(index);
        if (!TabStrip::isTemporaryId(id))
            return;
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

    // Closes the temporary tabs among these, as the selected ones.
    void closeTabs(const QStringList &ids)
    {
        for (const QString &id : ids)
            closeTab(strip->indexOfItem(id));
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
        addPageItem(url, tab.title, tab.profile, rightOf(openerItem(temporary)), itemId);
        // Found by the sync that the new item caused, or refused.
        kept.remove(itemId);
    }

    // A web page item for url, before beforeId, as Keep and Add Link to Tab
    // Group make it. A page opened from an item with its own profile is in
    // that profile: the new item names it, unless it would inherit it.
    void addPageItem(const QUrl &url, const QString &title, const QString &profile, const QString &beforeId,
                     const QString &itemId)
    {
        if (profile.isEmpty() || profile == profiles::ofTabGroup(model, tabGroupId)) {
            services.actions.addPage(tabGroupId, url, title, beforeId, itemId);
        } else if (const ItemKind *kind = kindFor(url)) {
            const QJsonObject config = kind->configFromUrl(url);
            Item item = edits::newItem(kind->id(), title.isEmpty() ? kind->defaultTitle(config) : title, config);
            item.id = itemId;
            item.titleFromPage = true;
            item.profile = profile;
            services.actions.addItem(tabGroupId, item, beforeId);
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
        QStringList modelOrder;
        if (const TabGroup *tabGroup = model.tabGroup(tabGroupId)) {
            for (const Item &item : tabGroup->items)
                modelOrder << item.id;
        }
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
            for (const QString &each : std::as_const(block))
                services.actions.moveItem(each, tabGroupId, before);
            sync();
            return;
        }
        if (itemTabIds() != modelOrder)
            services.actions.moveItem(id, tabGroupId, itemFrom(index + 1));
        // Puts the strip back in the model's order if the move was refused.
        sync();
    }

    void addUrls(int index, const QList<QUrl> &urls)
    {
        const QString before = itemFrom(index);
        QString first;
        for (const QUrl &url : urls) {
            const QString id = services.actions.addPage(tabGroupId, url, QString(), before);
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

    void openInBrowser(const QString &id) { openInBrowser(QStringList{id}); }

    // The tabs' addresses, in their order, in one call, so the extension
    // opens them together.
    void openInBrowser(const QStringList &ids)
    {
        QList<QUrl> urls;
        for (const QString &id : ids) {
            if (const QUrl url = addressOf(id); !url.isEmpty())
                urls << url;
        }
        if (services.web.opener && !urls.isEmpty())
            services.web.opener->open(urls);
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

    QString openInBrowserText() const
    {
        return services.web.opener ? services.web.opener->actionText() : TabGroupView::tr("Open in Browser");
    }

    // The tab's context menu, or the empty strip's for index -1. Commands
    // find their tab again by id, since the menu lets the model change.
    void fillMenu(QMenu *menu, int index)
    {
        if (index < 0 || index >= strip->count()) {
            menu->addAction(TabGroupView::tr("New Web Page"), q, [this] { q->addBlankPage(); });
            menu->addAction(TabGroupView::tr("New Markdown Note"), q, [this] { q->addMarkdownNote(); });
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
        } else {
            menu->addAction(TabGroupView::tr("Duplicate"), q, [this, id] { services.actions.duplicateItem(id); });
            menu->addAction(TabGroupView::tr("Rename…"), q, [this, id] { services.actions.editItem(id); });
            menu->addSeparator();
        }
        addPageActions(menu, ids);
        menu->addAction(TabGroupView::tr("Copy Address"), q, [this, id] { copyAddress(id); })->setEnabled(hasAddress);
        menu->addAction(openInBrowserText(), q, [this, id] { openInBrowser(id); })
            ->setEnabled(hasAddress && services.web.opener);
        if (!TabStrip::isTemporaryId(id)) {
            menu->addAction(TabGroupView::tr("Move to…"), q, [this, id] { services.actions.moveItemTo(id); });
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
            const Item *item = model.item(id);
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
            if (const Item *item = model.item(id))
                services.actions.setItemConfig(id, withoutZoom(item->config));
        }
    }

    // Puts every item in the mobile version, or every one back in the
    // desktop version. The views follow the config and reload.
    void setMobile(const QStringList &items, bool on)
    {
        for (const QString &id : items) {
            const Item *item = model.item(id);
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
            const Item *item = model.item(id);
            if (!item)
                continue;
            services.actions.setItemConfig(id, withNewerChrome(item->config, on));
        }
    }

    // Reload, Back to Saved while a page is away from its saved address, and
    // Rename to Page Title while an item's page shows another title, for
    // pages; Reset Zoom, enabled while an item keeps a zoom; and
    // Mobile Version and Report Newer Chrome for the items that have them,
    // each checked when all of them have it on (decisions 0041 and 0056).
    void addPageActions(QMenu *menu, const QStringList &ids)
    {
        const QList<ItemView *> views = viewsOf(ids);
        const bool heavy = std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isHeavy(); });
        const bool away =
            std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isAwayFromSaved(); });
        const QStringList zoomItems = itemsWhoseKind(ids, &ItemKind::hasZoom);
        const QStringList mobileItems = itemsWhoseKind(ids, &ItemKind::hasMobileVersion);
        const QStringList chromeItems = itemsWhoseKind(ids, &ItemKind::hasNewerChrome);
        if (!heavy && zoomItems.isEmpty() && mobileItems.isEmpty() && chromeItems.isEmpty())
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
                const Item *item = model.item(id);
                return item && hasSavedZoom(item->config);
            });
            QAction *reset =
                menu->addAction(TabGroupView::tr("Reset Zoom"), q, [this, zoomItems] { resetZoom(zoomItems); });
            reset->setObjectName(QStringLiteral("resetZoomAction"));
            reset->setEnabled(zoomed);
        }
        if (!mobileItems.isEmpty()) {
            const bool allMobile = std::all_of(mobileItems.begin(), mobileItems.end(), [this](const QString &id) {
                const Item *item = model.item(id);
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
                const Item *item = model.item(id);
                return item && reportsNewerChrome(item->config);
            });
            QAction *newer = menu->addAction(TabGroupView::tr("Report Newer Chrome Version"), q,
                                             [this, chromeItems, allNewer] { setNewerChrome(chromeItems, !allNewer); });
            newer->setObjectName(QStringLiteral("newerChromeAction"));
            newer->setCheckable(true);
            newer->setChecked(allNewer);
        }
        menu->addSeparator();
    }

    // The menu of several selected tabs. Commands that make sense for one
    // tab only, such as Rename, are left out; Move to… moves the items, and
    // leaves the temporary tabs, which only close.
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
        menu->addAction(openInBrowserText(), q, [this, ids] { openInBrowser(ids); })
            ->setEnabled(hasAddress && services.web.opener);
        if (!items.isEmpty())
            menu->addAction(TabGroupView::tr("Move to…"), q, [this, items] { services.actions.moveItemsTo(items); });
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
    void tint()
    {
        const QColor colour(groupcolours::ofTabGroup(model, tabGroupId));
        const QPalette app = QApplication::palette();
        const QColor wanted = tints::mix(app.color(QPalette::Window),
                                         colour.isValid() ? colour : app.color(QPalette::Highlight),
                                         tints::itemStripStrength);
        if (header->autoFillBackground() && header->palette().color(QPalette::Window) == wanted)
            return;
        tints::tintHeader(header, tints::itemStripStrength, colour);
    }
};

TabGroupView::TabGroupView(PageServices &services, const QString &tabGroupId, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, services, tabGroupId))
{
    d->header = new QWidget(this);
    d->header->setObjectName(QStringLiteral("tabGroupHeader"));
    d->strip = new TabStrip(d->header);
    d->addButton = new QToolButton(d->header);
    d->addButton->setObjectName(QStringLiteral("addButton"));
    d->addButton->setIcon(lineIcon(QStringLiteral("add")));
    d->addButton->setAutoRaise(true);
    d->addButton->setToolTip(tr("New Web Page"));
    d->addButton->setPopupMode(QToolButton::MenuButtonPopup);
    auto *addMenu = new QMenu(d->addButton);
    addMenu->addAction(tr("New Web Page"), this, [this] { addBlankPage(); });
    addMenu->addAction(tr("New Markdown Note"), this, [this] { addMarkdownNote(); });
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
    d->loader->setFull([this] { return d->services.web.pool && d->services.web.pool->isFull(); });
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
    // that gains it, as when it moves, is found through the model.
    const Model &model = services.model;
    connect(&model, &Model::taskChanged, this, [this](const QString &id) {
        const Task *task = d->model.taskOfTabGroup(d->tabGroupId);
        if (id == d->taskId || (task && task->id == id))
            d->sync();
    });
    connect(&model, &Model::taskRemoved, this, [this](const QString &id) {
        if (id == d->taskId)
            d->sync();
    });
    const auto projectOrGroup = [this](const QString &id) {
        if (id == d->projectId || id == d->groupId)
            d->sync();
    };
    connect(&model, &Model::projectChanged, this, projectOrGroup);
    connect(&model, &Model::projectRemoved, this, projectOrGroup);
    connect(&model, &Model::groupChanged, this, projectOrGroup);
    connect(&model, &Model::groupRemoved, this, projectOrGroup);
    // The workspace's default profile is the items' too.
    connect(&model, &Model::workspaceChanged, this, [this] { d->sync(); });
    connect(&model, &Model::modelReset, this, [this] { d->sync(); });

    if (ProfileManager *profiles = services.web.profiles) {
        connect(profiles, &ProfileManager::profileClearing, this,
                [this](const QString &id) { d->profileClearing(id); });
        connect(profiles, &ProfileManager::profileCleared, this, [this](const QString &id) { d->profileCleared(id); });
        connect(profiles, &ProfileManager::profileRemoved, this, [this](const QString &id) { d->profileRemoved(id); });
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
    const QList<QString> ids = d->tabs.keys();
    for (const QString &id : ids)
        d->dropView(d->tabs.take(id).view, false);
}

QString TabGroupView::tabGroupId() const { return d->tabGroupId; }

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
    const QString id = d->services.actions.addBlankPage(d->tabGroupId);
    if (id.isEmpty())
        return;
    setCurrentItem(id);
    if (ItemView *view = viewOf(id))
        view->focusAddress();
}

void TabGroupView::addMarkdownNote()
{
    const QString id = d->services.actions.newItem(d->tabGroupId, markdownKind);
    if (!id.isEmpty())
        setCurrentItem(id);
}

// The selected tabs, which hold the current one.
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
    if (d->started || d->removed)
        return;
    d->started = true;
    d->startLoading();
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
