#include "ui/FavoritesView.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/EntityActions.h"
#include "ui/Favorites.h"
#include "ui/ItemIcons.h"
#include "ui/ItemShortcuts.h"
#include "ui/LineIcons.h"

#include <QAction>
#include <QHeaderView>
#include <QMenu>
#include <QPalette>
#include <QSet>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <functional>

namespace mirantepages {

namespace {

enum Column { TitleColumn, WhereColumn, AddressColumn, ColumnCount };
// The Shortcuts list's columns.
enum KeysColumn { KeysKeysColumn, KeysTitleColumn, KeysWhereColumn, KeysColumnCount };
enum Role { ItemIdRole = Qt::UserRole, TabGroupIdRole };

// Both lists keep the ids in their first column.
QString itemIdOf(const QTreeWidgetItem *row) { return row->data(0, ItemIdRole).toString(); }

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
    QTabWidget *tabs = nullptr;
    QTreeWidget *list = nullptr;       // Favorites
    QTreeWidget *keysList = nullptr;   // Shortcuts

    QTreeWidget *shownList() const { return tabs->currentWidget() == keysList ? keysList : list; }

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
        const QStringList selected = selectedIn(list);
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
            selectIn(list, selected);
        }
        fillKeys();
    }

    // The Shortcuts list, made again as fill() makes Favorites.
    void fillKeys()
    {
        const QStringList selected = selectedIn(keysList);
        const QTreeWidgetItem *currentRow = keysList->currentItem();
        const QString current = currentRow ? itemIdOf(currentRow) : QString();
        const QColor dimmed = q->palette().color(QPalette::Disabled, QPalette::Text);
        const QSignalBlocker blocker(keysList);
        keysList->clear();
        for (const itemshortcuts::Entry &entry : itemshortcuts::entries(model, kinds)) {
            auto *row = new QTreeWidgetItem(keysList);
            row->setData(KeysKeysColumn, ItemIdRole, entry.itemId);
            row->setData(KeysKeysColumn, TabGroupIdRole, entry.tabGroupId);
            const QString keys = itemshortcuts::shown(entry.keys);
            if (entry.shared) {
                row->setText(KeysKeysColumn, FavoritesView::tr("%1 (shared)").arg(keys));
                row->setToolTip(KeysKeysColumn, FavoritesView::tr("Another item has these keys too. They open the "
                                                                  "first in the sidebar's order."));
            } else {
                row->setText(KeysKeysColumn, keys);
            }
            row->setIcon(KeysTitleColumn, iconOf(entry.itemId));
            row->setText(KeysTitleColumn, entry.title);
            row->setToolTip(KeysTitleColumn, entry.title);
            row->setText(KeysWhereColumn, entry.where);
            row->setToolTip(KeysWhereColumn, entry.where);
            if (entry.closed) {
                for (int column = 0; column < KeysColumnCount; ++column)
                    row->setForeground(column, dimmed);
            }
            if (entry.itemId == current)
                keysList->setCurrentItem(row, 0, QItemSelectionModel::NoUpdate);
        }
        selectIn(keysList, selected);
    }

    static QStringList selectedIn(const QTreeWidget *tree)
    {
        QStringList ids;
        for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(tree), QTreeWidgetItemIterator::Selected); *it;
             ++it)
            ids.append(itemIdOf(*it));
        return ids;
    }

    static void selectIn(QTreeWidget *tree, const QStringList &itemIds)
    {
        const QSet<QString> wanted(itemIds.begin(), itemIds.end());
        for (QTreeWidgetItemIterator it(tree); *it; ++it)
            (*it)->setSelected(wanted.contains(itemIdOf(*it)));
    }

    static QTreeWidgetItem *find(const QTreeWidget *tree, const QString &itemId)
    {
        for (QTreeWidgetItemIterator it(const_cast<QTreeWidget *>(tree)); *it; ++it) {
            if (itemIdOf(*it) == itemId)
                return *it;
        }
        return nullptr;
    }

    void open(const QTreeWidgetItem *row)
    {
        if (row)
            emit q->openRequested(row->data(0, TabGroupIdRole).toString(), itemIdOf(row));
    }

    // Delete, and Backspace on macOS, on the list: remove(selected ids).
    void addRemoveAction(QTreeWidget *tree, const QString &text, const QString &name,
                         std::function<void(const QStringList &)> remove)
    {
        QList<QKeySequence> removeKeys{QKeySequence(Qt::Key_Delete)};
        if (platform::backspaceDeletes())
            removeKeys.append(QKeySequence(Qt::Key_Backspace));
        auto *action = new QAction(text, tree);
        action->setObjectName(name);
        action->setShortcuts(removeKeys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        QObject::connect(action, &QAction::triggered, q, [tree, remove = std::move(remove)] {
            const QStringList ids = selectedIn(tree);
            if (!ids.isEmpty())
                remove(ids);
        });
        tree->addAction(action);
    }

    // The menu acts on the selected rows; a right click on a row outside the
    // selection selects that row alone first.
    void addMenu(QTreeWidget *tree, const QString &name, void (EntityActions::*fill)(QMenu *, const QStringList &))
    {
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        QObject::connect(tree, &QWidget::customContextMenuRequested, q, [this, tree, name, fill](const QPoint &pos) {
            QTreeWidgetItem *row = tree->itemAt(pos);
            if (!row)
                return;
            if (!row->isSelected())
                tree->setCurrentItem(row);
            const QStringList ids = selectedIn(tree);
            QMenu menu(q);
            menu.setObjectName(name);
            if (ids.size() == 1) {
                // By id: a refill while the menu is open deletes the row.
                const QString id = ids.first();
                const QString tabGroupId = row->data(0, TabGroupIdRole).toString();
                menu.addAction(FavoritesView::tr("Open"), q,
                               [this, tabGroupId, id] { emit q->openRequested(tabGroupId, id); });
                menu.addAction(FavoritesView::tr("Show in Sidebar"), q, [this, id] { emit q->revealRequested(id); });
                menu.addSeparator();
            }
            (actions.*fill)(&menu, ids);
            menu.exec(tree->viewport()->mapToGlobal(pos));
        });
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
    d->list->header()->setStretchLastSection(false);
    d->list->header()->setSectionResizeMode(TitleColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(WhereColumn, QHeaderView::Stretch);
    d->list->header()->setSectionResizeMode(AddressColumn, QHeaderView::Stretch);

    d->keysList = new QTreeWidget(this);
    d->keysList->setObjectName(QStringLiteral("shortcutsList"));
    d->keysList->setColumnCount(KeysColumnCount);
    d->keysList->setHeaderLabels({tr("Shortcut"), tr("Title"), tr("Where")});
    d->keysList->setRootIsDecorated(false);
    d->keysList->setUniformRowHeights(true);
    d->keysList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    d->keysList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->keysList->header()->setStretchLastSection(false);
    d->keysList->header()->setSectionResizeMode(KeysKeysColumn, QHeaderView::ResizeToContents);
    d->keysList->header()->setSectionResizeMode(KeysTitleColumn, QHeaderView::Stretch);
    d->keysList->header()->setSectionResizeMode(KeysWhereColumn, QHeaderView::Stretch);

    for (QTreeWidget *tree : {d->list, d->keysList}) {
        // A double-click, or Enter, opens the row.
        connect(tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *row) { d->open(row); });
    }
    d->addRemoveAction(d->list, tr("Remove from Favorites"), QStringLiteral("favoritesRemove"),
                       [this](const QStringList &ids) { d->actions.setFavorite(ids, false); });
    d->addRemoveAction(d->keysList, tr("Remove Shortcut"), QStringLiteral("shortcutsRemove"),
                       [this](const QStringList &ids) { d->actions.removeShortcuts(ids); });
    d->addMenu(d->list, QStringLiteral("favoritesMenu"), &EntityActions::fillFavoritesMenu);
    d->addMenu(d->keysList, QStringLiteral("shortcutsMenu"), &EntityActions::fillShortcutsMenu);

    d->tabs = new QTabWidget(this);
    d->tabs->setObjectName(QStringLiteral("favoritesTabs"));
    d->tabs->setDocumentMode(true);
    d->tabs->addTab(d->list, tr("Favorites"));
    d->tabs->addTab(d->keysList, tr("Shortcuts"));

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(d->tabs, 1);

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

QStringList FavoritesView::shortcutIds() const
{
    QStringList ids;
    for (QTreeWidgetItemIterator it(d->keysList); *it; ++it)
        ids.append(itemIdOf(*it));
    return ids;
}

QStringList FavoritesView::selectedIds() const { return Private::selectedIn(d->shownList()); }

void FavoritesView::select(const QStringList &itemIds) { Private::selectIn(d->shownList(), itemIds); }

void FavoritesView::open(const QString &itemId) { d->open(Private::find(d->shownList(), itemId)); }

void FavoritesView::showShortcuts(bool on) { d->tabs->setCurrentWidget(on ? d->keysList : d->list); }

bool FavoritesView::showsShortcuts() const { return d->tabs->currentWidget() == d->keysList; }

} // namespace mirantepages
