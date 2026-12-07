// Adapted from mirante-core src/ui/SidebarModel.cpp.
#include "ui/SidebarModel.h"

#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/LineIcons.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QPalette>

#include <cstddef>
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
    bool closed = false;        // a done or archived task, and every row under it
    int parent = -1;            // node index, or -1 for a top-level row
    int row = 0;
    std::vector<int> children;  // node indices
};

struct Tree {
    std::vector<Node> nodes;
    std::vector<int> roots;
    QHash<QString, int> byId;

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
        node.closed = up.closed;
    }
    std::vector<int> &siblings = parent < 0 ? tree.roots : tree.nodes[std::size_t(parent)].children;
    node.row = int(siblings.size());
    siblings.push_back(index);
    tree.nodes.push_back(std::move(node));
    // Ids are unique across the workspace; if one is not, the first row keeps it.
    if (!tree.byId.contains(id))
        tree.byId.insert(id, index);
    return index;
}

// The Inbox first, then groups, projects and tasks, sorted, then the tab
// groups and items of each task in their stored order.
Tree buildTree(const Model &model, bool showClosedTasks)
{
    Tree tree;
    addNode(tree, SidebarModel::Kind::Inbox, kInboxId, -1);
    for (const Group *group : sorting::sortedGroups(model.groups())) {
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

// Repaints a row and every row under it.
void emitChanged(SidebarModel *model, const QModelIndex &parent)
{
    emit model->dataChanged(parent, parent);
    const int rows = model->rowCount(parent);
    for (int row = 0; row < rows; ++row)
        emitChanged(model, model->index(row, 0, parent));
}

} // namespace

struct SidebarModel::Private {
    const Model &model;
    const KindRegistry &kinds;
    bool showClosedTasks = false;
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
};

SidebarModel::SidebarModel(const Model &model, const KindRegistry &kinds, QObject *parent)
    : QAbstractItemModel(parent), d(std::make_unique<Private>(model, kinds))
{
    d->tree = buildTree(d->model, d->showClosedTasks);

    connect(&model, &Model::modelReset, this, [this] {
        beginResetModel();
        d->tree = buildTree(d->model, d->showClosedTasks);
        endResetModel();
    });

    // A change that moves, hides or adds rows resets the tree. Otherwise the
    // task, its tab groups and their items are only repainted.
    connect(&model, &Model::taskChanged, this, [this](const QString &taskId) {
        Tree tree = buildTree(d->model, d->showClosedTasks);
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
    });

    // The same for added and removed tasks, and for groups and projects,
    // whose change repaints only their row.
    const auto rebuild = [this](const QString &id) {
        Tree tree = buildTree(d->model, d->showClosedTasks);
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

    // The Inbox row shows the number of entries.
    const auto inboxChanged = [this] {
        const QModelIndex inbox = indexOf(kInboxId);
        if (inbox.isValid())
            emit dataChanged(inbox, inbox);
    };
    for (const auto signal : {&Model::inboxEntryAdded, &Model::inboxEntryChanged, &Model::inboxEntryRemoved})
        connect(&model, signal, this, inboxChanged);
}

SidebarModel::~SidebarModel() = default;

void SidebarModel::setShowClosedTasks(bool show)
{
    beginResetModel();
    d->showClosedTasks = show;
    d->tree = buildTree(d->model, d->showClosedTasks);
    endResetModel();
}

bool SidebarModel::showClosedTasks() const { return d->showClosedTasks; }

QModelIndex SidebarModel::indexOf(const QString &id) const
{
    const auto it = d->tree.byId.constFind(id);
    if (it == d->tree.byId.constEnd())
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
    case ClosedRole:
        return node->closed;
    default:
        break;
    }

    switch (node->kind) {
    case Kind::Inbox:
        if (role == Qt::DisplayRole)
            return tr("Inbox");
        if (role == Qt::DecorationRole)
            return lineIcon(QStringLiteral("inbox"));
        if (role == CountRole)
            return int(d->model.inboxEntries().size());
        if (role == Qt::ToolTipRole)
            return tr("Pages not yet filed into a tab group");
        return {};
    case Kind::Trash:
        // T0 stub: no Trash row is made yet. Task T6 adds it.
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
        if (role == Qt::FontRole && task->isClosed()) {
            QFont font;
            font.setStrikeOut(task->state == TaskState::Done);
            font.setItalic(task->state == TaskState::Archived);
            return font;
        }
        if (role == Qt::ToolTipRole && task->isClosed())
            return task->state == TaskState::Done ? tr("Done") : tr("Archived");
        return {};
    }
    case Kind::TabGroup: {
        const TabGroup *tabGroup = d->tabGroupOf(*node);
        if (!tabGroup)
            return {};
        if (role == Qt::DisplayRole)
            return displaynames::tabGroupName(*tabGroup);
        // Chrome's colour, in its dark variant when the window is dark.
        if (role == Qt::DecorationRole)
            return colourDot(tints::tabGroupColour(tabGroup->colour, QApplication::palette()));
        if (role == CountRole)
            return int(tabGroup->items.size());
        if (role == Qt::ToolTipRole)
            return tabGroup->items.size() == 1 ? tr("1 tab") : tr("%1 tabs").arg(tabGroup->items.size());
        return {};
    }
    case Kind::Item: {
        const Item *item = d->itemOf(*node);
        if (!item)
            return {};
        const ItemKind *kind = d->kinds.find(item->kind);
        const QString address = kind ? kind->address(item->config) : QString();
        if (role == Qt::DisplayRole)
            return displaynames::itemTitle(*item, kind);
        if (role == Qt::DecorationRole)
            return kind ? lineIcon(kind->iconName()) : lineIcon(QStringLiteral("unknown"));
        if (role == Qt::ToolTipRole) {
            if (!kind)
                return tr("A kind of item this version does not know: %1").arg(item->kind);
            return address.isEmpty() ? kind->name() : address;
        }
        return {};
    }
    }
    return {};
}

Qt::ItemFlags SidebarModel::flags(const QModelIndex &index) const
{
    const Node *node = d->node(index);
    if (!node)
        return Qt::NoItemFlags;
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (node->kind == Kind::Inbox || node->kind == Kind::Item)
        flags |= Qt::ItemNeverHasChildren;
    return flags;
}

// T0 stubs. Task T6 implements these.
Qt::DropActions SidebarModel::supportedDragActions() const { return Qt::MoveAction; }
Qt::DropActions SidebarModel::supportedDropActions() const { return Qt::MoveAction; }
QStringList SidebarModel::mimeTypes() const { return {}; }
QMimeData *SidebarModel::mimeData(const QModelIndexList &) const { return nullptr; }
bool SidebarModel::canDropMimeData(const QMimeData *, Qt::DropAction, int, int, const QModelIndex &) const
{
    return false;
}
bool SidebarModel::dropMimeData(const QMimeData *, Qt::DropAction, int, int, const QModelIndex &) { return false; }

} // namespace mirantepages
