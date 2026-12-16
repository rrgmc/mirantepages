#include "core/Duplicates.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/SamePage.h"
#include "core/Sorting.h"

#include <QHash>
#include <QUrl>

namespace mirantepages::duplicates {

namespace {

// The key of a web item's saved address; empty for any other item.
QString keyOf(const Item &item)
{
    if (item.kind != QLatin1String("web"))
        return {};
    return samepage::key(QUrl(item.config.value(QStringLiteral("url")).toString(), QUrl::TolerantMode));
}

} // namespace

std::vector<Set> find(const Model &model, const GroupFilter *filter)
{
    // Every copy by its key, the keys in the order first seen.
    std::vector<Set> all;
    QHash<QString, std::size_t> indexOf;
    const auto add = [&](const QString &key, Copy copy) {
        if (key.isEmpty())
            return;
        const auto it = indexOf.constFind(key);
        if (it == indexOf.constEnd()) {
            indexOf.insert(key, all.size());
            all.push_back(Set{key, {std::move(copy)}});
        } else {
            all[*it].copies.push_back(std::move(copy));
        }
    };

    for (const Group *group : sorting::sortedGroups(model.groups())) {
        if (!groupfilter::showsGroup(filter, group->id))
            continue;
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                for (const TabGroup &tabGroup : task->tabGroups) {
                    for (const Item &item : tabGroup.items)
                        add(keyOf(item), Copy{item.id, tabGroup.id, {}});
                }
            }
        }
    }
    for (const InboxEntry *entry : model.inboxEntries()) {
        if (groupfilter::showsInboxEntry(filter, *entry))
            add(keyOf(entry->item), Copy{entry->item.id, {}, entry->id});
    }

    std::vector<Set> sets;
    for (Set &set : all) {
        if (set.copies.size() > 1)
            sets.push_back(std::move(set));
    }
    return sets;
}

} // namespace mirantepages::duplicates
