#include "ui/FavoritesView.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/EntityActions.h"
#include "ui/Favorites.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QHeaderView>
#include <QMenu>
#include <QPalette>
#include <QSet>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

enum Column { TitleColumn, WhereColumn, AddressColumn, ColumnCount };
enum Role { ItemIdRole = Qt::UserRole, TabGroupIdRole };

QString itemIdOf(const QTreeWidgetItem *row) { return row->data(TitleColumn, ItemIdRole).toString(); }

} // namespace

struct FavoritesView::Private {
    Private(FavoritesView *q, const Model &model, const KindRegistry &kinds, EntityActions &actions)
        : q(q), model(model), kinds(kinds), actions(actions)
    {
    }

    FavoritesView *q;
    const Model &model;
    const KindRegistry &kinds;
    EntityActions &actions;
    const ItemIcons *icons = nullptr;
    const GroupFilter *filter = nullptr;
    QTreeWidget *list = nullptr;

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

    // The list is made again on every change, keeping the current row and
    // the selection of the items still listed.
    void fill()
    {
        const QStringList selected = q->selectedIds();
        const QTreeWidgetItem *currentRow = list->currentItem();
        const QString current = currentRow ? itemIdOf(currentRow) : QString();
        const QColor dimmed = q->palette().color(QPalette::Disabled, QPalette::Text);
        {
            const QSignalBlocker blocker(list);
            list->clear();
            for (const favorites::Entry &entry : favorites::entries(model, kinds, filter)) {
                auto *row = new QTreeWidgetItem(list);
                row->setData(TitleColumn, ItemIdRole, entry.itemId);
                row->setData(TitleColumn, TabGroupIdRole, entry.tabGroupId);
                row->setIcon(TitleColumn, iconOf(entry.itemId));
                row->setText(TitleColumn, entry.title);
                row->setText(WhereColumn, entry.where);
                row->setToolTip(WhereColumn, entry.where);
                row->setText(AddressColumn, entry.address);
                row->setToolTip(AddressColumn, entry.address);
                if (entry.closed) {
                    for (int column = 0; column < ColumnCount; ++column)
                        row->setForeground(column, dimmed);
                }
                if (entry.itemId == current)
                    list->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
            }
            q->select(selected);
        }
    }

    QTreeWidgetItem *find(const QString &itemId) const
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
};

FavoritesView::FavoritesView(const Model &model, const KindRegistry &kinds, EntityActions &actions, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, model, kinds, actions))
{
    d->list = new QTreeWidget(this);
    d->list->setObjectName(QStringLiteral("favoritesList"));
    d->list->setColumnCount(ColumnCount);
    d->list->setHeaderLabels({tr("Title"), tr("Where"), tr("Address")});
    d->list->setRootIsDecorated(false);
    d->list->setUniformRowHeights(true);
    d->list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->list->setContextMenuPolicy(Qt::CustomContextMenu);
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(WhereColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);

    // A double-click, or Enter, opens the row.
    connect(d->list, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *row) { d->open(row); });

    // Delete, and Backspace on macOS, takes the selected rows out of Favorites.
    QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
    if (platform::backspaceDeletes())
        removeKeys.append(QKeySequence(Qt::Key_Backspace));
    auto *remove = new QAction(tr("Remove from Favorites"), this);
    remove->setObjectName(QStringLiteral("favoritesRemove"));
    remove->setShortcuts(removeKeys);
    remove->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(remove, &QAction::triggered, this, [this] {
        const QStringList ids = selectedIds();
        if (!ids.isEmpty())
            d->actions.setFavorite(ids, false);
    });
    d->list->addAction(remove);

    // The menu acts on the selected rows; a right click on a row outside the
    // selection selects that row alone first.
    connect(d->list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *row = d->list->itemAt(pos);
        if (!row)
            return;
        if (!row->isSelected())
            d->list->setCurrentItem(row);
        const QStringList ids = selectedIds();
        QMenu menu(this);
        menu.setObjectName(QStringLiteral("favoritesMenu"));
        if (ids.size() == 1) {
            // By id: a refill while the menu is open deletes the row.
            const QString id = ids.first();
            const QString tabGroupId = row->data(TitleColumn, TabGroupIdRole).toString();
            menu.addAction(tr("Open"), this, [this, tabGroupId, id] { emit openRequested(tabGroupId, id); });
            menu.addAction(tr("Show in Sidebar"), this, [this, id] { emit revealRequested(id); });
            menu.addSeparator();
        }
        d->actions.fillFavoritesMenu(&menu, ids);
        menu.exec(d->list->viewport()->mapToGlobal(pos));
    });

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(d->list, 1);

    const auto refill = [this] { d->fill(); };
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
    d->fill();
}

FavoritesView::~FavoritesView() = default;

void FavoritesView::setItemIcons(const ItemIcons *icons)
{
    if (d->icons)
        disconnect(d->icons, nullptr, this, nullptr);
    d->icons = icons;
    if (icons)
        connect(icons, &ItemIcons::changed, this, [this] { d->fill(); });
    d->fill();
}

void FavoritesView::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter)
        connect(filter, &GroupFilter::changed, this, [this] { d->fill(); });
    d->fill();
}

QStringList FavoritesView::shownIds() const
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(d->list); *it; ++it)
        ids.append(itemIdOf(*it));
    return ids;
}

QStringList FavoritesView::selectedIds() const
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(d->list, QTreeWidgetItemIterator::Selected); *it; ++it)
        ids.append(itemIdOf(*it));
    return ids;
}

void FavoritesView::select(const QStringList &itemIds)
{
    const QSet<QString> wanted(itemIds.begin(), itemIds.end());
    for (QTreeWidgetItemIterator it(d->list); *it; ++it)
        (*it)->setSelected(wanted.contains(itemIdOf(*it)));
}

void FavoritesView::open(const QString &itemId) { d->open(d->find(itemId)); }

} // namespace mirantepages
