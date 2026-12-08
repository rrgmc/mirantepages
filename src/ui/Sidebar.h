// Adapted from mirante-core src/ui/Sidebar.h.
#pragma once

#include "core/DeviceSettings.h"
#include "ui/SidebarModel.h"

#include <QString>
#include <QWidget>

#include <functional>
#include <memory>

class QEvent;
class QMenu;

namespace mirantepages {

class KindRegistry;
class Model;
class SidebarModel;
class SidebarTree;

// The sidebar: a header with its buttons, as in Mirante, and the tree.
// The + button and the context menus are filled by MenuFillers, which
// MainWindow takes from EntityActions. See docs/plans/m2-editing-and-sync.md#sidebar.
class Sidebar : public QWidget {
    Q_OBJECT
public:
    using MenuFiller = std::function<void(QMenu *menu, SidebarModel::Kind kind, const QString &id)>;

    Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~Sidebar() override;

    SidebarModel *model() const;
    SidebarTree *tree() const;
    void setShowClosedTasks(bool show);   // also checks the filter button
    bool showClosedTasks() const;
    void expandAll();     // projects first, then tasks
    void collapseAll();   // tasks first, then projects
    SidebarState state() const;
    void setState(const SidebarState &state);
    void reveal(const QString &id);   // expands its parents and selects it

    void setMenuFiller(MenuFiller filler);      // the context menu of a row
    void setAddMenuFiller(MenuFiller filler);   // the + button, with the current row; Inbox and empty id for none
    SidebarModel::Kind currentKind() const;     // Inbox when no row is current
    QString currentId() const;                  // empty when no row is current

signals:
    void tabGroupOpenRequested(const QString &tabGroupId, const QString &itemId);  // itemId may be empty
    void inboxOpenRequested();
    void trashOpenRequested();
    void showClosedTasksChanged(bool show);
    void hideRequested();   // the « button in the header
    void removeRequested(mirantepages::SidebarModel::Kind kind, const QString &id);   // Delete; Backspace on macOS
    void editRequested(mirantepages::SidebarModel::Kind kind, const QString &id);     // F2

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
