// Adapted from mirante-core src/ui/SidebarModel.cpp.
#include "ui/SidebarModel.h"

#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/DragData.h"
#include "ui/Favorites.h"
#include "ui/ItemIcons.h"
#include "ui/LineIcons.h"
#include "ui/Tints.h"

#include <QTextDocument>
#include <QApplication>
#include <QColor>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QMimeData>
#include <QPalette>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

// One row of the tree. Rows hold ids, not pointers, because the model may
// replace an entity while the row lives on.
struct Node {
    SidebarModel::Kind kind = SidebarModel::Kind::Group;
    QString id;
    QString taskId;             // for a task and everything under it
    QString tabGroupId;         // for a tab group and its items
    QString focusGroupId;       // for a focus tab group and its FocusItem rows
    bool closed = false;        // a done or archived task, and every row under it
    int parent = -1;            // node index, or -1 for a top-level row
    int row = 0;
    std::vector<int> children;  // node indices
};

struct Tree {
    std::vector<Node> nodes;
    std::vector<int> roots;
    QHash<QString, int> byId;              // every row but FocusItem rows
    QHash<QString, int> focusItems;        // FocusItem rows, by focusItemKey()

    // True if both trees have the same rows in the same places.
    bool sameShape(const Tree &other) const
    {
        if (nodes.size() != other.nodes.size() || roots != other.roots)
            return false;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const Node &a = nodes[i];
            const Node &b = other.nodes[i];
            if (a.kind != b.kind || a.id != b.id || a.parent != b.parent)
                return false;
        }
        return true;
    }
};

// The key of a FocusItem row in Tree::focusItems. An item shows in at most
// one focus tab group, but the key names both, so a stale caller finds nothing.
QString focusItemKey(const QString &focusGroupId, const QString &itemId)
{
    return focusGroupId + QLatin1Char('\n') + itemId;
}

// FocusItem rows are not indexed by id, so indexOf() keeps finding an item's
// home row: they go in Tree::focusItems instead.
int addNode(Tree &tree, SidebarModel::Kind kind, const QString &id, int parent)
{
    const int index = int(tree.nodes.size());
    Node node;
    node.kind = kind;
    node.id = id;
    node.parent = parent;
    if (parent >= 0) {
        const Node &up = tree.nodes[std::size_t(parent)];
        node.taskId = up.taskId;
        node.tabGroupId = up.tabGroupId;
        node.focusGroupId = up.focusGroupId;
        node.closed = up.closed;
    }
    std::vector<int> &siblings = parent < 0 ? tree.roots : tree.nodes[std::size_t(parent)].children;
    node.row = int(siblings.size());
    siblings.push_back(index);
    tree.nodes.push_back(std::move(node));
    if (kind == SidebarModel::Kind::FocusItem) {
        tree.focusItems.insert(focusItemKey(tree.nodes.back().focusGroupId, id), index);
        return index;
    }
    // Ids are unique across the workspace; if one is not, the first row keeps it.
    if (!tree.byId.contains(id))
        tree.byId.insert(id, index);
    return index;
}

// The number of projects and tasks in the trash. A task of a trashed project
// is in the trash too, so it counts.
int trashCount(const Model &model, const GroupFilter *filter)
{
    int count = 0;
    for (const Project *project : model.projects()) {
        if (project->isTrashed() && groupfilter::showsGroup(filter, project->groupId))
            ++count;
    }
    for (const Task *task : model.tasks()) {
        if (model.taskInTrash(task->id) && groupfilter::showsTask(filter, task->id))
            ++count;
    }
    return count;
}

// The Inbox first, then Favorites, then Recent, then the Trash while it holds something, then the Focus
// heading, always, with the focus tab groups in order and their visible
// references, then groups, projects and tasks, sorted, then the tab groups
// and items of each task in their stored order. Only what the group filter
// shows is listed.
Tree buildTree(const Model &model, bool showClosedTasks, const GroupFilter *filter)
{
    Tree tree;
    addNode(tree, SidebarModel::Kind::Inbox, kInboxId, -1);
    addNode(tree, SidebarModel::Kind::Favorites, kFavoritesId, -1);
    addNode(tree, SidebarModel::Kind::Recent, kRecentId, -1);
    if (trashCount(model, filter) > 0)
        addNode(tree, SidebarModel::Kind::Trash, kTrashId, -1);
    const int focusNode = addNode(tree, SidebarModel::Kind::Focus, kFocusId, -1);
    for (const FocusGroup *focusGroup : model.focusGroups()) {
        if (!groupfilter::showsFocusGroup(filter, *focusGroup))
            continue;
        const int focusGroupNode = addNode(tree, SidebarModel::Kind::FocusGroup, focusGroup->id, focusNode);
        tree.nodes[std::size_t(focusGroupNode)].focusGroupId = focusGroup->id;
        for (const Item *item : model.focusItems(focusGroup->id))
            addNode(tree, SidebarModel::Kind::FocusItem, item->id, focusGroupNode);
    }
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        if (!groupfilter::showsGroup(filter, group->id))
            continue;
        const int groupNode = addNode(tree, SidebarModel::Kind::Group, group->id, -1);
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            const int projectNode = addNode(tree, SidebarModel::Kind::Project, project->id, groupNode);
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), showClosedTasks)) {
                const int taskNode = addNode(tree, SidebarModel::Kind::Task, task->id, projectNode);
                tree.nodes[std::size_t(taskNode)].taskId = task->id;
                tree.nodes[std::size_t(taskNode)].closed = task->isClosed();
                for (const TabGroup &tabGroup : task->tabGroups) {
                    const int tabGroupNode = addNode(tree, SidebarModel::Kind::TabGroup, tabGroup.id, taskNode);
                    tree.nodes[std::size_t(tabGroupNode)].tabGroupId = tabGroup.id;
                    for (const Item &item : tabGroup.items)
                        addNode(tree, SidebarModel::Kind::Item, item.id, tabGroupNode);
                }
            }
        }
    }
    return tree;
}

// The kind of row that holds rows of the given kind, or nullopt for groups,
// which sit at the top level.
std::optional<SidebarModel::Kind> parentKind(SidebarModel::Kind kind)
{
    switch (kind) {
    case SidebarModel::Kind::Project:
        return SidebarModel::Kind::Group;
    case SidebarModel::Kind::Task:
        return SidebarModel::Kind::Project;
    case SidebarModel::Kind::TabGroup:
        return SidebarModel::Kind::Task;
    case SidebarModel::Kind::Item:
        return SidebarModel::Kind::TabGroup;
    case SidebarModel::Kind::FocusGroup:
        return SidebarModel::Kind::Focus;
    default:
        return std::nullopt;
    }
}

bool isDraggable(SidebarModel::Kind kind)
{
    return kind != SidebarModel::Kind::Inbox && kind != SidebarModel::Kind::Trash
        && kind != SidebarModel::Kind::Favorites && kind != SidebarModel::Kind::Recent
        && kind != SidebarModel::Kind::Focus;
}

bool isFocusRow(SidebarModel::Kind kind)
{
    return kind == SidebarModel::Kind::FocusGroup || kind == SidebarModel::Kind::FocusItem;
}

// What a drop asks for: a row moved, Inbox entries filed, or items added to a
// focus tab group.
struct Drop {
    SidebarModel::Kind kind = SidebarModel::Kind::Group;
    QString id;                 // the moved row; empty when filing
    QStringList more;           // the other rows moved with it, in order, as the selected tabs of a strip
    QStringList entryIds;       // the filed entries; empty when moving
    QString parentId;           // empty for a group; the focus tab group when adding to focus
    QString beforeId;           // empty for the end
    bool toFocus = false;       // id and more are items added to the focus tab group parentId
};

// Repaints a row and every row under it.
void emitChanged(SidebarModel *model, const QModelIndex &parent)
{
    emit model->dataChanged(parent, parent);
    const int rows = model->rowCount(parent);
    for (int row = 0; row < rows; ++row)
        emitChanged(model, model->index(row, 0, parent));
}

// Repaints the focus tab groups and their rows, whose items may have changed.
// The heading itself shows nothing that changes.
void emitFocusChanged(SidebarModel *model)
{
    const QModelIndex focus = model->indexOf(kFocusId);
    const int rows = model->rowCount(focus);
    for (int row = 0; row < rows; ++row)
        emitChanged(model, model->index(row, 0, focus));
}

// An address broken into lines, so a very long one does not make a tooltip
// wider than the screen.
QString inLines(const QString &address)
{
    constexpr qsizetype lineLength = 100;
    QStringList lines;
    for (qsizetype start = 0; start < address.size();) {
        qsizetype end = std::min(start + lineLength, address.size());
        if (end < address.size() && address.at(end).isLowSurrogate())
            --end;   // keep both halves of a character on one line
        lines.append(address.sliced(start, end - start));
        start = end;
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace

struct SidebarModel::Private {
    const Model &model;
    const KindRegistry &kinds;
    bool showClosedTasks = false;
    ItemIcons *itemIcons = nullptr;
    const GroupFilter *filter = nullptr;
    Tree tree;

    Private(const Model &m, const KindRegistry &k) : model(m), kinds(k) {}

    const Node *node(const QModelIndex &index) const
    {
        if (!index.isValid() || index.internalId() >= tree.nodes.size())
            return nullptr;
        return &tree.nodes[std::size_t(index.internalId())];
    }

    // The tab group of a tab group row, and the item of an item row, found
    // through the row's task and tab group rather than by id alone, so each
    // row shows its own entity even when an id is not unique. The row's
    // place matches the entity's place in its vector, as the tree is built
    // in stored order; the first with the id stands in if it does not.
    template<typename T>
    static const T *find(const std::vector<T> &entities, const Node &node)
    {
        const std::size_t row = std::size_t(node.row);
        if (row < entities.size() && entities[row].id == node.id)
            return &entities[row];
        for (const T &entity : entities) {
            if (entity.id == node.id)
                return &entity;
        }
        return nullptr;
    }

    const TabGroup *tabGroupOf(const Node &node) const
    {
        const Task *task = model.task(node.taskId);
        return task ? find(task->tabGroups, node) : nullptr;
    }

    const Item *itemOf(const Node &node) const
    {
        if (node.parent < 0)
            return nullptr;
        const TabGroup *tabGroup = tabGroupOf(tree.nodes[std::size_t(node.parent)]);
        return tabGroup ? find(tabGroup->items, node) : nullptr;
    }

    QVariant groupColour(const QString &groupId) const
    {
        const Group *group = model.group(groupId);
        return group ? QVariant(QColor(groupcolours::of(*group))) : QVariant();
    }

    std::optional<Drop> drop(const QMimeData *data, int row, const QModelIndex &parent) const;
    std::optional<Drop> focusDrop(const dragdata::Row &dragged, int row, int parentNode) const;
};

// Item rows, tabs and FocusItem rows dropped on a focus tab group, at its end,
// or between its FocusItem rows, or on one of them, before it. They are added
// there, and leave any other focus tab group; the ones already there move.
// Tabs need not have a row in the tree, as an Inbox entry's do not.
std::optional<Drop> SidebarModel::Private::focusDrop(const dragdata::Row &dragged, int row, int parentNode) const
{
    const Node &target = tree.nodes[std::size_t(parentNode)];
    int focusGroupNode = parentNode;
    if (target.kind == Kind::FocusItem) {
        if (row >= 0)
            return std::nullopt;
        focusGroupNode = target.parent;
        row = target.row;
    } else if (target.kind != Kind::FocusGroup) {
        return std::nullopt;
    }
    if (!model.anyItem(dragged.id))
        return std::nullopt;

    Drop result;
    result.kind = dragged.kind;
    result.id = dragged.id;
    result.more = dragged.more;
    result.toFocus = true;
    const Node &focusGroup = tree.nodes[std::size_t(focusGroupNode)];
    result.parentId = focusGroup.id;
    if (row < 0)
        return result;

    // Between rows: before the next row that is not dragged. A row dragged
    // alone and dropped just above or below itself would stay, so the drop is
    // refused.
    const std::vector<int> &children = focusGroup.children;
    const std::size_t next = std::size_t(std::min(row, int(children.size())));
    const QStringList ids = dragged.ids();
    if (ids.size() == 1) {
        for (std::size_t at = 0; at < children.size(); ++at) {
            if (tree.nodes[std::size_t(children[at])].id == dragged.id && (next == at || next == at + 1))
                return std::nullopt;
        }
    }
    std::size_t after = next;
    while (after < children.size() && ids.contains(tree.nodes[std::size_t(children[after])].id))
        ++after;
    if (after < children.size())
        result.beforeId = tree.nodes[std::size_t(children[after])].id;
    return result;
}

// The drop of data at row under parent, as QAbstractItemView reports it, or
// nullopt if it is refused. A row of -1 is a drop on parent itself, which
// puts the entry at its end, or before parent when parent is of the dragged
// kind; any other row is a drop between parent's children, before the child
// at row. See the tables in docs/plans/m2-editing-and-sync.md#sidebar and
// docs/plans/m6-focus.md#b-sidebar.
std::optional<Drop> SidebarModel::Private::drop(const QMimeData *data, int row, const QModelIndex &parent) const
{
    if (!data)
        return std::nullopt;
    if (parent.isValid() && !node(parent))
        return std::nullopt;
    Drop result;
    int moved = -1;   // the node of the moved row
    if (const std::optional<dragdata::Row> dragged = dragdata::readRow(data)) {
        // Items and FocusItem rows onto a focus tab group or its rows are
        // added to it. Nothing else goes there, and FocusItem rows go nowhere
        // else: they move nothing in the hierarchy.
        const bool items = dragged->kind == Kind::Item || dragged->kind == Kind::FocusItem;
        if (items && parent.isValid() && isFocusRow(node(parent)->kind))
            return focusDrop(*dragged, row, int(parent.internalId()));
        if (dragged->kind == Kind::FocusItem)
            return std::nullopt;
        const auto it = tree.byId.constFind(dragged->id);
        if (it == tree.byId.constEnd() || tree.nodes[std::size_t(*it)].kind != dragged->kind
            || !isDraggable(dragged->kind))
            return std::nullopt;
        moved = *it;
        result.kind = dragged->kind;
        result.id = dragged->id;
        // The other selected rows, or the other selected tabs of a strip.
        result.more = dragged->more;
    } else {
        result.entryIds = dragdata::readInbox(data);
        if (result.entryIds.isEmpty())
            return std::nullopt;
        result.kind = Kind::Item;   // filed entries become items
    }

    int parentNode = parent.isValid() ? int(parent.internalId()) : -1;

    // A drop on a row of the dragged kind is a drop just above it, as in
    // Mirante, so reordering does not need the thin strip between rows.
    // Inbox entries become items, so on an item they go before it.
    if (row < 0 && parentNode >= 0 && parentNode != moved) {
        const Node &target = tree.nodes[std::size_t(parentNode)];
        if (target.kind == result.kind) {
            row = target.row;
            parentNode = target.parent;
        }
    }

    // The parent must be of the kind that holds the dragged kind; groups go
    // only between groups at the top level.
    const std::optional<Kind> wanted = parentKind(result.kind);
    if (parentNode < 0) {
        if (wanted)
            return std::nullopt;
    } else {
        if (!wanted || tree.nodes[std::size_t(parentNode)].kind != *wanted)
            return std::nullopt;
        result.parentId = tree.nodes[std::size_t(parentNode)].id;
    }

    // Never on the dragged row itself or under it.
    for (int up = parentNode; up >= 0; up = tree.nodes[std::size_t(up)].parent) {
        if (up == moved)
            return std::nullopt;
    }

    // Between rows: before the row after the drop point, which must be of
    // the dragged kind, as the Inbox and the Trash are not. A drop just above
    // or below a row dragged alone would leave it in place, so it is refused:
    // naming the next row, or the end, could move it past hidden siblings.
    // Several rows dropped there gather at that place.
    if (row >= 0) {
        const std::vector<int> &children = parentNode < 0 ? tree.roots : tree.nodes[std::size_t(parentNode)].children;
        const std::size_t next = std::size_t(std::min(row, int(children.size())));
        if (moved >= 0 && result.more.isEmpty() && tree.nodes[std::size_t(moved)].parent == parentNode) {
            const std::size_t at = std::size_t(tree.nodes[std::size_t(moved)].row);
            if (next == at || next == at + 1)
                return std::nullopt;
        }
        // The rows moved go before the next row that is not one of them.
        std::size_t after = next;
        while (after < children.size()) {
            const QString &id = tree.nodes[std::size_t(children[after])].id;
            if (id != result.id && !result.more.contains(id))
                break;
            ++after;
        }
        if (after < children.size()) {
            const Node &before = tree.nodes[std::size_t(children[after])];
            if (before.kind != result.kind)
                return std::nullopt;
            result.beforeId = before.id;
        }
    }
    return result;
}

SidebarModel::SidebarModel(const Model &model, const KindRegistry &kinds, QObject *parent)
    : QAbstractItemModel(parent), d(std::make_unique<Private>(model, kinds))
{
    d->tree = buildTree(d->model, d->showClosedTasks, d->filter);

    connect(&model, &Model::modelReset, this, [this] {
        beginResetModel();
        d->tree = buildTree(d->model, d->showClosedTasks, d->filter);
        endResetModel();
    });

    // The Trash row's count can change while the rows stay, as when a task
    // of a trashed project is deleted for good, so it is repainted after
    // every change of a project or task, as is the Favorites row's. The row itself comes and goes with
    // the rebuild.
    const auto trashChanged = [this] {
        const QModelIndex trash = indexOf(kTrashId);
        if (trash.isValid())
            emit dataChanged(trash, trash);
        // The Favorites row counts the favorite items not in the trash.
        const QModelIndex favorites = indexOf(kFavoritesId);
        if (favorites.isValid())
            emit dataChanged(favorites, favorites);
    };

    // A change that moves, hides or adds rows resets the tree. Otherwise the
    // task, its tab groups and their items are only repainted.
    connect(&model, &Model::taskChanged, this, [this, trashChanged](const QString &taskId) {
        Tree tree = buildTree(d->model, d->showClosedTasks, d->filter);
        if (!tree.sameShape(d->tree)) {
            beginResetModel();
            d->tree = std::move(tree);
            endResetModel();
            return;
        }
        d->tree = std::move(tree);
        const QModelIndex task = indexOf(taskId);
        if (task.isValid())
            emitChanged(this, task);
        trashChanged();
        // The task's items may show in focus tab groups too.
        emitFocusChanged(this);
    });

    // The same for added and removed tasks, and for groups and projects,
    // whose change repaints only their row.
    const auto rebuild = [this, trashChanged](const QString &id) {
        Tree tree = buildTree(d->model, d->showClosedTasks, d->filter);
        if (!tree.sameShape(d->tree)) {
            beginResetModel();
            d->tree = std::move(tree);
            endResetModel();
            return;
        }
        d->tree = std::move(tree);
        const QModelIndex index = indexOf(id);
        if (index.isValid())
            emit dataChanged(index, index);
        trashChanged();
    };
    for (const auto signal : {&Model::groupAdded, &Model::groupChanged, &Model::groupRemoved, &Model::projectAdded,
                              &Model::projectChanged, &Model::projectRemoved, &Model::taskAdded, &Model::taskRemoved})
        connect(&model, signal, this, rebuild);
    // The project rows of a group are tinted with its colour, so they are
    // repainted too.
    connect(&model, &Model::groupChanged, this, [this](const QString &id) {
        const QModelIndex group = indexOf(id);
        const int rows = rowCount(group);
        if (group.isValid() && rows > 0)
            emit dataChanged(index(0, 0, group), index(rows - 1, 0, group));
    });

    // The Inbox row shows the number of entries. An entry's item may show in
    // a focus tab group, which an added or removed entry shows or hides, so
    // the tree is built again; when it keeps its shape, the focus rows are
    // repainted for a changed title or icon.
    const auto inboxChanged = [this] {
        Tree tree = buildTree(d->model, d->showClosedTasks, d->filter);
        if (!tree.sameShape(d->tree)) {
            beginResetModel();
            d->tree = std::move(tree);
            endResetModel();
            return;
        }
        d->tree = std::move(tree);
        const QModelIndex inbox = indexOf(kInboxId);
        if (inbox.isValid())
            emit dataChanged(inbox, inbox);
        emitFocusChanged(this);
    };
    for (const auto signal : {&Model::inboxEntryAdded, &Model::inboxEntryChanged, &Model::inboxEntryRemoved})
        connect(&model, signal, this, inboxChanged);

    // A focus tab group added, removed or changed in its references resets
    // the tree; a new name or colour repaints its row and its rail.
    const auto focusChanged = [this](const QString &id) {
        Tree tree = buildTree(d->model, d->showClosedTasks, d->filter);
        if (!tree.sameShape(d->tree)) {
            beginResetModel();
            d->tree = std::move(tree);
            endResetModel();
            return;
        }
        d->tree = std::move(tree);
        const QModelIndex index = indexOf(id);
        if (index.isValid())
            emitChanged(this, index);
        // The item rows in their homes show the group's colour and name.
        itemRowsChanged({FocusMarkerRole, Qt::ToolTipRole});
    };
    for (const auto signal : {&Model::focusGroupAdded, &Model::focusGroupChanged, &Model::focusGroupRemoved})
        connect(&model, signal, this, focusChanged);
}

SidebarModel::~SidebarModel() = default;

void SidebarModel::setItemIcons(ItemIcons *icons)
{
    if (d->itemIcons)
        disconnect(d->itemIcons, nullptr, this, nullptr);
    d->itemIcons = icons;
    if (icons)
        connect(icons, &ItemIcons::changed, this, [this] { itemIconsChanged(); });
    itemIconsChanged();
}

// Repaints the item rows, which are the children of the tab group and focus
// tab group rows.
void SidebarModel::itemIconsChanged() { itemRowsChanged({Qt::DecorationRole}); }

void SidebarModel::itemRowsChanged(const QList<int> &roles)
{
    for (const Node &node : d->tree.nodes) {
        if ((node.kind != Kind::TabGroup && node.kind != Kind::FocusGroup) || node.children.empty())
            continue;
        const int first = node.children.front();
        const int last = node.children.back();
        emit dataChanged(createIndex(d->tree.nodes[std::size_t(first)].row, 0, quintptr(first)),
                         createIndex(d->tree.nodes[std::size_t(last)].row, 0, quintptr(last)), roles);
    }
}

void SidebarModel::setShowClosedTasks(bool show)
{
    beginResetModel();
    d->showClosedTasks = show;
    d->tree = buildTree(d->model, d->showClosedTasks, d->filter);
    endResetModel();
}

bool SidebarModel::showClosedTasks() const { return d->showClosedTasks; }

void SidebarModel::setGroupFilter(const GroupFilter *filter)
{
    if (d->filter)
        disconnect(d->filter, nullptr, this, nullptr);
    d->filter = filter;
    if (filter) {
        connect(filter, &GroupFilter::changed, this, [this] {
            beginResetModel();
            d->tree = buildTree(d->model, d->showClosedTasks, d->filter);
            endResetModel();
        });
    }
    beginResetModel();
    d->tree = buildTree(d->model, d->showClosedTasks, d->filter);
    endResetModel();
}

QModelIndex SidebarModel::indexOf(const QString &id) const
{
    const auto it = d->tree.byId.constFind(id);
    if (it == d->tree.byId.constEnd())
        return {};
    return createIndex(d->tree.nodes[std::size_t(*it)].row, 0, quintptr(*it));
}

QModelIndex SidebarModel::indexOfFocusItem(const QString &focusGroupId, const QString &itemId) const
{
    const auto it = d->tree.focusItems.constFind(focusItemKey(focusGroupId, itemId));
    if (it == d->tree.focusItems.constEnd())
        return {};
    return createIndex(d->tree.nodes[std::size_t(*it)].row, 0, quintptr(*it));
}

QModelIndex SidebarModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column != 0 || row < 0 || (parent.isValid() && parent.column() != 0))
        return {};
    const Node *parentNode = d->node(parent);
    if (parent.isValid() && !parentNode)
        return {};
    const std::vector<int> &children = parentNode ? parentNode->children : d->tree.roots;
    if (row >= int(children.size()))
        return {};
    return createIndex(row, 0, quintptr(children[std::size_t(row)]));
}

QModelIndex SidebarModel::parent(const QModelIndex &child) const
{
    const Node *node = d->node(child);
    if (!node || node->parent < 0)
        return {};
    const Node &parentNode = d->tree.nodes[std::size_t(node->parent)];
    return createIndex(parentNode.row, 0, quintptr(node->parent));
}

int SidebarModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid())
        return int(d->tree.roots.size());
    if (parent.column() != 0)
        return 0;
    const Node *node = d->node(parent);
    return node ? int(node->children.size()) : 0;
}

int SidebarModel::columnCount(const QModelIndex & /*parent*/) const { return 1; }

QVariant SidebarModel::data(const QModelIndex &index, int role) const
{
    const Node *node = d->node(index);
    if (!node)
        return {};

    switch (role) {
    case KindRole:
        return int(node->kind);
    case IdRole:
        return node->id;
    case TaskIdRole:
        return node->taskId.isEmpty() ? QVariant() : QVariant(node->taskId);
    case TabGroupIdRole:
        return node->tabGroupId.isEmpty() ? QVariant() : QVariant(node->tabGroupId);
    case FocusGroupIdRole:
        return node->focusGroupId.isEmpty() ? QVariant() : QVariant(node->focusGroupId);
    case ClosedRole:
        return node->closed;
    default:
        break;
    }

    switch (node->kind) {
    case Kind::Focus:
        if (role == Qt::DisplayRole)
            return tr("Focus");
        // A heading, bold; SidebarDelegate draws it muted, without a pill.
        if (role == Qt::FontRole) {
            QFont font;
            font.setBold(true);
            return font;
        }
        if (role == Qt::ToolTipRole)
            return tr("Tabs gathered from any tab group, kept loaded");
        return {};
    case Kind::FocusGroup: {
        const FocusGroup *focusGroup = d->model.focusGroup(node->id);
        if (!focusGroup)
            return {};
        if (role == Qt::DisplayRole)
            return focusGroup->name.isEmpty() ? tr("Untitled focus tab group") : focusGroup->name;
        // As a tab group's: Chrome's colour, the dot and the rail.
        if (role == Qt::DecorationRole || role == TabGroupColourRole) {
            const QColor colour = tints::tabGroupColour(focusGroup->colour, QApplication::palette());
            if (role == TabGroupColourRole)
                return colour;
            return colourDot(colour);
        }
        // The visible references, which are its rows.
        const int count = int(node->children.size());
        if (role == CountRole)
            return count;
        if (role == Qt::ToolTipRole)
            return count == 1 ? tr("1 tab") : tr("%1 tabs").arg(count);
        return {};
    }
    case Kind::Inbox:
        if (role == Qt::DisplayRole)
            return tr("Inbox");
        if (role == Qt::DecorationRole)
            return lineIcon(QStringLiteral("inbox"));
        if (role == CountRole)
            return d->filter ? int(d->filter->inboxEntries().size()) : int(d->model.inboxEntries().size());
        if (role == Qt::ToolTipRole)
            return tr("Pages not yet filed into a tab group");
        return {};
    case Kind::Favorites:
        if (role == Qt::DisplayRole)
            return tr("Favorites");
        if (role == Qt::DecorationRole)
            return lineIcon(QStringLiteral("star"));
        if (role == CountRole)
            return favorites::count(d->model, d->filter);
        if (role == Qt::ToolTipRole)
            return tr("Items marked as favorites, from every tab group");
        return {};
    case Kind::Recent:
        if (role == Qt::DisplayRole)
            return tr("Recent");
        if (role == Qt::DecorationRole)
            return lineIcon(QStringLiteral("recent"));
        if (role == Qt::ToolTipRole)
            return tr("Items changed or opened last, from every tab group");
        return {};
    case Kind::Trash:
        if (role == Qt::DisplayRole)
            return tr("Trash");
        if (role == Qt::DecorationRole)
            return lineIcon(QStringLiteral("trash"));
        if (role == CountRole)
            return trashCount(d->model, d->filter);
        if (role == Qt::ToolTipRole)
            return tr("Deleted projects and tasks, which can be restored");
        return {};
    case Kind::Group: {
        const Group *group = d->model.group(node->id);
        if (!group)
            return {};
        if (role == Qt::DisplayRole)
            return group->name;
        if (role == GroupColourRole)
            return QColor(groupcolours::of(*group));
        // Groups are headings: bold and a little larger than the rows under
        // them. SidebarDelegate puts the name in a pill of the group's colour.
        if (role == Qt::FontRole) {
            QFont font;
            font.setBold(true);
            font.setPointSizeF(font.pointSizeF() * 1.08);
            return font;
        }
        return {};
    }
    case Kind::Project: {
        const Project *project = d->model.project(node->id);
        if (!project)
            return {};
        if (role == Qt::DisplayRole)
            return project->name;
        if (role == GroupColourRole)
            return d->groupColour(project->groupId);
        return {};
    }
    case Kind::Task: {
        const Task *task = d->model.task(node->id);
        if (!task)
            return {};
        if (role == Qt::DisplayRole)
            return task->title;
        // Tasks are in a medium weight, a step above their tab groups. A done
        // task is struck out and an archived one in italics.
        if (role == Qt::FontRole) {
            QFont font;
            font.setWeight(QFont::Medium);
            font.setStrikeOut(task->state == TaskState::Done);
            font.setItalic(task->state == TaskState::Archived);
            return font;
        }
        if (role == Qt::ToolTipRole && task->isClosed())
            return task->state == TaskState::Done ? tr("Done") : tr("Archived");
        // A task with a colour shows a square in it; SidebarDelegate gives
        // the others the task marker.
        if (role == Qt::DecorationRole && groupcolours::isValid(task->colour))
            return colourSquare(QColor(task->colour));
        return {};
    }
    case Kind::TabGroup: {
        const TabGroup *tabGroup = d->tabGroupOf(*node);
        if (!tabGroup)
            return {};
        if (role == Qt::DisplayRole)
            return displaynames::tabGroupName(*tabGroup);
        // Chrome's colour, in its dark variant when the window is dark.
        // SidebarTree draws the rail along the items in it too.
        if (role == Qt::DecorationRole || role == TabGroupColourRole) {
            const QColor colour = tints::tabGroupColour(tabGroup->colour, QApplication::palette());
            if (role == TabGroupColourRole)
                return colour;
            return colourDot(colour);
        }
        if (role == CountRole)
            return int(tabGroup->items.size());
        if (role == Qt::ToolTipRole)
            return tabGroup->items.size() == 1 ? tr("1 tab") : tr("%1 tabs").arg(tabGroup->items.size());
        return {};
    }
    // A FocusItem row shows its item as its home row does.
    case Kind::FocusItem:
    case Kind::Item: {
        const Item *item = node->kind == Kind::FocusItem ? d->model.anyItem(node->id) : d->itemOf(*node);
        if (!item)
            return {};
        const ItemKind *kind = d->kinds.find(item->kind);
        if (role == Qt::DisplayRole)
            return displaynames::itemTitle(*item, kind);
        if (role == Qt::DecorationRole) {
            if (d->itemIcons)
                return d->itemIcons->icon(*item);
            return kind ? lineIcon(kind->iconName()) : lineIcon(QStringLiteral("unknown"));
        }
        // An item row in its home names the focus tab group that shows its
        // page, with that group's colour; SidebarDelegate draws its dot at the
        // right. A FocusItem row sits under that group already.
        const FocusGroup *focusGroup =
            node->kind == Kind::Item && (role == FocusMarkerRole || role == Qt::ToolTipRole)
                ? d->model.focusGroupOfItem(item->id)
                : nullptr;
        if (role == FocusMarkerRole)
            return focusGroup ? QVariant(tints::tabGroupColour(focusGroup->colour, QApplication::palette()))
                              : QVariant();
        // The whole title, which the narrow sidebar may cut short, then the
        // saved address, unless the title is that address already. An item of
        // an unknown kind also says so, and an item in a focus tab group
        // names it.
        // Plain text, since a page or a plugin sets the title, and a tooltip
        // would otherwise guess rich text.
        if (role == Qt::ToolTipRole) {
            QString text = displaynames::itemTitle(*item, kind);
            const QString address = kind ? kind->address(item->config) : QString();
            if (!address.isEmpty() && address != text)
                text += QLatin1Char('\n') + inLines(address);
            if (!kind)
                text += QLatin1Char('\n') + tr("A kind of item this version does not know: %1").arg(item->kind);
            if (focusGroup) {
                const QString name =
                    focusGroup->name.isEmpty() ? tr("Untitled focus tab group") : focusGroup->name;
                text += QLatin1Char('\n') + tr("In Focus") + QStringLiteral(" › ") + name;
            }
            // Only the line breaks in the text break a line: a tooltip would
            // otherwise break even a short address at its punctuation.
            return QString(QStringLiteral("<p style='white-space:pre'>") + text.toHtmlEscaped()
                           + QStringLiteral("</p>"));
        }
        return {};
    }
    }
    return {};
}

// Every row but the Inbox, Favorites, the Trash and the Focus heading is dragged, and
// takes drops on it: a row that holds other rows takes them at its end, and
// every such row takes one of its own kind before it. The top level takes
// groups, and the Focus heading its focus tab groups.
Qt::ItemFlags SidebarModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::ItemIsDropEnabled;
    const Node *node = d->node(index);
    if (!node)
        return Qt::NoItemFlags;
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    switch (node->kind) {
    case Kind::Inbox:
    case Kind::Trash:
    case Kind::Favorites:
    case Kind::Recent:
        flags |= Qt::ItemNeverHasChildren;
        break;
    case Kind::Focus:
        flags |= Qt::ItemIsDropEnabled;
        break;
    case Kind::Item:
    case Kind::FocusItem:
        flags |= Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled | Qt::ItemNeverHasChildren;
        break;
    case Kind::FocusGroup:
    case Kind::Group:
    case Kind::Project:
    case Kind::Task:
    case Kind::TabGroup:
        flags |= Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
        break;
    }
    return flags;
}

Qt::DropActions SidebarModel::supportedDragActions() const { return Qt::MoveAction; }

Qt::DropActions SidebarModel::supportedDropActions() const { return Qt::MoveAction; }

QStringList SidebarModel::mimeTypes() const { return {dragdata::rowMimeType(), dragdata::inboxMimeType()}; }

void SidebarModel::sortInTreeOrder(QModelIndexList &indexes)
{
    // The rows from the top level down to the index; a parent's path is a
    // prefix of its children's, so it sorts before them.
    const auto path = [](QModelIndex index) {
        std::vector<int> rows;
        for (; index.isValid(); index = index.parent())
            rows.push_back(index.row());
        std::reverse(rows.begin(), rows.end());
        return rows;
    };
    std::stable_sort(indexes.begin(), indexes.end(),
                     [&path](const QModelIndex &a, const QModelIndex &b) { return path(a) < path(b); });
}

// A drag carries the draggable rows of the first one's kind, in the tree's
// order: the first as the row, the others in its more list. FocusItem rows
// name their focus tab group, and only its rows go with the first.
QMimeData *SidebarModel::mimeData(const QModelIndexList &indexes) const
{
    QModelIndexList sorted = indexes;
    sortInTreeOrder(sorted);
    std::optional<dragdata::Row> row;
    for (const QModelIndex &index : std::as_const(sorted)) {
        const Node *node = d->node(index);
        if (!node || !isDraggable(node->kind))
            continue;
        const QString parentId = node->kind == Kind::FocusItem ? node->focusGroupId : QString();
        if (!row)
            row = dragdata::Row(node->kind, node->id, {}, parentId);
        else if (node->kind == row->kind && parentId == row->parentId && node->id != row->id
                 && !row->more.contains(node->id))
            row->more.append(node->id);
    }
    return row ? dragdata::makeRow(*row) : nullptr;
}

bool SidebarModel::canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int /*column*/,
                                   const QModelIndex &parent) const
{
    return action == Qt::MoveAction && d->drop(data, row, parent).has_value();
}

// Asks for the move, the filing or the adding to focus and returns false, so the view removes
// nothing: the model's change rebuilds the tree.
bool SidebarModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int /*column*/,
                                const QModelIndex &parent)
{
    if (action != Qt::MoveAction)
        return false;
    const std::optional<Drop> drop = d->drop(data, row, parent);
    if (!drop)
        return false;
    if (drop->toFocus) {
        emit addToFocusRequested(QStringList{drop->id} + drop->more, drop->parentId, drop->beforeId);
    } else if (drop->id.isEmpty()) {
        emit fileRequested(drop->entryIds, drop->parentId, drop->beforeId);
    } else {
        // Several rows each go before the same row, so they keep their order.
        for (const QString &id : QStringList{drop->id} + drop->more)
            emit moveRequested(drop->kind, id, drop->parentId, drop->beforeId);
    }
    return false;
}

} // namespace mirantepages
