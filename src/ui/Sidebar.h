// Adapted from mirante-core src/ui/Sidebar.h.
#pragma once

#include "core/DeviceSettings.h"

#include <QString>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class KindRegistry;
class Model;
class SidebarModel;
class SidebarTree;

// The sidebar: a header with the workspace name and its buttons, and the tree.
class Sidebar : public QWidget {
    Q_OBJECT
public:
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

signals:
    void tabGroupOpenRequested(const QString &tabGroupId, const QString &itemId);  // itemId may be empty
    void inboxOpenRequested();
    void showClosedTasksChanged(bool show);

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
