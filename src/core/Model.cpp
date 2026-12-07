// Adapted from mirante-core src/core/Model.cpp.
#include "core/Model.h"

#include <QHash>
#include <QStringList>

#include <algorithm>
#include <map>
#include <utility>

namespace mirantepages {

namespace {

// The profiles of a workspace that lists none.
std::vector<Profile> defaultProfiles()
{
    Profile profile;
    profile.id = QStringLiteral("default");
    profile.name = Model::tr("Default");
    return {profile};
}

template <typename T>
const T *find(const std::map<QString, T> &map, const QString &id)
{
    const auto it = map.find(id);
    return it == map.end() ? nullptr : &it->second;
}

// The first tab group of task with the id, or nullptr.
const TabGroup *findTabGroup(const Task &task, const QString &id)
{
    for (const TabGroup &tabGroup : task.tabGroups) {
        if (tabGroup.id == id)
            return &tabGroup;
    }
    return nullptr;
}

// The first tab group of task that holds the item, or nullptr.
const TabGroup *findTabGroupOfItem(const Task &task, const QString &itemId)
{
    for (const TabGroup &tabGroup : task.tabGroups) {
        for (const Item &item : tabGroup.items) {
            if (item.id == itemId)
                return &tabGroup;
        }
    }
    return nullptr;
}

const Item *findItem(const TabGroup &tabGroup, const QString &id)
{
    for (const Item &item : tabGroup.items) {
        if (item.id == id)
            return &item;
    }
    return nullptr;
}

} // namespace

// std::map keeps the address of each value stable while other entries are
// added or removed. Tab groups and items live in their task's vectors, which
// only change when the task is replaced.
struct Model::Private
{
    WorkspaceInfo workspace;
    std::vector<Profile> profiles = defaultProfiles();
    std::map<QString, Group> groups;
    std::map<QString, Project> projects;
    std::map<QString, Task> tasks;
    std::map<QString, InboxEntry> inbox;
    QHash<QString, QString> taskIdOfTabGroup;   // tab group id to the id of the task that holds it
    QHash<QString, QString> taskIdOfItem;       // item id to the id of the task that holds it

    void setProfiles()
    {
        profiles = workspace.profiles.empty() ? defaultProfiles() : workspace.profiles;
    }

    // Maps each tab group and item of task to the task, unless another task
    // holds it first.
    void indexTask(const Task &task)
    {
        for (const TabGroup &tabGroup : task.tabGroups) {
            if (!taskIdOfTabGroup.contains(tabGroup.id))
                taskIdOfTabGroup.insert(tabGroup.id, task.id);
            for (const Item &item : tabGroup.items) {
                if (!taskIdOfItem.contains(item.id))
                    taskIdOfItem.insert(item.id, task.id);
            }
        }
    }

    // Removes the tab groups and items of task from the indexes. An id that a
    // task in tasks also holds is mapped to that task instead.
    void unindexTask(const Task &task)
    {
        for (const TabGroup &tabGroup : task.tabGroups) {
            const auto it = taskIdOfTabGroup.find(tabGroup.id);
            if (it != taskIdOfTabGroup.end() && it.value() == task.id) {
                taskIdOfTabGroup.erase(it);
                for (const auto &[otherId, other] : tasks) {
                    if (findTabGroup(other, tabGroup.id)) {
                        taskIdOfTabGroup.insert(tabGroup.id, otherId);
                        break;
                    }
                }
            }
            for (const Item &item : tabGroup.items) {
                const auto itemIt = taskIdOfItem.find(item.id);
                if (itemIt == taskIdOfItem.end() || itemIt.value() != task.id)
                    continue;
                taskIdOfItem.erase(itemIt);
                for (const auto &[otherId, other] : tasks) {
                    if (findTabGroupOfItem(other, item.id)) {
                        taskIdOfItem.insert(item.id, otherId);
                        break;
                    }
                }
            }
        }
    }
};

Model::Model(QObject *parent)
    : QObject(parent)
    , d(std::make_unique<Private>())
{
}

Model::~Model() = default;

void Model::reset(ModelData data)
{
    auto fresh = std::make_unique<Private>();
    fresh->workspace = std::move(data.workspace);
    fresh->setProfiles();
    // The first entity with an id wins, as in the indexes.
    for (Group &group : data.groups) {
        const QString id = group.id;
        fresh->groups.try_emplace(id, std::move(group));
    }
    for (Project &project : data.projects) {
        const QString id = project.id;
        fresh->projects.try_emplace(id, std::move(project));
    }
    for (Task &task : data.tasks) {
        const QString id = task.id;
        fresh->tasks.try_emplace(id, std::move(task));
    }
    for (InboxEntry &entry : data.inbox) {
        const QString id = entry.id;
        fresh->inbox.try_emplace(id, std::move(entry));
    }
    for (const auto &entry : fresh->tasks)
        fresh->indexTask(entry.second);
    d = std::move(fresh);
    emit modelReset();
}

const WorkspaceInfo &Model::workspace() const { return d->workspace; }

const std::vector<Profile> &Model::profiles() const { return d->profiles; }

const Group *Model::group(const QString &id) const { return find(d->groups, id); }
const Project *Model::project(const QString &id) const { return find(d->projects, id); }
const Task *Model::task(const QString &id) const { return find(d->tasks, id); }
const InboxEntry *Model::inboxEntry(const QString &id) const { return find(d->inbox, id); }

const TabGroup *Model::tabGroup(const QString &id) const
{
    const Task *t = taskOfTabGroup(id);
    return t ? findTabGroup(*t, id) : nullptr;
}

const Task *Model::taskOfTabGroup(const QString &tabGroupId) const
{
    const auto it = d->taskIdOfTabGroup.constFind(tabGroupId);
    return it == d->taskIdOfTabGroup.constEnd() ? nullptr : task(it.value());
}

const Item *Model::item(const QString &id) const
{
    const TabGroup *tabGroup = tabGroupOfItem(id);
    return tabGroup ? findItem(*tabGroup, id) : nullptr;
}

const TabGroup *Model::tabGroupOfItem(const QString &itemId) const
{
    const auto it = d->taskIdOfItem.constFind(itemId);
    if (it == d->taskIdOfItem.constEnd())
        return nullptr;
    const Task *t = task(it.value());
    return t ? findTabGroupOfItem(*t, itemId) : nullptr;
}

std::vector<const Group *> Model::groups() const
{
    std::vector<const Group *> result;
    result.reserve(d->groups.size());
    for (const auto &entry : d->groups)
        result.push_back(&entry.second);
    return result;
}

std::vector<const Project *> Model::projectsOfGroup(const QString &groupId) const
{
    std::vector<const Project *> result;
    for (const auto &entry : d->projects) {
        if (entry.second.groupId == groupId)
            result.push_back(&entry.second);
    }
    return result;
}

std::vector<const Task *> Model::tasksOfProject(const QString &projectId) const
{
    std::vector<const Task *> result;
    for (const auto &entry : d->tasks) {
        if (entry.second.projectId == projectId)
            result.push_back(&entry.second);
    }
    return result;
}

std::vector<const InboxEntry *> Model::inboxEntries() const
{
    std::vector<const InboxEntry *> result;
    result.reserve(d->inbox.size());
    for (const auto &entry : d->inbox)
        result.push_back(&entry.second);
    // The map already orders by id, so a stable sort by addedAt keeps it.
    std::stable_sort(result.begin(), result.end(), [](const InboxEntry *a, const InboxEntry *b) {
        return a->item.addedAt < b->item.addedAt;
    });
    return result;
}

bool Model::taskInTrash(const QString &taskId) const
{
    const Task *t = task(taskId);
    if (!t)
        return false;
    if (t->isTrashed())
        return true;
    const Project *p = project(t->projectId);
    return p != nullptr && p->isTrashed();
}

void Model::setWorkspace(const WorkspaceInfo &workspace)
{
    if (workspace == d->workspace)
        return;
    d->workspace = workspace;
    d->setProfiles();
    emit workspaceChanged();
}

void Model::setGroup(const Group &group)
{
    if (group.id.isEmpty())
        return;
    const auto it = d->groups.find(group.id);
    if (it == d->groups.end()) {
        d->groups.emplace(group.id, group);
        emit groupAdded(group.id);
        return;
    }
    if (it->second == group)
        return;
    it->second = group;
    emit groupChanged(group.id);
}

void Model::setProject(const Project &project)
{
    if (project.id.isEmpty())
        return;
    const auto it = d->projects.find(project.id);
    if (it == d->projects.end()) {
        d->projects.emplace(project.id, project);
        emit projectAdded(project.id);
        return;
    }
    if (it->second == project)
        return;
    it->second = project;
    emit projectChanged(project.id);
}

void Model::setTask(const Task &task)
{
    if (task.id.isEmpty())
        return;
    const QString id = task.id;
    const auto it = d->tasks.find(id);
    if (it == d->tasks.end()) {
        d->indexTask(d->tasks.emplace(id, task).first->second);
        emit taskAdded(id);
        return;
    }
    if (it->second == task)
        return;
    // Replaced first, so unindexing maps a shared id to the new value.
    const Task old = std::exchange(it->second, task);
    d->unindexTask(old);
    d->indexTask(it->second);
    emit taskChanged(id);
}

void Model::setTabGroup(const QString &taskId, const TabGroup &tabGroup)
{
    const Task *stored = task(taskId);
    if (!stored || tabGroup.id.isEmpty())
        return;
    Task changed = *stored;
    const auto found = std::find_if(changed.tabGroups.begin(), changed.tabGroups.end(),
                                    [&tabGroup](const TabGroup &entry) { return entry.id == tabGroup.id; });
    if (found == changed.tabGroups.end())
        changed.tabGroups.push_back(tabGroup);
    else
        *found = tabGroup;
    setTask(changed);
}

void Model::setItem(const QString &tabGroupId, const Item &item)
{
    const Task *stored = taskOfTabGroup(tabGroupId);
    if (!stored || item.id.isEmpty())
        return;
    Task changed = *stored;
    const auto group = std::find_if(changed.tabGroups.begin(), changed.tabGroups.end(),
                                    [&tabGroupId](const TabGroup &entry) { return entry.id == tabGroupId; });
    if (group == changed.tabGroups.end())
        return;
    const auto found = std::find_if(group->items.begin(), group->items.end(),
                                    [&item](const Item &entry) { return entry.id == item.id; });
    if (found == group->items.end())
        group->items.push_back(item);
    else
        *found = item;
    setTask(changed);
}

void Model::setInboxEntry(const InboxEntry &entry)
{
    if (entry.id.isEmpty())
        return;
    const auto it = d->inbox.find(entry.id);
    if (it == d->inbox.end()) {
        d->inbox.emplace(entry.id, entry);
        emit inboxEntryAdded(entry.id);
        return;
    }
    if (it->second == entry)
        return;
    it->second = entry;
    emit inboxEntryChanged(entry.id);
}

// Each remover copies the id first, because the caller may pass the id of the
// entity it removes. Children are collected before any is removed, because a
// slot connected to a removed signal may change the model.

void Model::removeGroup(const QString &groupId)
{
    const QString id = groupId;
    if (d->groups.count(id) == 0)
        return;
    QStringList projectIds;
    for (const Project *p : projectsOfGroup(id))
        projectIds.append(p->id);
    for (const QString &projectId : projectIds)
        removeProject(projectId);
    if (d->groups.erase(id) == 0)
        return;
    emit groupRemoved(id);
}

void Model::removeProject(const QString &projectId)
{
    const QString id = projectId;
    if (d->projects.count(id) == 0)
        return;
    QStringList taskIds;
    for (const Task *t : tasksOfProject(id))
        taskIds.append(t->id);
    for (const QString &taskId : taskIds)
        removeTask(taskId);
    if (d->projects.erase(id) == 0)
        return;
    emit projectRemoved(id);
}

void Model::removeTask(const QString &taskId)
{
    const QString id = taskId;
    const auto it = d->tasks.find(id);
    if (it == d->tasks.end())
        return;
    // Erased first, so unindexing maps a shared id to another task only.
    const Task removed = std::move(it->second);
    d->tasks.erase(it);
    d->unindexTask(removed);
    emit taskRemoved(id);
}

void Model::removeInboxEntry(const QString &entryId)
{
    const QString id = entryId;
    if (d->inbox.erase(id) == 0)
        return;
    emit inboxEntryRemoved(id);
}

// T0 stubs. Task T2 implements these.
std::vector<const Project *> Model::projects() const { return {}; }
std::vector<const Task *> Model::tasks() const { return {}; }
void Model::moveTabGroup(const QString &, const QString &, int) {}
void Model::moveItem(const QString &, const QString &, int) {}
void Model::removeTabGroup(const QString &) {}
void Model::removeItem(const QString &) {}

} // namespace mirantepages
