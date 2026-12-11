// Adapted from mirante-core src/core/Model.h.
#pragma once

#include "core/Entities.h"

#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <vector>

namespace mirantepages {

// Everything that reset() puts into the model at once.
struct ModelData {
    WorkspaceInfo workspace;
    std::vector<Group> groups;
    std::vector<Project> projects;
    std::vector<Task> tasks;
    std::vector<InboxEntry> inbox;
    std::vector<FocusGroup> focusGroups;
};

// The workspace in memory. The UI reads only from it. Signals carry ids only;
// receivers look the entity up again. Pointers stay valid until the entity
// changes. Tab groups and items change through their task, since the task
// file is the unit of storage.
class Model : public QObject {
    Q_OBJECT
public:
    explicit Model(QObject *parent = nullptr);
    ~Model() override;

    void reset(ModelData data);   // replaces everything, then emits modelReset() once

    // Recent's changed times (docs/data-model.md#item). While on, which it
    // is by default, setTask() and the setters built on it set changedAt to
    // now on every item of the task that changesContent() compared with
    // the item of the same id held before, in a task or an Inbox entry, or
    // that arrived in another tab group, from the Inbox or another tab
    // group. Every other item that the model holds already keeps the
    // changedAt held, whatever the caller gave. New items, and items that
    // come back with Undo, keep theirs. Store turns it off while it applies
    // files read from disk, which carry their own times.
    void setStampChanges(bool on);
    bool stampsChanges() const;
    // The clock for changedAt; edits::nowUtc() by default. For tests.
    void setClock(std::function<QString()> clock);

    const WorkspaceInfo &workspace() const;
    const std::vector<Profile> &profiles() const;   // never empty: a "Default" profile if none

    const Group *group(const QString &id) const;            // nullptr for an unknown id
    const Project *project(const QString &id) const;
    const Task *task(const QString &id) const;
    const TabGroup *tabGroup(const QString &id) const;
    const Task *taskOfTabGroup(const QString &tabGroupId) const;
    const Item *item(const QString &id) const;
    const TabGroup *tabGroupOfItem(const QString &itemId) const;
    const InboxEntry *inboxEntry(const QString &id) const;
    // The item with the id in a task, else in an Inbox entry; item() looks
    // in tasks only, since its callers expect a tab group.
    const Item *anyItem(const QString &id) const;
    const FocusGroup *focusGroup(const QString &id) const;

    std::vector<const Group *> groups() const;                              // unsorted
    std::vector<const Project *> projectsOfGroup(const QString &groupId) const;
    std::vector<const Task *> tasksOfProject(const QString &projectId) const;
    std::vector<const InboxEntry *> inboxEntries() const;                   // by addedAt, then id
    std::vector<const Project *> projects() const;   // all, trashed included, unsorted
    std::vector<const Task *> tasks() const;         // all, trashed included, unsorted
    std::vector<const FocusGroup *> focusGroups() const;   // by order, then id

    // Focus tab groups hold references to items (docs/data-model.md#focus-tab-group).
    // A reference is visible, and shows a tab, when its item exists
    // (anyItem()), the item's task and its project are not in the trash, and
    // no focus tab group earlier in order names the same id.
    //
    // The focus tab group of the item's visible reference, or nullptr.
    const FocusGroup *focusGroupOfItem(const QString &itemId) const;
    // The items of the visible references of a focus tab group, in tab order.
    std::vector<const Item *> focusItems(const QString &focusGroupId) const;
    // Every focus tab group that names the item, visible or not, by order.
    std::vector<const FocusGroup *> focusGroupsNaming(const QString &itemId) const;

    // True when the task, or its project, is in the trash.
    bool taskInTrash(const QString &taskId) const;

    void setWorkspace(const WorkspaceInfo &workspace);
    void setGroup(const Group &group);
    void setProject(const Project &project);
    void setTask(const Task &task);
    void setTabGroup(const QString &taskId, const TabGroup &tabGroup);  // add or replace, then taskChanged
    void setItem(const QString &tabGroupId, const Item &item);          // add or replace, then taskChanged
    void setInboxEntry(const InboxEntry &entry);
    void setFocusGroup(const FocusGroup &group);
    void removeGroup(const QString &id);       // removes its projects and their tasks first
    void removeProject(const QString &id);     // removes its tasks first
    void removeTask(const QString &id);
    void removeInboxEntry(const QString &id);
    void removeFocusGroup(const QString &id);

    // Moves a tab group to index in the task toTaskId, within its task or to
    // another. index counts the destination's tab groups without the moved
    // one, clamped; -1 is the end. Emits taskChanged(toTaskId), then
    // taskChanged(from) when the tasks differ, so Store writes the new file
    // first (docs/data-model.md#tab-group). Nothing happens for an unknown id
    // or task.
    void moveTabGroup(const QString &tabGroupId, const QString &toTaskId, int index);
    // The same for an item, to index in the tab group toTabGroupId, in its
    // task or another.
    void moveItem(const QString &itemId, const QString &toTabGroupId, int index);
    void removeTabGroup(const QString &id);   // then taskChanged
    void removeItem(const QString &id);       // then taskChanged

    // Duplicate ids. While a reload of a move made elsewhere has read only
    // the new task file, two tasks hold the same tab group. setTask() accepts
    // this: lookups by id then find the tab group, and its items, in the task
    // set last. When that task drops it, lookups find it in the other task,
    // if that still holds it. reset() keeps the rule that the first holder
    // wins.

signals:
    void modelReset();
    void workspaceChanged();
    void groupAdded(const QString &id);
    void groupChanged(const QString &id);
    void groupRemoved(const QString &id);
    void projectAdded(const QString &id);
    void projectChanged(const QString &id);
    void projectRemoved(const QString &id);
    void taskAdded(const QString &id);
    void taskChanged(const QString &id);
    void taskRemoved(const QString &id);
    void inboxEntryAdded(const QString &id);
    void inboxEntryChanged(const QString &id);
    void inboxEntryRemoved(const QString &id);
    // Only for changes to focus tab groups themselves. A change to a task or
    // an Inbox entry can change what a focus tab group shows; views listen
    // to those signals too.
    void focusGroupAdded(const QString &id);
    void focusGroupChanged(const QString &id);
    void focusGroupRemoved(const QString &id);

private:
    Task stamped(Task task) const;

    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
