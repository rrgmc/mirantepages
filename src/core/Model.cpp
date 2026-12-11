// Adapted from mirante-core src/core/Model.cpp.
#include "core/Model.h"

#include "core/Edits.h"
#include "core/Sorting.h"

#include <QHash>
#include <QSet>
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

// The ids of the tab groups and items of task.
QSet<QString> idsOf(const Task &task)
{
    QSet<QString> ids;
    for (const TabGroup &tabGroup : task.tabGroups) {
        ids.insert(tabGroup.id);
        for (const Item &item : tabGroup.items)
            ids.insert(item.id);
    }
    return ids;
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
    bool stampChanges = true;            // setStampChanges()
    std::function<QString()> clock;      // setClock(); empty for edits::nowUtc()
    std::map<QString, InboxEntry> inbox;
    std::map<QString, FocusGroup> focusGroups;
    QHash<QString, QString> taskIdOfTabGroup;   // tab group id to the id of the task that holds it
    QHash<QString, QString> taskIdOfItem;       // item id to the id of the task that holds it
    QHash<QString, QString> entryIdOfItem;      // item id to the id of the Inbox entry that holds it
    // Item id to the ids of the focus tab groups that name it, by order.
    QHash<QString, QStringList> focusGroupIdsOfItem;

    void setProfiles()
    {
        profiles = workspace.profiles.empty() ? defaultProfiles() : workspace.profiles;
    }

    // The Inbox entry with the item, the first by id, or nullptr.
    const InboxEntry *findEntryOfItem(const QString &itemId) const
    {
        for (const auto &[id, entry] : inbox) {
            if (entry.item.id == itemId)
                return &entry;
        }
        return nullptr;
    }

    // Maps the item of entry to it. When another entry holds the same item,
    // the first holder keeps it, unless takeOver is true.
    void indexEntry(const InboxEntry &entry, bool takeOver)
    {
        if (takeOver || !entryIdOfItem.contains(entry.item.id))
            entryIdOfItem.insert(entry.item.id, entry.id);
    }

    // Removes the item of old, a value of the entry entryId that is gone or
    // replaced, from the index, unless it is keep. An id still mapped to the
    // entry is mapped to another entry in inbox that holds it, or dropped.
    void unindexEntry(const QString &entryId, const InboxEntry &old, const QString &keep = {})
    {
        const auto it = entryIdOfItem.find(old.item.id);
        if (old.item.id == keep || it == entryIdOfItem.end() || it.value() != entryId)
            return;
        entryIdOfItem.erase(it);
        if (const InboxEntry *other = findEntryOfItem(old.item.id))
            entryIdOfItem.insert(old.item.id, other->id);
    }

    // Rebuilds focusGroupIdsOfItem from focusGroups.
    void indexFocusGroups()
    {
        focusGroupIdsOfItem.clear();
        std::vector<const FocusGroup *> sorted;
        sorted.reserve(focusGroups.size());
        for (const auto &entry : focusGroups)
            sorted.push_back(&entry.second);
        std::sort(sorted.begin(), sorted.end(),
                  [](const FocusGroup *a, const FocusGroup *b) { return sorting::focusGroupBefore(*a, *b); });
        for (const FocusGroup *group : sorted) {
            for (const QString &itemId : group->items) {
                QStringList &ids = focusGroupIdsOfItem[itemId];
                if (!ids.contains(group->id))
                    ids.append(group->id);
            }
        }
    }

    // Maps each tab group and item of task to the task. When another task
    // holds the same id, the first holder keeps it, unless takeOver is true:
    // then the task given last takes it.
    void indexTask(const Task &task, bool takeOver)
    {
        for (const TabGroup &tabGroup : task.tabGroups) {
            if (takeOver || !taskIdOfTabGroup.contains(tabGroup.id))
                taskIdOfTabGroup.insert(tabGroup.id, task.id);
            for (const Item &item : tabGroup.items) {
                if (takeOver || !taskIdOfItem.contains(item.id))
                    taskIdOfItem.insert(item.id, task.id);
            }
        }
    }

    // Removes the tab groups and items of old, a value of the task taskId
    // that is gone or replaced, from the indexes, except the ids in keep. An
    // id still mapped to taskId is mapped to another task in tasks that holds
    // it, the first by id, or dropped.
    void unindexTask(const QString &taskId, const Task &old, const QSet<QString> &keep = {})
    {
        for (const TabGroup &tabGroup : old.tabGroups) {
            const auto it = taskIdOfTabGroup.find(tabGroup.id);
            if (!keep.contains(tabGroup.id) && it != taskIdOfTabGroup.end() && it.value() == taskId) {
                taskIdOfTabGroup.erase(it);
                for (const auto &[otherId, other] : tasks) {
                    if (otherId != taskId && findTabGroup(other, tabGroup.id)) {
                        taskIdOfTabGroup.insert(tabGroup.id, otherId);
                        break;
                    }
                }
            }
            for (const Item &item : tabGroup.items) {
                const auto itemIt = taskIdOfItem.find(item.id);
                if (keep.contains(item.id) || itemIt == taskIdOfItem.end() || itemIt.value() != taskId)
                    continue;
                taskIdOfItem.erase(itemIt);
                for (const auto &[otherId, other] : tasks) {
                    if (otherId != taskId && findTabGroupOfItem(other, item.id)) {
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
    fresh->stampChanges = d->stampChanges;
    fresh->clock = d->clock;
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
    for (FocusGroup &group : data.focusGroups) {
        const QString id = group.id;
        fresh->focusGroups.try_emplace(id, std::move(group));
    }
    for (const auto &entry : fresh->tasks)
        fresh->indexTask(entry.second, false);
    for (const auto &entry : fresh->inbox)
        fresh->indexEntry(entry.second, false);
    fresh->indexFocusGroups();
    d = std::move(fresh);
    emit modelReset();
}

const WorkspaceInfo &Model::workspace() const { return d->workspace; }

const std::vector<Profile> &Model::profiles() const { return d->profiles; }

const Group *Model::group(const QString &id) const { return find(d->groups, id); }
const Project *Model::project(const QString &id) const { return find(d->projects, id); }
const Task *Model::task(const QString &id) const { return find(d->tasks, id); }
const InboxEntry *Model::inboxEntry(const QString &id) const { return find(d->inbox, id); }
const FocusGroup *Model::focusGroup(const QString &id) const { return find(d->focusGroups, id); }

const Item *Model::anyItem(const QString &id) const
{
    if (const Item *found = item(id))
        return found;
    const auto it = d->entryIdOfItem.constFind(id);
    if (it == d->entryIdOfItem.constEnd())
        return nullptr;
    const InboxEntry *entry = inboxEntry(it.value());
    return entry ? &entry->item : nullptr;
}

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

std::vector<const FocusGroup *> Model::focusGroups() const
{
    std::vector<const FocusGroup *> result;
    result.reserve(d->focusGroups.size());
    for (const auto &entry : d->focusGroups)
        result.push_back(&entry.second);
    std::sort(result.begin(), result.end(),
              [](const FocusGroup *a, const FocusGroup *b) { return sorting::focusGroupBefore(*a, *b); });
    return result;
}

// The first focus tab group in order that names the item wins, whether or
// not the item shows: a hidden item hides every reference to it.
const FocusGroup *Model::focusGroupOfItem(const QString &itemId) const
{
    const auto it = d->focusGroupIdsOfItem.constFind(itemId);
    if (it == d->focusGroupIdsOfItem.constEnd() || it.value().isEmpty() || !anyItem(itemId))
        return nullptr;
    const auto taskIt = d->taskIdOfItem.constFind(itemId);
    if (taskIt != d->taskIdOfItem.constEnd() && taskInTrash(taskIt.value()))
        return nullptr;
    return focusGroup(it.value().constFirst());
}

std::vector<const Item *> Model::focusItems(const QString &focusGroupId) const
{
    std::vector<const Item *> result;
    const FocusGroup *group = focusGroup(focusGroupId);
    if (!group)
        return result;
    QSet<QString> seen;
    for (const QString &itemId : group->items) {
        if (seen.contains(itemId) || focusGroupOfItem(itemId) != group)
            continue;
        seen.insert(itemId);
        result.push_back(anyItem(itemId));
    }
    return result;
}

std::vector<const FocusGroup *> Model::focusGroupsNaming(const QString &itemId) const
{
    std::vector<const FocusGroup *> result;
    for (const QString &id : d->focusGroupIdsOfItem.value(itemId)) {
        if (const FocusGroup *group = focusGroup(id))
            result.push_back(group);
    }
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

void Model::setStampChanges(bool on) { d->stampChanges = on; }

bool Model::stampsChanges() const { return d->stampChanges; }

void Model::setClock(std::function<QString()> clock) { d->clock = std::move(clock); }

// Sets changedAt on the items of a task about to be set, by comparing each
// with the item of the same id that the model holds now.
Task Model::stamped(Task task) const
{
    if (!d->stampChanges)
        return task;
    // The items the task holds now, with their tab groups. An item it holds
    // is compared with that copy, even while another task holds the same id
    // during a reload; only an item new to the task is looked up elsewhere.
    QHash<QString, std::pair<const Item *, QString>> held;
    if (const auto it = d->tasks.find(task.id); it != d->tasks.end()) {
        for (const TabGroup &tabGroup : it->second.tabGroups) {
            for (const Item &item : tabGroup.items)
                held.insert(item.id, {&item, tabGroup.id});
        }
    }
    QString now;
    for (TabGroup &tabGroup : task.tabGroups) {
        for (Item &item : tabGroup.items) {
            const Item *before = nullptr;
            QString beforeGroupId;
            if (const auto found = held.constFind(item.id); found != held.constEnd()) {
                before = found->first;
                beforeGroupId = found->second;
            } else if ((before = anyItem(item.id))) {
                const TabGroup *beforeGroup = tabGroupOfItem(item.id);
                beforeGroupId = beforeGroup ? beforeGroup->id : QString();
            }
            if (!before)
                continue;
            const bool arrived = beforeGroupId.isEmpty() || beforeGroupId != tabGroup.id;
            if (!arrived && !edits::changesContent(*before, item)) {
                // A caller cannot change the time, even with an older copy.
                item.changedAt = before->changedAt;
                continue;
            }
            if (now.isEmpty())
                now = d->clock ? d->clock() : edits::nowUtc();
            item.changedAt = now;
        }
    }
    return task;
}

void Model::setTask(const Task &given)
{
    if (given.id.isEmpty())
        return;
    const Task task = stamped(given);
    const QString id = task.id;
    const auto it = d->tasks.find(id);
    if (it == d->tasks.end()) {
        d->indexTask(d->tasks.emplace(id, task).first->second, true);
        emit taskAdded(id);
        return;
    }
    if (it->second == task)
        return;
    // The task set last takes every id it holds. An id it no longer holds
    // goes back to another holder, if any.
    const Task old = std::exchange(it->second, task);
    d->unindexTask(id, old, idsOf(it->second));
    d->indexTask(it->second, true);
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
        d->indexEntry(d->inbox.emplace(entry.id, entry).first->second, true);
        emit inboxEntryAdded(entry.id);
        return;
    }
    if (it->second == entry)
        return;
    const InboxEntry old = std::exchange(it->second, entry);
    d->unindexEntry(entry.id, old, entry.item.id);
    d->indexEntry(it->second, true);
    emit inboxEntryChanged(entry.id);
}

void Model::setFocusGroup(const FocusGroup &group)
{
    if (group.id.isEmpty())
        return;
    const QString id = group.id;
    const auto it = d->focusGroups.find(id);
    if (it == d->focusGroups.end()) {
        d->focusGroups.emplace(id, group);
        d->indexFocusGroups();
        emit focusGroupAdded(id);
        return;
    }
    if (it->second == group)
        return;
    it->second = group;
    d->indexFocusGroups();
    emit focusGroupChanged(id);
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
    d->unindexTask(id, removed);
    emit taskRemoved(id);
}

void Model::removeInboxEntry(const QString &entryId)
{
    const QString id = entryId;
    const auto it = d->inbox.find(id);
    if (it == d->inbox.end())
        return;
    // Erased first, so unindexing maps a shared item to another entry only.
    const InboxEntry removed = std::move(it->second);
    d->inbox.erase(it);
    d->unindexEntry(id, removed);
    emit inboxEntryRemoved(id);
}

void Model::removeFocusGroup(const QString &focusGroupId)
{
    const QString id = focusGroupId;
    if (d->focusGroups.erase(id) == 0)
        return;
    d->indexFocusGroups();
    emit focusGroupRemoved(id);
}

std::vector<const Project *> Model::projects() const
{
    std::vector<const Project *> result;
    result.reserve(d->projects.size());
    for (const auto &entry : d->projects)
        result.push_back(&entry.second);
    return result;
}

std::vector<const Task *> Model::tasks() const
{
    std::vector<const Task *> result;
    result.reserve(d->tasks.size());
    for (const auto &entry : d->tasks)
        result.push_back(&entry.second);
    return result;
}

// The destination is written first, then the source is looked up again, since
// a slot connected to taskChanged may have changed it.
void Model::moveTabGroup(const QString &tabGroupId, const QString &toTaskId, int index)
{
    const QString id = tabGroupId;
    const QString toId = toTaskId;
    const Task *from = taskOfTabGroup(id);
    const Task *to = task(toId);
    if (!from || !to)
        return;
    const QString fromId = from->id;
    const TabGroup moved = *findTabGroup(*from, id);
    setTask(edits::insertTabGroup(*to, moved, index));
    if (fromId == toId)
        return;
    if (const Task *source = task(fromId))
        setTask(edits::removeTabGroup(*source, id));
}

void Model::moveItem(const QString &itemId, const QString &toTabGroupId, int index)
{
    const QString id = itemId;
    const QString toGroupId = toTabGroupId;
    const auto fromIt = d->taskIdOfItem.constFind(id);
    if (fromIt == d->taskIdOfItem.constEnd())
        return;
    const QString fromId = fromIt.value();
    const Item *stored = item(id);
    const Task *to = taskOfTabGroup(toGroupId);
    if (!stored || !to)
        return;
    const Item moved = *stored;
    const QString toId = to->id;
    setTask(edits::insertItem(*to, toGroupId, moved, index));
    if (fromId == toId)
        return;
    if (const Task *source = task(fromId))
        setTask(edits::removeItem(*source, id));
}

void Model::removeTabGroup(const QString &tabGroupId)
{
    const QString id = tabGroupId;
    if (const Task *t = taskOfTabGroup(id))
        setTask(edits::removeTabGroup(*t, id));
}

void Model::removeItem(const QString &itemId)
{
    const QString id = itemId;
    const auto it = d->taskIdOfItem.constFind(id);
    if (it == d->taskIdOfItem.constEnd())
        return;
    if (const Task *t = task(it.value()))
        setTask(edits::removeItem(*t, id));
}

} // namespace mirantepages
