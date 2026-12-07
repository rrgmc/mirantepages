// Adapted from mirante-core src/ui/SidebarModel.h.
#pragma once

#include <QAbstractItemModel>
#include <QString>

#include <memory>

namespace mirantepages {

class KindRegistry;
class Model;

// The id of the Inbox row in the sidebar and of the Inbox top tab.
inline const QString kInboxId = QStringLiteral("inbox");

// The sidebar's tree: the Inbox first, then groups, projects, tasks, tab
// groups and items. See docs/ui.md.
class SidebarModel : public QAbstractItemModel {
    Q_OBJECT
public:
    enum class Kind { Inbox, Group, Project, Task, TabGroup, Item };
    enum Role {
        KindRole = Qt::UserRole + 1,  // Kind, as int
        IdRole,                       // entity id; kInboxId for the Inbox
        TaskIdRole,                   // tasks, tab groups, items
        TabGroupIdRole,               // tab groups, items
        GroupColourRole,              // groups, projects: QColor
        CountRole,                    // Inbox: entries; tab groups: items; else no value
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

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
