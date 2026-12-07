// Adapted from mirante-core src/ui/EntityActions.cpp.
#include "ui/EntityActions.h"

// T0 stubs. Task T5 implements these.

namespace mirantepages {

struct EntityActions::Private {
};

EntityActions::EntityActions(Model &, DeviceSettings &, const KindRegistry &, QWidget *)
    : d(std::make_unique<Private>())
{
}
EntityActions::~EntityActions() = default;

void EntityActions::setWorkspaceDir(const QString &) {}
void EntityActions::setExec(std::function<bool(QDialog &dialog)>) {}
void EntityActions::setConfirm(std::function<bool(const QString &question)>) {}
void EntityActions::setModifiers(std::function<Qt::KeyboardModifiers()>) {}
QString EntityActions::newGroup() { return {}; }
QString EntityActions::newProject(const QString &) { return {}; }
QString EntityActions::newTask(const QString &) { return {}; }
QString EntityActions::newTabGroup(const QString &) { return {}; }
QString EntityActions::newItem(const QString &, const QString &) { return {}; }
void EntityActions::editGroup(const QString &) {}
void EntityActions::editProject(const QString &) {}
void EntityActions::editTask(const QString &) {}
void EntityActions::editTabGroup(const QString &) {}
void EntityActions::editItem(const QString &) {}
void EntityActions::setState(const QString &, TaskState) {}
void EntityActions::editRow(SidebarModel::Kind, const QString &) {}
void EntityActions::moveGroup(const QString &, const QString &) {}
void EntityActions::moveProject(const QString &, const QString &, const QString &) {}
void EntityActions::moveTask(const QString &, const QString &, const QString &) {}
void EntityActions::moveTabGroup(const QString &, const QString &, const QString &) {}
void EntityActions::moveItem(const QString &, const QString &, const QString &) {}
void EntityActions::moveRow(SidebarModel::Kind, const QString &, const QString &, const QString &) {}
void EntityActions::moveTabGroupTo(const QString &) {}
void EntityActions::moveItemTo(const QString &) {}
void EntityActions::trashProject(const QString &) {}
void EntityActions::trashTask(const QString &) {}
void EntityActions::restoreProject(const QString &) {}
void EntityActions::restoreTask(const QString &) {}
void EntityActions::emptyTrash() {}
int EntityActions::trashedProjectCount() const { return 0; }
int EntityActions::trashedTaskCount() const { return 0; }
void EntityActions::removeGroup(const QString &) {}
void EntityActions::removeProject(const QString &) {}
void EntityActions::removeTask(const QString &) {}
void EntityActions::removeTabGroup(const QString &) {}
void EntityActions::removeItem(const QString &) {}
void EntityActions::removeRow(SidebarModel::Kind, const QString &) {}
void EntityActions::fileEntries(const QStringList &, const QString &, const QString &) {}
void EntityActions::fileEntriesTo(const QStringList &) {}
QString EntityActions::newTabGroupFromEntries(const QStringList &) { return {}; }
void EntityActions::removeEntries(const QStringList &) {}
void EntityActions::undo() {}
void EntityActions::fillMenu(QMenu *, SidebarModel::Kind, const QString &) {}
void EntityActions::fillTrashMenu(QMenu *, SidebarModel::Kind, const QString &) {}
void EntityActions::fillAddMenu(QMenu *, SidebarModel::Kind, const QString &) {}

} // namespace mirantepages
