// Adapted from mirante-core src/core/Edits.cpp.
#include "core/Edits.h"

// T0 stubs. Task T2 implements these.

namespace mirantepages::edits {

QString newId() { return {}; }
QString nowUtc() { return {}; }

Group newGroup(const QString &) { return {}; }
Project newProject(const QString &, const QString &) { return {}; }
Task newTask(const QString &, const QString &) { return {}; }
TabGroup newTabGroup(const QString &, const QString &) { return {}; }
Item newItem(const QString &, const QString &, const QJsonObject &) { return {}; }

int nextOrder(const std::vector<int> &) { return 0; }

std::vector<Group> moveGroup(std::vector<Group>, const QString &, int) { return {}; }
std::vector<Project> moveProject(std::vector<Project>, const QString &, int) { return {}; }
std::vector<Task> moveTask(std::vector<Task>, const QString &, int) { return {}; }

Task insertTabGroup(Task task, const TabGroup &, int) { return task; }
Task removeTabGroup(Task task, const QString &) { return task; }
Task insertItem(Task task, const QString &, const Item &, int) { return task; }
Task removeItem(Task task, const QString &) { return task; }

QString suggestedName(const std::vector<const InboxEntry *> &) { return {}; }

} // namespace mirantepages::edits
