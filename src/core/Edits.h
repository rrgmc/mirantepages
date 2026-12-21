// Adapted from mirante-core src/core/Edits.h.
#pragma once

#include "core/Entities.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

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
FocusGroup newFocusGroup(const QString &name, const QString &colour = QStringLiteral("grey"));  // no items

// Whether after differs from before by an edit that counts as a change of
// the item for Recent (docs/ui.md#recent): its kind, profile, icon, title
// prefix or config, except config.zoom, or its title, unless the title follows
// the page (after.titleFromPage). Its favorite flag, shortcut, changedAt and
// addedAt do not count.
bool changesContent(const Item &before, const Item &after);

// The time an item was last changed, for Recent: changedAt, else addedAt.
QString lastChanged(const Item &item);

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
// The same for focus tab groups, which are sorted by order, then id.
std::vector<FocusGroup> moveFocusGroup(std::vector<FocusGroup> all, const QString &id, int index);

// Within one task. index counts the list without the entry and is clamped;
// a negative index means the end. Inserting an id the task already holds
// moves it. An unknown tab group returns the task unchanged.
Task insertTabGroup(Task task, const TabGroup &tabGroup, int index);
Task removeTabGroup(Task task, const QString &tabGroupId);
Task insertItem(Task task, const QString &tabGroupId, const Item &item, int index);
Task removeItem(Task task, const QString &itemId);

// The references of a focus tab group. insertFocusItems() puts itemIds, in
// their order and each once, before beforeId, or at the end when beforeId is
// empty or not in the group. Ids the group already holds move to the new
// place; when beforeId is one of them, the place is before the next id that
// does not move. Empty ids are skipped. removeFocusItems() takes the ids out.
// A list that changes no longer keeps a stored array from extra
// (FocusGroup::items); one that does not change comes back as it was.
FocusGroup insertFocusItems(FocusGroup group, const QStringList &itemIds, const QString &beforeId);
FocusGroup removeFocusItems(FocusGroup group, const QStringList &itemIds);

// The name to suggest for a tab group made from Inbox entries: their
// suggestedName when every entry has the same non-empty one, else empty.
QString suggestedName(const std::vector<const InboxEntry *> &entries);

} // namespace mirantepages::edits
