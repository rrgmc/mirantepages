#include "core/SamePage.h"

#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"

namespace mirantepages::samepage {

QString key(const QUrl &address)
{
    const QString scheme = address.scheme().toLower();
    if (!address.isValid() || address.host().isEmpty()
        || (scheme != QLatin1String("http") && scheme != QLatin1String("https")))
        return {};
    QUrl url = address.adjusted(QUrl::StripTrailingSlash | QUrl::NormalizePathSegments);
    if (url.path() == QLatin1String("/"))   // StripTrailingSlash keeps a lone "/"
        url.setPath(QString());
    if (url.fragment().isEmpty())
        url.setFragment(QString());
    return url.toString(QUrl::FullyEncoded);
}

namespace {

bool isPage(const Item &item, const QString &wanted)
{
    if (item.kind != QLatin1String("web"))
        return false;
    const QUrl saved(item.config.value(QStringLiteral("url")).toString(), QUrl::TolerantMode);
    return key(saved) == wanted;
}

} // namespace

QStringList savedItems(const Model &model, const QUrl &address)
{
    const QString wanted = key(address);
    if (wanted.isEmpty())
        return {};
    QStringList ids;
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                for (const TabGroup &tabGroup : task->tabGroups) {
                    for (const Item &item : tabGroup.items) {
                        if (isPage(item, wanted))
                            ids << item.id;
                    }
                }
            }
        }
    }
    return ids;
}

std::vector<Place> places(const Model &model, const QUrl &address, const GroupFilter *filter)
{
    const QString wanted = key(address);
    if (wanted.isEmpty())
        return {};
    std::vector<Place> found;
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        if (!groupfilter::showsGroup(filter, group->id))
            continue;
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                if (model.taskInTrash(task->id))
                    continue;
                for (const TabGroup &tabGroup : task->tabGroups) {
                    for (const Item &item : tabGroup.items) {
                        if (isPage(item, wanted)) {
                            found.push_back(Place{tabGroup.id, item.id, QString()});
                            break;   // the tab group is named once, by its first item
                        }
                    }
                }
            }
        }
    }
    for (const InboxEntry *entry : model.inboxEntries()) {
        if (groupfilter::showsInboxEntry(filter, *entry) && isPage(entry->item, wanted)) {
            found.push_back(Place{QString(), entry->item.id, entry->id});
            break;   // the Inbox is named once, by its first entry
        }
    }
    return found;
}

} // namespace mirantepages::samepage
