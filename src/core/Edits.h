// Adapted from mirante-core src/core/Edits.h.
#pragma once

#include "core/Entities.h"

#include <QJsonObject>
#include <QString>

#include <vector>

// Changes to entities as pure functions: each takes values and returns the
// changed values, for the Model's setters. They do not touch the model. See
// docs/plans/m2-editing-and-sync.md#edits.
namespace mirantepages::edits {

QString newId();    // a new UUID without braces
QString nowUtc();   // "2026-12-07T10:15:00Z": ISO 8601 UTC, to the second

// New entities, with order 0. Callers set order to nextOrder() of the
// siblings, so the new one comes last.
Group newGroup(const QString &name);
Project newProject(const QString &groupId, const QString &name);
Task newTask(const QString &projectId, const QString &title);   // active, no tab groups
TabGroup newTabGroup(const QString &name, const QString &colour = QStringLiteral("grey"));
Item newItem(const QString &kind, const QString &title, const QJsonObject &config);  // addedAt = nowUtc()

// One more than the highest order of the siblings, or 0 for none.
int nextOrder(const std::vector<int> &orders);

// Moves an entity to index among its siblings and renumbers order from 0.
// siblings are every group, or every project of one group, or every task of
// one project, hidden and trashed ones included, in any order; the moved one
// is among them, with its new parent already set. index counts the others in
// sorted order (Sorting.h) and is clamped; a negative index is 0. Returns,
// in their new order, the siblings whose order changed, and the moved one
// always, since its parent may have changed. An unknown id returns nothing.
std::vector<Group> moveGroup(std::vector<Group> groups, const QString &id, int index);
std::vector<Project> moveProject(std::vector<Project> siblings, const QString &id, int index);
std::vector<Task> moveTask(std::vector<Task> siblings, const QString &id, int index);

// Within one task. index counts the list without the entry and is clamped;
// a negative index means the end. Inserting an id the task already holds
// moves it. An unknown tab group returns the task unchanged.
Task insertTabGroup(Task task, const TabGroup &tabGroup, int index);
Task removeTabGroup(Task task, const QString &tabGroupId);
Task insertItem(Task task, const QString &tabGroupId, const Item &item, int index);
Task removeItem(Task task, const QString &itemId);

// The name to suggest for a tab group made from Inbox entries: their
// suggestedName when every entry has the same non-empty one, else empty.
QString suggestedName(const std::vector<const InboxEntry *> &entries);

} // namespace mirantepages::edits
