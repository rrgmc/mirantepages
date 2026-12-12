// Adapted from mirante-core src/ui/SidebarModel.h.
#pragma once

#include <QAbstractItemModel>
#include <QString>
#include <QStringList>

#include <memory>

namespace mirantepages {

class GroupFilter;
class ItemIcons;
class KindRegistry;
class Model;

// The id of the Inbox row in the sidebar and of the Inbox view.
inline const QString kInboxId = QStringLiteral("inbox");
// The id of the Trash row in the sidebar and of the Trash view.
inline const QString kTrashId = QStringLiteral("trash");
// The id of the Favorites row in the sidebar and of the Favorites view.
inline const QString kFavoritesId = QStringLiteral("favorites");
// The id of the Recent row in the sidebar and of the Recent view.
inline const QString kRecentId = QStringLiteral("recent");
// The id of the Focus heading row in the sidebar. See docs/ui.md#focus.
inline const QString kFocusId = QStringLiteral("focus");

// The sidebar's tree: the Inbox first, then Favorites, then Recent, then the Trash while
// it holds something, then the Focus heading, then groups, projects, tasks, tab groups and items. See
// docs/ui.md#sidebar and docs/plans/m2-editing-and-sync.md#sidebar.
//
// The selected rows, all of one kind, are dragged together with DragData,
// in the tree's order (decision 0040). Drops follow the table of the M2 plan. dropMimeData() emits moveRequested() or fileRequested() and
// returns false, so the view removes nothing; the model's change then
// rebuilds the tree. beforeId names the row after the drop point, or is
// empty for the end, since hidden done tasks and trashed entries are siblings
// too.
class SidebarModel : public QAbstractItemModel {
    Q_OBJECT
public:
    // Focus is the heading of the focus tab groups; FocusGroup a focus tab
    // group; FocusItem a visible reference in one, whose IdRole is the item's
    // id, so indexOf() keeps finding the item's home row.
    // Favorites is the row of the favorite items' list, Recent the row of
    // the items changed and opened last.
    enum class Kind { Inbox, Trash, Group, Project, Task, TabGroup, Item, Focus, FocusGroup, FocusItem, Favorites, Recent };
    Q_ENUM(Kind)
    enum Role {
        KindRole = Qt::UserRole + 1,  // Kind, as int
        IdRole,                       // entity id; kInboxId for the Inbox
        TaskIdRole,                   // tasks, tab groups, items
        TabGroupIdRole,               // tab groups, items
        GroupColourRole,              // groups, projects: QColor
        CountRole,                    // Inbox: entries; Favorites: favorite items; Trash: projects and tasks;
                                      // tab groups: items; else no value
        ClosedRole,                   // true for a done or archived task and every row under it
        TabGroupColourRole,           // tab groups: QColor, the colour of their dot
        FocusGroupIdRole,             // focus tab groups and their FocusItem rows
        FocusMarkerRole,              // items in a focus tab group: QColor, that focus tab group's colour
    };
    SidebarModel(const Model &model, const KindRegistry &kinds, QObject *parent = nullptr);
    ~SidebarModel() override;

    // The icons of item rows; without it, the kind's line icon.
    void setItemIcons(ItemIcons *icons);
    void setShowClosedTasks(bool show);   // resets the model
    bool showClosedTasks() const;
    // Shows only what the filter shows, and follows it; resets the model.
    // Without one, everything. See docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);
    QModelIndex indexOf(const QString &id) const;   // invalid if not shown
    // The FocusItem row of itemId under the focus tab group; invalid if not shown.
    QModelIndex indexOfFocusItem(const QString &focusGroupId, const QString &itemId) const;
    // Sorts indexes from the top of the tree down, whether their parents are
    // expanded or not.
    static void sortInTreeOrder(QModelIndexList &indexes);

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    Qt::DropActions supportedDragActions() const override;   // MoveAction
    Qt::DropActions supportedDropActions() const override;   // MoveAction
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;   // the rows of the first one's kind
    bool canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column,
                         const QModelIndex &parent) const override;
    bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column,
                      const QModelIndex &parent) override;

signals:
    void moveRequested(mirantepages::SidebarModel::Kind kind, const QString &id, const QString &parentId,
                       const QString &beforeId);
    void fileRequested(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId);
    // Item rows, tabs or FocusItem rows dropped on a focus tab group, before
    // beforeId (an item id; empty for the end).
    void addToFocusRequested(const QStringList &itemIds, const QString &focusGroupId, const QString &beforeId);

private:
    void itemIconsChanged();
    // Emits dataChanged() for roles on every item and FocusItem row.
    void itemRowsChanged(const QList<int> &roles);
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
