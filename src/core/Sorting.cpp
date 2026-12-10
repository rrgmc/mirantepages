// Adapted from mirante-core src/core/Sorting.cpp.
#include "core/Sorting.h"

#include <algorithm>
#include <utility>

namespace mirantepages::sorting {

namespace {

int compareText(const QString &a, const QString &b)
{
    return QString::compare(a, b, Qt::CaseInsensitive);
}

// Removes null pointers and hidden entries, then sorts what is left.
template <typename T, typename Visible, typename Before>
std::vector<const T *> filterAndSort(std::vector<const T *> list, Visible visible, Before before)
{
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const T *entry) { return entry == nullptr || !visible(*entry); }),
               list.end());
    std::sort(list.begin(), list.end(), [&](const T *a, const T *b) { return before(*a, *b); });
    return list;
}

} // namespace

// Order, then name, then id. The last two keys make the order stable when the
// user has not ordered the entries.
bool groupBefore(const Group &a, const Group &b)
{
    if (a.order != b.order)
        return a.order < b.order;
    if (const int c = compareText(a.name, b.name); c != 0)
        return c < 0;
    return a.id < b.id;
}

bool projectBefore(const Project &a, const Project &b)
{
    if (a.order != b.order)
        return a.order < b.order;
    if (const int c = compareText(a.name, b.name); c != 0)
        return c < 0;
    return a.id < b.id;
}

// The same keys as projects, with the title.
bool taskBefore(const Task &a, const Task &b)
{
    if (a.order != b.order)
        return a.order < b.order;
    if (const int c = compareText(a.title, b.title); c != 0)
        return c < 0;
    return a.id < b.id;
}

// Without the name: which focus tab group comes first decides which one
// shows an item that two of them name, so renaming one must not change it.
bool focusGroupBefore(const FocusGroup &a, const FocusGroup &b)
{
    if (a.order != b.order)
        return a.order < b.order;
    return a.id < b.id;
}

std::vector<const Group *> sortedGroups(std::vector<const Group *> groups)
{
    return filterAndSort(std::move(groups), [](const Group &) { return true; }, groupBefore);
}

std::vector<const Project *> sortedProjects(std::vector<const Project *> projects)
{
    return filterAndSort(std::move(projects), [](const Project &p) { return !p.isTrashed(); }, projectBefore);
}

std::vector<const Task *> sortedTasks(std::vector<const Task *> tasks, bool showClosedTasks)
{
    return filterAndSort(
        std::move(tasks),
        [showClosedTasks](const Task &t) { return !t.isTrashed() && (showClosedTasks || !t.isClosed()); },
        taskBefore);
}

} // namespace mirantepages::sorting
