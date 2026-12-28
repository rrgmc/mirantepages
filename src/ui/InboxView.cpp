#include "ui/InboxView.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/DisplayNames.h"
#include "ui/DragData.h"
#include "ui/ItemContexts.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/PageServices.h"
#include "web/PageUnloader.h"
#include "web/ProfileManager.h"
#include "web/WebPage.h"

#include <QAction>
#include <QDateTime>
#include <QDrag>
#include <QHeaderView>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QSet>
#include <QShowEvent>
#include <QStackedWidget>
#include <QTabBar>
#include <QWebEngineNewWindowRequest>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

enum Column { TitleColumn, AddressColumn, ArrivedColumn, FromColumn, ColumnCount };

// When an entry arrived, in this computer's time zone and the locale's short
// format. A date that cannot be read is shown as stored.
QString localDateTime(const QString &addedAt)
{
    const QDateTime when = QDateTime::fromString(addedAt, Qt::ISODate);
    if (!when.isValid())
        return addedAt;
    return QLocale().toString(when.toLocalTime(), QLocale::ShortFormat);
}

QString entryId(const QTreeWidgetItem *row) { return row->data(TitleColumn, Qt::UserRole).toString(); }

// The list, whose drags carry the selected entries' ids for the sidebar.
class InboxList : public QTreeWidget {
public:
    using QTreeWidget::QTreeWidget;

protected:
    QStringList mimeTypes() const override { return {dragdata::inboxMimeType()}; }

    // The ids in list order, whatever the order of the selection.
    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        QList<QTreeWidgetItem *> sorted = items;
        std::sort(sorted.begin(), sorted.end(), [this](QTreeWidgetItem *a, QTreeWidgetItem *b) {
            return indexOfTopLevelItem(a) < indexOfTopLevelItem(b);
        });
        QStringList ids;
        for (const QTreeWidgetItem *row : sorted)
            ids.append(entryId(row));
        return dragdata::makeInbox(ids);
    }

    // The base class removes the dragged rows after a move. Here the drop
    // target files the entries, and the model's change refills the list.
    void startDrag(Qt::DropActions supportedActions) override
    {
        const QList<QTreeWidgetItem *> items = selectedItems();
        if (items.isEmpty())
            return;
        auto *drag = new QDrag(this);
        drag->setMimeData(mimeData(items));
        drag->exec(supportedActions, Qt::MoveAction);
    }
};

} // namespace

// The Inbox's view is the TabHost of its previews: a page that opens a new
// tab opens another preview.
struct InboxView::Private : TabHost {
    // One preview tab: its page, in a container with the page's toolbar.
    struct Preview {
        ItemView *view = nullptr;
        QWidget *page = nullptr;
        QString entryId;     // empty for a page opened by another preview
        QString profileId;   // the profile its pages open in
        QUrl url;            // the address it opened with
        QIcon loaded;        // the icon its page reported
    };

    Private(InboxView *q, const Model &model, const KindRegistry &kinds) : q(q), model(model), kinds(kinds) {}

    InboxView *q;
    const Model &model;
    const KindRegistry &kinds;
    PageServices *services = nullptr;
    const GroupFilter *filter = nullptr;
    QTabBar *tabs = nullptr;            // "Entries", then the previews
    QStackedWidget *stack = nullptr;    // the list's page, then the previews' pages
    QWidget *entriesPage = nullptr;
    std::vector<Preview> previews;      // in tab order, after "Entries"
    QTreeWidget *list = nullptr;
    QAction *moveAction = nullptr;
    QAction *newTabGroupAction = nullptr;
    QAction *removeAction = nullptr;

    QStringList selectedIds() const
    {
        QStringList ids;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            const QTreeWidgetItem *row = list->topLevelItem(i);
            if (row->isSelected())
                ids.append(entryId(row));
        }
        return ids;
    }

    // Selects the rows of ids, and makes the first of them current.
    void select(const QStringList &ids)
    {
        const QSet<QString> wanted(ids.cbegin(), ids.cend());
        list->clearSelection();
        QTreeWidgetItem *first = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            QTreeWidgetItem *row = list->topLevelItem(i);
            if (!wanted.contains(entryId(row)))
                continue;
            if (!first) {
                first = row;
                list->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
            }
            row->setSelected(true);
        }
    }

    // The list is made again on every change, as the Inbox is short, keeping
    // the selection of the entries still present.
    void fill()
    {
        const QStringList selected = selectedIds();
        {
            const QSignalBlocker blocker(list);
            list->clear();
            for (const InboxEntry *entry : model.inboxEntries()) {
                if (!groupfilter::showsInboxEntry(filter, *entry))
                    continue;
                const Item &item = entry->item;
                const ItemKind *kind = kinds.find(item.kind);
                auto *row = new QTreeWidgetItem(list);
                row->setData(TitleColumn, Qt::UserRole, entry->id);
                row->setIcon(TitleColumn, services && services->itemIcons
                                              ? services->itemIcons->icon(item)
                                              : lineIcon(kind ? kind->iconName() : QStringLiteral("unknown")));
                row->setText(TitleColumn, displaynames::itemTitle(item, kind));
                const QString address = kind ? kind->address(item.config) : QString();
                row->setText(AddressColumn, address);
                row->setToolTip(AddressColumn, address);
                row->setText(ArrivedColumn, localDateTime(item.addedAt));
                row->setToolTip(ArrivedColumn, item.addedAt);
                row->setText(FromColumn, entry->suggestedName);
            }
            select(selected);
        }
        updateActions();
    }

    // TabHost.

    void setTabTitle(ItemView *view, const QString &title) override
    {
        const int index = tabOf(view);
        if (index > 0 && !title.isEmpty()) {
            tabs->setTabText(index, title);
            tabs->setTabToolTip(index, title);
        }
    }

    void setTabIcon(ItemView *view, const QIcon &icon) override
    {
        const int index = tabOf(view);
        if (index <= 0)
            return;
        previews[std::size_t(index - 1)].loaded = icon;
        refreshPreviewIcon(index);
    }

    // A preview of an entry shows the entry's icon (ItemIcons); a page that
    // a preview opened shows its own.
    void refreshPreviewIcon(int index)
    {
        const Preview &preview = previews[std::size_t(index - 1)];
        ItemIcons *icons = services ? services->itemIcons : nullptr;
        if (!icons) {
            tabs->setTabIcon(index, preview.loaded);
            return;
        }
        const QUrl url = preview.view && !preview.view->currentUrl().isEmpty() ? preview.view->currentUrl()
                                                                              : preview.url;
        const InboxEntry *entry = preview.entryId.isEmpty() ? nullptr : model.inboxEntry(preview.entryId);
        tabs->setTabIcon(index, entry ? icons->icon(entry->item, url, preview.loaded)
                                      : icons->pageIcon(QStringLiteral("web"), url, preview.loaded));
    }

    void refreshPreviewIcons()
    {
        for (int index = 1; index <= int(previews.size()); ++index)
            refreshPreviewIcon(index);
    }

    void openTemporaryTab(ItemView *opener, const QUrl &url) override
    {
        if (ItemView *view = addPreview(url, profileOf(opener), {}, tabOf(opener) + 1)) {
            view->load();
            select(view);
        }
    }

    void openNewWindow(ItemView *opener, QWebEngineNewWindowRequest &request) override
    {
        ItemView *view = addPreview(request.requestedUrl(), profileOf(opener), {}, tabOf(opener) + 1);
        if (!view)
            return;
        if (!view->openRequest(request))
            view->load();
        if (showsNewTab(request))
            select(view);
    }

    // Previews.

    // The tab of a preview's view; 0, the list's, for none.
    int tabOf(const ItemView *view) const
    {
        for (std::size_t i = 0; i < previews.size(); ++i) {
            if (previews[i].view == view)
                return int(i) + 1;
        }
        return 0;
    }

    QString profileOf(const ItemView *view) const
    {
        const int index = tabOf(view);
        return index > 0 ? previews[std::size_t(index - 1)].profileId : QString();
    }

    // Adds a preview tab at index, not loaded and not current. nullptr when
    // no view can show the address.
    ItemView *addPreview(const QUrl &url, const QString &profileId, const QString &entryId, int index)
    {
        if (!services || !url.isValid())
            return nullptr;
        ItemView *view = createTemporaryView(*services, url, profileId, *this);
        if (!view)
            return nullptr;
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        if (QWidget *toolbar = view->toolbar())
            layout->addWidget(toolbar);
        layout->addWidget(view, 1);
        index = std::clamp(index, 1, tabs->count());
        previews.insert(previews.begin() + (index - 1), Preview{view, page, entryId, profileId, url, {}});
        stack->addWidget(page);
        const QSignalBlocker blocker(tabs);
        const QString title = url.host().isEmpty() ? url.toString() : url.host();
        tabs->insertTab(index, title);
        tabs->setTabToolTip(index, url.toString());
        refreshPreviewIcon(index);
        return view;
    }

    void select(const ItemView *view)
    {
        const int index = tabOf(view);
        if (index > 0)
            tabs->setCurrentIndex(index);
        showCurrent();
    }

    // Shows the current tab's page. A preview unloaded while its profile was
    // cleared loads again.
    void showCurrent()
    {
        const int index = tabs->currentIndex();
        if (index > 0) {
            const Preview &preview = previews[std::size_t(index - 1)];
            // While the pages are unloaded, resumed() loads the shown one.
            const bool waits = services && services->web.unloader && services->web.unloader->hasUnloaded();
            if (preview.view->isHeavy() && !preview.view->isLoaded() && !waits)
                preview.view->load();
        }
        stack->setCurrentWidget(index > 0 ? previews[std::size_t(index - 1)].page : entriesPage);
    }

    // A profile's data is being cleared: its previews drop their pages. The
    // current one loads again once the profile is cleared, the others when
    // they are shown.
    void profileClearing(const QString &profileId)
    {
        for (const Preview &preview : previews) {
            if (preview.profileId == profileId && preview.view->isHeavy() && preview.view->isLoaded())
                preview.view->unload();
        }
    }

    // The app stayed hidden: the previews drop their pages. The current one
    // loads again when the Inbox shows. See
    // decision 0064.
    void unloadAll()
    {
        for (const Preview &preview : previews) {
            if (preview.view->isHeavy() && preview.view->isLoaded())
                preview.view->unload();
        }
    }

    void resumeAfterUnload()
    {
        if (q->isVisible())
            showCurrent();
    }

    void profileCleared(const QString &profileId)
    {
        const int index = tabs->currentIndex();
        if (index > 0 && previews[std::size_t(index - 1)].profileId == profileId)
            showCurrent();
    }

    // A profile was deleted: its previews close.
    void profileRemoved(const QString &profileId)
    {
        for (int index = int(previews.size()); index >= 1; --index) {
            if (previews[std::size_t(index - 1)].profileId == profileId)
                dropPreview(index, true);
        }
    }

    // Drops a preview's page. Its toolbar goes back to its view first, which
    // owns it.
    void dropPreview(int index, bool later)
    {
        if (index < 1 || index > int(previews.size()))
            return;
        const Preview preview = previews[std::size_t(index - 1)];
        previews.erase(previews.begin() + (index - 1));
        {
            const QSignalBlocker blocker(tabs);
            tabs->removeTab(index);
        }
        stack->removeWidget(preview.page);
        if (QWidget *toolbar = preview.view->toolbar()) {
            toolbar->hide();
            toolbar->setParent(preview.view);
        }
        if (later) {
            preview.page->hide();
            preview.page->deleteLater();
        } else {
            delete preview.page;
        }
        showCurrent();
    }

    void updateActions()
    {
        const bool any = !list->selectedItems().isEmpty();
        moveAction->setEnabled(any);
        newTabGroupAction->setEnabled(any);
        removeAction->setEnabled(any);
    }
};

InboxView::InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, model, kinds))
{
    // The tab bar of the list and the previews. The list's tab cannot close.
    d->tabs = new QTabBar(this);
    d->tabs->setObjectName(QStringLiteral("inboxTabs"));
    d->tabs->setDocumentMode(true);
    d->tabs->setDrawBase(false);
    d->tabs->setExpanding(false);
    d->tabs->setElideMode(Qt::ElideRight);
    d->tabs->setUsesScrollButtons(true);
    d->tabs->setTabsClosable(true);
    d->tabs->addTab(tr("Entries"));
    d->tabs->setTabButton(0, QTabBar::LeftSide, nullptr);
    d->tabs->setTabButton(0, QTabBar::RightSide, nullptr);
    d->stack = new QStackedWidget(this);
    d->stack->setObjectName(QStringLiteral("inboxPages"));
    d->entriesPage = new QWidget;
    d->stack->addWidget(d->entriesPage);
    connect(d->tabs, &QTabBar::currentChanged, this, [this] { d->showCurrent(); });
    connect(d->tabs, &QTabBar::tabCloseRequested, this, [this](int index) { d->dropPreview(index, true); });

    d->list = new InboxList(d->entriesPage);
    d->list->setObjectName(QStringLiteral("inboxList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Title"), tr("Address"), tr("Arrived"), tr("From")});
    d->list->setRootIsDecorated(false);
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setDragEnabled(true);
    d->list->setDragDropMode(QAbstractItemView::DragOnly);
    d->list->setDefaultDropAction(Qt::MoveAction);
    d->list->setContextMenuPolicy(Qt::CustomContextMenu);
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(ArrivedColumn, QHeaderView::ResizeToContents);
    d->list->header()->setSectionResizeMode(FromColumn, QHeaderView::ResizeToContents);

    // The commands act on the selection. Their keys work while the focus is
    // on the list's page, not in a preview, where M and Delete belong to the
    // page.
    const auto addCommand = [this](const QString &objectName, const QString &text,
                                   const QList<QKeySequence> &keys,
                                   void (InboxView::*signal)(const QStringList &)) {
        auto *action = new QAction(text, this);
        action->setObjectName(objectName);
        action->setShortcuts(keys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(action, &QAction::triggered, this, [this, signal] {
            const QStringList ids = selectedIds();
            if (!ids.isEmpty())
                emit(this->*signal)(ids);
        });
        d->entriesPage->addAction(action);
        return action;
    };
    QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
    if (platform::backspaceDeletes())
        removeKeys.append(QKeySequence(Qt::Key_Backspace));
    d->moveAction = addCommand(QStringLiteral("inboxMove"), tr("Move to…"), {QKeySequence(Qt::Key_M)},
                               &InboxView::moveRequested);
    d->newTabGroupAction = addCommand(QStringLiteral("inboxNewTabGroup"), tr("New Tab Group from Selection…"), {},
                                      &InboxView::newTabGroupRequested);
    d->removeAction = addCommand(QStringLiteral("inboxDelete"), tr("Delete"), removeKeys,
                                 &InboxView::removeRequested);

    auto *toolBar = new QToolBar(d->entriesPage);
    toolBar->setObjectName(QStringLiteral("inboxToolBar"));
    toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    toolBar->addAction(d->moveAction);
    toolBar->addAction(d->newTabGroupAction);
    toolBar->addAction(d->removeAction);

    connect(d->list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (!d->list->itemAt(pos))
            return;
        QMenu menu(this);
        menu.addAction(d->moveAction);
        menu.addAction(d->newTabGroupAction);
        menu.addSeparator();
        menu.addAction(d->removeAction);
        menu.exec(d->list->viewport()->mapToGlobal(pos));
    });
    connect(d->list, &QTreeWidget::itemSelectionChanged, this, [this] { d->updateActions(); });

    // Double-clicking an entry previews it.
    connect(d->list, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem *row) { preview(entryId(row)); });

    auto *entriesLayout = new QVBoxLayout(d->entriesPage);
    entriesLayout->setContentsMargins(0, 0, 0, 0);
    entriesLayout->setSpacing(0);
    entriesLayout->addWidget(toolBar);
    entriesLayout->addWidget(d->list, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->tabs);
    layout->addWidget(d->stack, 1);

    const auto refill = [this] { d->fill(); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::inboxEntryAdded, this, refill);
    connect(&model, &Model::inboxEntryChanged, this, refill);
    connect(&model, &Model::inboxEntryRemoved, this, refill);
    d->fill();
}

InboxView::~InboxView()
{
    // The previews go first, while the services and d still exist.
    while (!d->previews.empty())
        d->dropPreview(int(d->previews.size()), false);
}

int InboxView::rowCount() const { return d->list->topLevelItemCount(); }

QStringList InboxView::selectedIds() const { return d->selectedIds(); }

void InboxView::setSelectedIds(const QStringList &ids)
{
    d->select(ids);
    d->updateActions();
}

void InboxView::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter)
        connect(filter, &GroupFilter::changed, this, [this] { d->fill(); });
    d->fill();
}

void InboxView::setPageServices(PageServices *services)
{
    if (d->services && d->services->web.profiles)
        disconnect(d->services->web.profiles, nullptr, this, nullptr);
    if (d->services && d->services->itemIcons)
        disconnect(d->services->itemIcons, nullptr, this, nullptr);
    if (d->services && d->services->web.unloader)
        disconnect(d->services->web.unloader, nullptr, this, nullptr);
    d->services = services;
    if (ItemIcons *icons = services ? services->itemIcons : nullptr)
        connect(icons, &ItemIcons::changed, this, [this] {
            d->fill();
            d->refreshPreviewIcons();
        });
    d->fill();
    if (PageUnloader *unloader = services ? services->web.unloader : nullptr) {
        connect(unloader, &PageUnloader::unloadRequested, this, [this] { d->unloadAll(); });
        connect(unloader, &PageUnloader::resumed, this, [this] { d->resumeAfterUnload(); });
    }
    if (ProfileManager *profiles = services ? services->web.profiles : nullptr) {
        connect(profiles, &ProfileManager::profileClearing, this,
                [this](const QString &id) { d->profileClearing(id); });
        connect(profiles, &ProfileManager::profileCleared, this, [this](const QString &id) { d->profileCleared(id); });
        connect(profiles, &ProfileManager::profileRemoved, this, [this](const QString &id) { d->profileRemoved(id); });
    }
}

// An entry's preview is a temporary tab in the entry item's profile, loaded at
// once and made current. An entry already previewed only becomes current.
void InboxView::preview(const QString &entryId)
{
    for (const Private::Preview &preview : d->previews) {
        if (preview.entryId == entryId) {
            d->select(preview.view);
            return;
        }
    }
    const InboxEntry *entry = d->model.inboxEntry(entryId);
    if (!entry || !d->services)
        return;
    const ItemKind *kind = d->kinds.find(entry->item.kind);
    const QString address = kind ? kind->address(entry->item.config) : QString();
    if (address.isEmpty())
        return;
    const QString profileId = profiles::ofItem(d->model, entry->item.id);
    ItemView *view = d->addPreview(QUrl(address), profileId, entryId, d->tabs->count());
    if (!view)
        return;
    // The entry's title until the page reports its own.
    if (!entry->item.title.isEmpty())
        d->tabs->setTabText(d->tabOf(view), entry->item.title);
    view->load();
    d->select(view);
}

int InboxView::previewCount() const { return int(d->previews.size()); }

// A preview unloaded while the Inbox was hidden, as while the app was hidden
// or its profile was cleared, loads again as the Inbox shows.
void InboxView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!d->previews.empty())
        d->showCurrent();
}

} // namespace mirantepages
