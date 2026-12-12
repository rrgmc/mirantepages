#include "ui/Favorites.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"

#include <QCoreApplication>
#include <QStringList>

namespace mirantepages::favorites {

namespace {

// Calls visit(group, project, task, tabGroup, item) for every favorite item,
// in the sidebar's order, skipping what is in the trash.
template <typename Visit>
void forEachFavorite(const Model &model, const GroupFilter *filter, Visit visit)
{
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        if (!groupfilter::showsGroup(filter, group->id))
            continue;
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                for (const TabGroup &tabGroup : task->tabGroups) {
                    for (const Item &item : tabGroup.items) {
                        if (item.favorite)
                            visit(*group, *project, *task, tabGroup, item);
                    }
                }
            }
        }
    }
}

} // namespace

std::vector<Entry> entries(const Model &model, const KindRegistry &kinds, const GroupFilter *filter)
{
    const QString separator = QCoreApplication::translate("Favorites", " › ");
    std::vector<Entry> list;
    forEachFavorite(model, filter, [&](const Group &group, const Project &project, const Task &task,
                               const TabGroup &tabGroup, const Item &item) {
        const ItemKind *kind = kinds.find(item.kind);
        Entry entry;
        entry.itemId = item.id;
        entry.tabGroupId = tabGroup.id;
        entry.title = displaynames::itemTitle(item, kind);
        entry.address = kind ? kind->address(item.config) : QString();
        entry.where = QStringList{group.name, project.name, task.title, displaynames::tabGroupName(tabGroup)}
                          .join(separator);
        entry.closed = task.isClosed();
        list.push_back(std::move(entry));
    });
    return list;
}

int count(const Model &model, const GroupFilter *filter)
{
    int n = 0;
    forEachFavorite(model, filter, [&n](const Group &, const Project &, const Task &, const TabGroup &, const Item &) { ++n; });
    return n;
}

} // namespace mirantepages::favorites
