#include "ui/Recent.h"

#include "core/Edits.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"

#include <QCoreApplication>
#include <QSet>

#include <algorithm>
#include <optional>

namespace mirantepages {

namespace recent {

namespace {

// The entry of an item of a tab group, or nothing when the item, its tab
// group, task, project or group cannot be found, or the task or its project
// is in the trash.
std::optional<Entry> entryOf(const Model &model, const KindRegistry &kinds, const Item &item)
{
    const TabGroup *tabGroup = model.tabGroupOfItem(item.id);
    const Task *task = tabGroup ? model.taskOfTabGroup(tabGroup->id) : nullptr;
    const Project *project = task ? model.project(task->projectId) : nullptr;
    const Group *group = project ? model.group(project->groupId) : nullptr;
    if (!group || model.taskInTrash(task->id))
        return std::nullopt;
    const QString separator = QCoreApplication::translate("Recent", " › ");
    const ItemKind *kind = kinds.find(item.kind);
    Entry entry;
    entry.itemId = item.id;
    entry.tabGroupId = tabGroup->id;
    entry.title = displaynames::itemTitle(item, kind);
    entry.address = kind ? kind->address(item.config) : QString();
    entry.where = QStringList{group->name, project->name, task->title, displaynames::tabGroupName(*tabGroup)}
                      .join(separator);
    entry.closed = task->isClosed();
    return entry;
}

} // namespace

std::vector<Entry> changed(const Model &model, const KindRegistry &kinds, const GroupFilter *filter)
{
    // Every item with its time, newest first; the times are ISO 8601 UTC
    // strings of one form, so they sort as text.
    std::vector<std::pair<QString, const Item *>> all;
    QSet<QString> seen;
    for (const Task *task : model.tasks()) {
        if (model.taskInTrash(task->id) || !groupfilter::showsTask(filter, task->id))
            continue;
        for (const TabGroup &tabGroup : task->tabGroups) {
            for (const Item &item : tabGroup.items) {
                // A duplicate id held by two tasks during a reload counts once.
                if (!seen.contains(item.id)) {
                    seen.insert(item.id);
                    all.emplace_back(edits::lastChanged(item), &item);
                }
            }
        }
    }
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) {
        return a.first != b.first ? a.first > b.first : a.second->id < b.second->id;
    });
    std::vector<Entry> list;
    for (const auto &[time, item] : all) {
        if (int(list.size()) >= maxChanged)
            break;
        if (std::optional<Entry> entry = entryOf(model, kinds, *item)) {
            entry->when = QDateTime::fromString(time, Qt::ISODate).toUTC();
            list.push_back(std::move(*entry));
        }
    }
    return list;
}

std::vector<Entry> opened(const Model &model, const KindRegistry &kinds, const std::vector<OpenedItem> &list,
                          const GroupFilter *filter)
{
    std::vector<Entry> entries;
    for (const OpenedItem &opened : list) {
        const Item *item = model.item(opened.itemId);
        if (!item || !groupfilter::showsItem(filter, item->id))
            continue;
        if (std::optional<Entry> entry = entryOf(model, kinds, *item)) {
            entry->when = opened.openedAt;
            entries.push_back(std::move(*entry));
        }
    }
    return entries;
}

} // namespace recent

RecentlyOpened::RecentlyOpened(DeviceSettings &settings, QObject *parent) : QObject(parent), m_settings(settings) {}

void RecentlyOpened::setWorkspace(const QString &workspaceDir)
{
    if (workspaceDir == m_workspace)
        return;
    m_workspace = workspaceDir;
    emit changed();
}

std::vector<OpenedItem> RecentlyOpened::items() const { return m_settings.openedItems(m_workspace); }

void RecentlyOpened::record(const QString &itemId)
{
    if (m_workspace.isEmpty() || itemId.isEmpty())
        return;
    m_settings.addOpenedItem(m_workspace, itemId, QDateTime::currentDateTimeUtc());
    emit changed();
}

void RecentlyOpened::remove(const QStringList &itemIds)
{
    if (m_workspace.isEmpty() || itemIds.isEmpty())
        return;
    m_settings.removeOpenedItems(m_workspace, itemIds);
    emit changed();
}

} // namespace mirantepages
