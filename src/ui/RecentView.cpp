#include "ui/RecentView.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/EntityActions.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/Recent.h"

#include <QAction>
#include <QHeaderView>
#include <QLocale>
#include <QMenu>
#include <QPalette>
#include <QSet>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

enum Column { TitleColumn, WhereColumn, AddressColumn, WhenColumn, ColumnCount };
enum Role { ItemIdRole = Qt::UserRole, TabGroupIdRole };

QString itemIdOf(const QTreeWidgetItem *row) { return row->data(TitleColumn, ItemIdRole).toString(); }

QStringList idsOf(const QTreeWidget *list, QTreeWidgetItemIterator::IteratorFlags flags)
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(list), flags); *it; ++it)
        ids.append(itemIdOf(*it));
    return ids;
}

void selectIn(QTreeWidget *list, const QStringList &itemIds)
{
    const QSet<QString> wanted(itemIds.begin(), itemIds.end());
    for (QTreeWidgetItemIterator it(list); *it; ++it)
        (*it)->setSelected(wanted.contains(itemIdOf(*it)));
}

} // namespace

struct RecentView::Private {
    Private(RecentView *q, const Model &model, const KindRegistry &kinds, EntityActions &actions,
            RecentlyOpened &opened)
        : q(q), model(model), kinds(kinds), actions(actions), opened(opened)
    {
    }

    RecentView *q;
    const Model &model;
    const KindRegistry &kinds;
    EntityActions &actions;
    RecentlyOpened &opened;
    const ItemIcons *icons = nullptr;
    const GroupFilter *filter = nullptr;
    QTabWidget *tabs = nullptr;
    QTreeWidget *changedList = nullptr;
    QTreeWidget *openedList = nullptr;

    QTreeWidget *listOf(Tab tab) const { return tab == Tab::Changed ? changedList : openedList; }
    QTreeWidget *currentList() const { return listOf(q->currentTab()); }

    QIcon iconOf(const QString &itemId) const
    {
        const Item *item = model.item(itemId);
        if (!item)
            return {};
        if (icons)
            return icons->icon(*item);
        const ItemKind *kind = kinds.find(item->kind);
        return lineIcon(kind ? kind->iconName() : QStringLiteral("unknown"));
    }

    QTreeWidget *makeList(const QString &objectName, const QString &whenLabel)
    {
        auto *list = new QTreeWidget;
        list->setObjectName(objectName);
        list->setColumnCount(ColumnCount);
        list->setHeaderLabels({RecentView::tr("Title"), RecentView::tr("Where"), RecentView::tr("Address"), whenLabel});
        list->setRootIsDecorated(false);
        list->setUniformRowHeights(true);
        list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        list->setEditTriggers(QAbstractItemView::NoEditTriggers);
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        list->header()->setStretchLastSection(false);
        list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
        list->header()->setSectionResizeMode(WhereColumn, QHeaderView::Stretch);
        list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);
        list->header()->setSectionResizeMode(WhenColumn, QHeaderView::ResizeToContents);
        // A double-click, or Enter, opens the row.
        QObject::connect(list, &QTreeWidget::itemActivated, q, [this](QTreeWidgetItem *row) { open(row); });
        QObject::connect(list, &QWidget::customContextMenuRequested, q,
                         [this, list](const QPoint &pos) { showMenu(list, pos); });
        return list;
    }

    // A list is made again on every change, keeping the current row and the
    // selection of the items still listed.
    void fill(QTreeWidget *list, const std::vector<recent::Entry> &entries)
    {
        const QStringList selected = idsOf(list, QTreeWidgetItemIterator::Selected);
        const QTreeWidgetItem *currentRow = list->currentItem();
        const QString current = currentRow ? itemIdOf(currentRow) : QString();
        const QColor dimmed = q->palette().color(QPalette::Disabled, QPalette::Text);
        const QLocale locale;
        const QSignalBlocker blocker(list);
        list->clear();
        for (const recent::Entry &entry : entries) {
            auto *row = new QTreeWidgetItem(list);
            row->setData(TitleColumn, ItemIdRole, entry.itemId);
            row->setData(TitleColumn, TabGroupIdRole, entry.tabGroupId);
            row->setIcon(TitleColumn, iconOf(entry.itemId));
            row->setText(TitleColumn, entry.title);
            row->setText(WhereColumn, entry.where);
            row->setToolTip(WhereColumn, entry.where);
            row->setText(AddressColumn, entry.address);
            row->setToolTip(AddressColumn, entry.address);
            if (entry.when.isValid())
                row->setText(WhenColumn, locale.toString(entry.when.toLocalTime(), QLocale::ShortFormat));
            if (entry.closed) {
                for (int column = 0; column < ColumnCount; ++column)
                    row->setForeground(column, dimmed);
            }
            if (entry.itemId == current)
                list->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
        }
        selectIn(list, selected);
    }

    // Changes mark the lists stale. They are made again once, soon after,
    // while the view shows; when it shows again; or when a caller reads them.
    bool changedStale = true;
    bool openedStale = true;
    bool refreshQueued = false;

    void markStale(bool changed, bool openedToo)
    {
        changedStale = changedStale || changed;
        openedStale = openedStale || openedToo;
        if (refreshQueued || !q->isVisible())
            return;
        refreshQueued = true;
        QTimer::singleShot(0, q, [this] {
            refreshQueued = false;
            if (q->isVisible())
                refresh();
        });
    }

    void refresh()
    {
        if (changedStale) {
            changedStale = false;
            fill(changedList, recent::changed(model, kinds, filter));
        }
        if (openedStale) {
            openedStale = false;
            fill(openedList, recent::opened(model, kinds, opened.items(), filter));
        }
    }

    QTreeWidgetItem *find(QTreeWidget *list, const QString &itemId) const
    {
        for (QTreeWidgetItemIterator it(list); *it; ++it) {
            if (itemIdOf(*it) == itemId)
                return *it;
        }
        return nullptr;
    }

    void open(const QTreeWidgetItem *row)
    {
        if (row)
            emit q->openRequested(row->data(TitleColumn, TabGroupIdRole).toString(), itemIdOf(row));
    }

    void removeFromOpened()
    {
        const QStringList ids = idsOf(openedList, QTreeWidgetItemIterator::Selected);
        if (!ids.isEmpty())
            opened.remove(ids);
    }

    // The menu acts on the selected rows; a right click on a row outside the
    // selection selects that row alone first.
    void showMenu(QTreeWidget *list, const QPoint &pos)
    {
        QTreeWidgetItem *row = list->itemAt(pos);
        if (!row)
            return;
        if (!row->isSelected())
            list->setCurrentItem(row);
        const QStringList ids = idsOf(list, QTreeWidgetItemIterator::Selected);
        QMenu menu(q);
        menu.setObjectName(QStringLiteral("recentMenu"));
        if (ids.size() == 1) {
            // By id: a refill while the menu is open deletes the row.
            const QString id = ids.first();
            const QString tabGroupId = row->data(TitleColumn, TabGroupIdRole).toString();
            menu.addAction(RecentView::tr("Open"), q, [this, tabGroupId, id] { emit q->openRequested(tabGroupId, id); });
            menu.addAction(RecentView::tr("Show in Sidebar"), q, [this, id] { emit q->revealRequested(id); });
            menu.addSeparator();
        }
        actions.fillRecentMenu(&menu, ids);
        if (list == openedList) {
            menu.addSeparator();
            menu.addAction(RecentView::tr("Remove from Recent"), q, [this] { removeFromOpened(); });
        }
        menu.exec(list->viewport()->mapToGlobal(pos));
    }
};

RecentView::RecentView(const Model &model, const KindRegistry &kinds, EntityActions &actions, RecentlyOpened &opened,
                       QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, model, kinds, actions, opened))
{
    d->changedList = d->makeList(QStringLiteral("recentChangedList"), tr("Changed"));
    d->openedList = d->makeList(QStringLiteral("recentOpenedList"), tr("Opened"));

    // Delete, and Backspace on macOS, takes the selected rows out of Opened.
    QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
    if (platform::backspaceDeletes())
        removeKeys.append(QKeySequence(Qt::Key_Backspace));
    auto *remove = new QAction(tr("Remove from Recent"), this);
    remove->setObjectName(QStringLiteral("recentRemove"));
    remove->setShortcuts(removeKeys);
    remove->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(remove, &QAction::triggered, this, [this] { d->removeFromOpened(); });
    d->openedList->addAction(remove);

    d->tabs = new QTabWidget(this);
    d->tabs->setObjectName(QStringLiteral("recentTabs"));
    d->tabs->setDocumentMode(true);
    d->tabs->addTab(d->changedList, tr("Changed"));
    d->tabs->addTab(d->openedList, tr("Opened"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(d->tabs, 1);

    const auto refill = [this] { d->markStale(true, true); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::groupAdded, this, refill);
    connect(&model, &Model::groupChanged, this, refill);
    connect(&model, &Model::groupRemoved, this, refill);
    connect(&model, &Model::projectAdded, this, refill);
    connect(&model, &Model::projectChanged, this, refill);
    connect(&model, &Model::projectRemoved, this, refill);
    connect(&model, &Model::taskAdded, this, refill);
    connect(&model, &Model::taskChanged, this, refill);
    connect(&model, &Model::taskRemoved, this, refill);
    connect(&opened, &RecentlyOpened::changed, this, [this] { d->markStale(false, true); });
}

RecentView::~RecentView() = default;

void RecentView::setItemIcons(const ItemIcons *icons)
{
    if (d->icons)
        disconnect(d->icons, nullptr, this, nullptr);
    d->icons = icons;
    if (icons)
        connect(icons, &ItemIcons::changed, this, [this] { d->markStale(true, true); });
    d->markStale(true, true);
}

void RecentView::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter)
        connect(filter, &GroupFilter::changed, this, [this] { d->markStale(true, true); });
    d->markStale(true, true);
}

void RecentView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    d->refresh();
}

RecentView::Tab RecentView::currentTab() const
{
    return d->tabs->currentIndex() == 1 ? Tab::Opened : Tab::Changed;
}

void RecentView::setCurrentTab(Tab tab) { d->tabs->setCurrentIndex(tab == Tab::Opened ? 1 : 0); }

QStringList RecentView::shownIds(Tab tab) const
{
    d->refresh();
    return idsOf(d->listOf(tab), QTreeWidgetItemIterator::All);
}

QStringList RecentView::selectedIds() const
{
    d->refresh();
    return idsOf(d->currentList(), QTreeWidgetItemIterator::Selected);
}

void RecentView::select(const QStringList &itemIds)
{
    d->refresh();
    selectIn(d->currentList(), itemIds);
}

void RecentView::open(const QString &itemId)
{
    d->refresh();
    d->open(d->find(d->currentList(), itemId));
}

} // namespace mirantepages
