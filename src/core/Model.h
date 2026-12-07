// Adapted from mirante-core src/core/Model.h.
#pragma once

#include "core/Entities.h"

#include <QObject>
#include <QString>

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

    std::vector<const Group *> groups() const;                              // unsorted
    std::vector<const Project *> projectsOfGroup(const QString &groupId) const;
    std::vector<const Task *> tasksOfProject(const QString &projectId) const;
    std::vector<const InboxEntry *> inboxEntries() const;                   // by addedAt, then id

    // True when the task, or its project, is in the trash.
    bool taskInTrash(const QString &taskId) const;

    void setWorkspace(const WorkspaceInfo &workspace);
    void setGroup(const Group &group);
    void setProject(const Project &project);
    void setTask(const Task &task);
    void setTabGroup(const QString &taskId, const TabGroup &tabGroup);  // add or replace, then taskChanged
    void setItem(const QString &tabGroupId, const Item &item);          // add or replace, then taskChanged
    void setInboxEntry(const InboxEntry &entry);
    void removeGroup(const QString &id);       // removes its projects and their tasks first
    void removeProject(const QString &id);     // removes its tasks first
    void removeTask(const QString &id);
    void removeInboxEntry(const QString &id);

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

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
