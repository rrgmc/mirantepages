// Adapted from mirante-core src/core/Edits.cpp.
#include "core/Edits.h"

#include "core/Sorting.h"

#include <QDateTime>
#include <QUuid>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace mirantepages::edits {

namespace {

// Moves the entry with id to index among the others, sorted by before, and
// renumbers order from 0.
//
// Which entries come back: every other entry whose order changed, and the
// moved one always, whether or not its order changed. The function cannot
// tell whether the caller changed the moved one's parent, so it returns it
// for the caller to store; a setter given an unchanged entity does nothing.
// They come back in their new order. An unknown id returns nothing.
template <typename T, typename Before>
std::vector<T> move(std::vector<T> entries, const QString &id, int index, Before before)
{
    const auto moved = std::find_if(entries.begin(), entries.end(), [&id](const T &e) { return e.id == id; });
    if (moved == entries.end())
        return {};

    std::vector<T *> list;
    list.reserve(entries.size());
    for (T &entry : entries) {
        if (&entry != &*moved)
            list.push_back(&entry);
    }
    std::sort(list.begin(), list.end(), [&before](const T *a, const T *b) { return before(*a, *b); });
    index = std::clamp(index, 0, static_cast<int>(list.size()));
    list.insert(list.begin() + index, &*moved);

    std::vector<T> changed;
    for (std::size_t i = 0; i < list.size(); ++i) {
        T *entry = list[i];
        const int order = static_cast<int>(i);
        if (entry == &*moved || entry->order != order) {
            entry->order = order;
            changed.push_back(*entry);
        }
    }
    return changed;
}

// The position to insert at in a list of size entries: index clamped, and -1
// (or any negative index) for the end.
std::size_t insertPosition(int index, std::size_t size)
{
    if (index < 0 || static_cast<std::size_t>(index) > size)
        return size;
    return static_cast<std::size_t>(index);
}

// Removes the first item with itemId from the tab groups of task. Returns
// whether one was removed.
bool takeItem(Task &task, const QString &itemId)
{
    for (TabGroup &tabGroup : task.tabGroups) {
        const auto it = std::find_if(tabGroup.items.begin(), tabGroup.items.end(),
                                     [&itemId](const Item &item) { return item.id == itemId; });
        if (it != tabGroup.items.end()) {
            tabGroup.items.erase(it);
            return true;
        }
    }
    return false;
}

// Sets the references of group. A list that changes replaces a stored array
// kept in extra.
FocusGroup withFocusItems(FocusGroup group, const QStringList &items)
{
    if (items == group.items)
        return group;
    group.items = items;
    group.extra.remove(QStringLiteral("items"));
    return group;
}

} // namespace

QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QString nowUtc()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    // Without milliseconds, so the text has seconds precision.
    return now.addMSecs(-now.time().msec()).toString(Qt::ISODate);
}

Group newGroup(const QString &name)
{
    Group group;
    group.id = newId();
    group.name = name;
    return group;
}

Project newProject(const QString &groupId, const QString &name)
{
    Project project;
    project.id = newId();
    project.groupId = groupId;
    project.name = name;
    return project;
}

Task newTask(const QString &projectId, const QString &title)
{
    Task task;
    task.id = newId();
    task.projectId = projectId;
    task.title = title;
    task.state = TaskState::Active;
    return task;
}

TabGroup newTabGroup(const QString &name, const QString &colour)
{
    TabGroup tabGroup;
    tabGroup.id = newId();
    tabGroup.name = name;
    tabGroup.colour = colour;
    return tabGroup;
}

Item newItem(const QString &kind, const QString &title, const QJsonObject &config)
{
    Item item;
    item.id = newId();
    item.kind = kind;
    item.title = title;
    item.config = config;
    item.addedAt = nowUtc();
    return item;
}

bool changesContent(const Item &before, const Item &after)
{
    if (before.kind != after.kind || before.profile != after.profile || before.icon != after.icon
        || before.titlePrefix != after.titlePrefix)
        return true;
    if (before.title != after.title && !after.titleFromPage)
        return true;
    QJsonObject a = before.config;
    QJsonObject b = after.config;
    a.remove(QStringLiteral("zoom"));
    b.remove(QStringLiteral("zoom"));
    return a != b;
}

QString lastChanged(const Item &item) { return item.changedAt.isEmpty() ? item.addedAt : item.changedAt; }

FocusGroup newFocusGroup(const QString &name, const QString &colour)
{
    FocusGroup group;
    group.id = newId();
    group.name = name;
    group.colour = colour;
    return group;
}

int nextOrder(const std::vector<int> &orders)
{
    if (orders.empty())
        return 0;
    return *std::max_element(orders.begin(), orders.end()) + 1;
}

std::vector<Group> moveGroup(std::vector<Group> groups, const QString &id, int index)
{
    return move(std::move(groups), id, index, sorting::groupBefore);
}

std::vector<Project> moveProject(std::vector<Project> siblings, const QString &id, int index)
{
    return move(std::move(siblings), id, index, sorting::projectBefore);
}

std::vector<Task> moveTask(std::vector<Task> siblings, const QString &id, int index)
{
    return move(std::move(siblings), id, index, sorting::taskBefore);
}

std::vector<FocusGroup> moveFocusGroup(std::vector<FocusGroup> all, const QString &id, int index)
{
    return move(std::move(all), id, index, sorting::focusGroupBefore);
}

// A tab group whose id the task already holds is moved: the first one with
// the id is taken out, then the new value goes in at index.
Task insertTabGroup(Task task, const TabGroup &tabGroup, int index)
{
    task = removeTabGroup(std::move(task), tabGroup.id);
    const std::size_t position = insertPosition(index, task.tabGroups.size());
    task.tabGroups.insert(task.tabGroups.begin() + static_cast<std::ptrdiff_t>(position), tabGroup);
    return task;
}

// Removes the first tab group with the id, the one that lookups by id find.
Task removeTabGroup(Task task, const QString &tabGroupId)
{
    const auto it = std::find_if(task.tabGroups.begin(), task.tabGroups.end(),
                                 [&tabGroupId](const TabGroup &tabGroup) { return tabGroup.id == tabGroupId; });
    if (it != task.tabGroups.end())
        task.tabGroups.erase(it);
    return task;
}

// An item whose id the task already holds, in any of its tab groups, is
// moved: the first one with the id is taken out, then the new value goes in
// at index. index counts the destination's items after that.
Task insertItem(Task task, const QString &tabGroupId, const Item &item, int index)
{
    const auto has = [&tabGroupId](const TabGroup &tabGroup) { return tabGroup.id == tabGroupId; };
    if (std::none_of(task.tabGroups.begin(), task.tabGroups.end(), has))
        return task;
    takeItem(task, item.id);
    TabGroup &destination = *std::find_if(task.tabGroups.begin(), task.tabGroups.end(), has);
    const std::size_t position = insertPosition(index, destination.items.size());
    destination.items.insert(destination.items.begin() + static_cast<std::ptrdiff_t>(position), item);
    return task;
}

// Removes the first item with the id, the one that lookups by id find.
Task removeItem(Task task, const QString &itemId)
{
    takeItem(task, itemId);
    return task;
}

FocusGroup insertFocusItems(FocusGroup group, const QStringList &itemIds, const QString &beforeId)
{
    QStringList moving;
    for (const QString &id : itemIds) {
        if (!id.isEmpty() && !moving.contains(id))
            moving.append(id);
    }
    if (moving.isEmpty())
        return group;

    // The place: before beforeId, or before the first id after it that
    // stays, or at the end.
    QString anchor;
    const qsizetype before = beforeId.isEmpty() ? -1 : group.items.indexOf(beforeId);
    if (before >= 0) {
        for (qsizetype i = before; i < group.items.size(); ++i) {
            if (!moving.contains(group.items.at(i))) {
                anchor = group.items.at(i);
                break;
            }
        }
    }

    QStringList items;
    for (const QString &id : std::as_const(group.items)) {
        if (!moving.contains(id))
            items.append(id);
    }
    const qsizetype position = anchor.isEmpty() ? items.size() : items.indexOf(anchor);
    for (qsizetype i = 0; i < moving.size(); ++i)
        items.insert(position + i, moving.at(i));
    return withFocusItems(std::move(group), items);
}

FocusGroup removeFocusItems(FocusGroup group, const QStringList &itemIds)
{
    QStringList items = group.items;
    for (const QString &id : itemIds)
        items.removeAll(id);
    return withFocusItems(std::move(group), items);
}

QString suggestedName(const std::vector<const InboxEntry *> &entries)
{
    QString name;
    for (const InboxEntry *entry : entries) {
        if (entry == nullptr || entry->suggestedName.isEmpty())
            return {};
        if (name.isEmpty())
            name = entry->suggestedName;
        else if (entry->suggestedName != name)
            return {};
    }
    return name;
}

} // namespace mirantepages::edits
