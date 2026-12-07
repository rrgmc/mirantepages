// Adapted from mirante-core src/ui/SidebarModel.h.
#pragma once

#include <QAbstractItemModel>
#include <QString>
#include <QStringList>

#include <memory>

namespace mirantepages {

class KindRegistry;
class Model;

// The id of the Inbox row in the sidebar and of the Inbox top tab.
inline const QString kInboxId = QStringLiteral("inbox");
// The id of the Trash row in the sidebar and of the Trash top tab.
inline const QString kTrashId = QStringLiteral("trash");

// The sidebar's tree: the Inbox first, then the Trash while it holds
// something, then groups, projects, tasks, tab groups and items. See
// docs/ui.md#sidebar and docs/plans/m2-editing-and-sync.md#sidebar.
//
// Rows are dragged one at a time, with DragData. Drops follow the table of
// the M2 plan. dropMimeData() emits moveRequested() or fileRequested() and
// returns false, so the view removes nothing; the model's change then
// rebuilds the tree. beforeId names the row after the drop point, or is
// empty for the end, since hidden done tasks and trashed entries are siblings
// too.
class SidebarModel : public QAbstractItemModel {
    Q_OBJECT
public:
    enum class Kind { Inbox, Trash, Group, Project, Task, TabGroup, Item };
    Q_ENUM(Kind)
    enum Role {
        KindRole = Qt::UserRole + 1,  // Kind, as int
        IdRole,                       // entity id; kInboxId for the Inbox
        TaskIdRole,                   // tasks, tab groups, items
        TabGroupIdRole,               // tab groups, items
        GroupColourRole,              // groups, projects: QColor
        CountRole,                    // Inbox: entries; Trash: projects and tasks; tab groups: items; else no value
        ClosedRole,                   // true for a done or archived task and every row under it
    };
    SidebarModel(const Model &model, const KindRegistry &kinds, QObject *parent = nullptr);
    ~SidebarModel() override;

    void setShowClosedTasks(bool show);   // resets the model
    bool showClosedTasks() const;
    QModelIndex indexOf(const QString &id) const;   // invalid if not shown

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    Qt::DropActions supportedDragActions() const override;   // MoveAction
    Qt::DropActions supportedDropActions() const override;   // MoveAction
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;   // one row
    bool canDropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column,
                         const QModelIndex &parent) const override;
    bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column,
                      const QModelIndex &parent) override;

signals:
    void moveRequested(mirantepages::SidebarModel::Kind kind, const QString &id, const QString &parentId,
                       const QString &beforeId);
    void fileRequested(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
