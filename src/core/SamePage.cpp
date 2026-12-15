#include "core/SamePage.h"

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
                        if (item.kind != QLatin1String("web"))
                            continue;
                        const QUrl saved(item.config.value(QStringLiteral("url")).toString(), QUrl::TolerantMode);
                        if (key(saved) == wanted)
                            ids << item.id;
                    }
                }
            }
        }
    }
    return ids;
}

} // namespace mirantepages::samepage
