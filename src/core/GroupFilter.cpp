#include "core/GroupFilter.h"

#include "core/Model.h"

namespace mirantepages {

GroupFilter::GroupFilter(const Model &model, QObject *parent) : QObject(parent), m_model(model)
{
    connect(&model, &Model::groupRemoved, this, [this] { checkGroup(); });
    connect(&model, &Model::modelReset, this, [this] { checkGroup(); });
}

GroupFilter::~GroupFilter() = default;

QString GroupFilter::groupId() const { return m_groupId; }
bool GroupFilter::isAll() const { return m_groupId.isEmpty(); }

void GroupFilter::setGroupId(const QString &groupId)
{
    const QString chosen = m_model.group(groupId) ? groupId : QString();
    if (chosen == m_groupId)
        return;
    m_groupId = chosen;
    emit changed();
}

void GroupFilter::checkGroup()
{
    if (!m_groupId.isEmpty() && !m_model.group(m_groupId)) {
        m_groupId.clear();
        emit changed();
    }
}

bool GroupFilter::showsGroup(const QString &groupId) const { return isAll() || groupId == m_groupId; }

bool GroupFilter::showsProject(const QString &projectId) const
{
    if (isAll())
        return true;
    const Project *project = m_model.project(projectId);
    return project && project->groupId == m_groupId;
}

bool GroupFilter::showsTask(const QString &taskId) const
{
    if (isAll())
        return true;
    const Task *task = m_model.task(taskId);
    return task && showsProject(task->projectId);
}

bool GroupFilter::showsTabGroup(const QString &tabGroupId) const
{
    if (isAll())
        return true;
    const Task *task = m_model.taskOfTabGroup(tabGroupId);
    return task && showsProject(task->projectId);
}

bool GroupFilter::showsItem(const QString &itemId) const
{
    if (isAll())
        return true;
    if (const TabGroup *tabGroup = m_model.tabGroupOfItem(itemId))
        return showsTabGroup(tabGroup->id);
    for (const InboxEntry *entry : m_model.inboxEntries()) {
        if (entry->item.id == itemId)
            return showsInboxEntry(*entry);
    }
    return false;
}

bool GroupFilter::showsInboxEntry(const InboxEntry &entry) const { return isAll() || entry.group == m_groupId; }

bool GroupFilter::showsFocusGroup(const FocusGroup &focusGroup) const
{
    return isAll() || focusGroup.group == m_groupId;
}

std::vector<const Group *> GroupFilter::groups() const
{
    std::vector<const Group *> result;
    for (const Group *group : m_model.groups()) {
        if (showsGroup(group->id))
            result.push_back(group);
    }
    return result;
}

std::vector<const InboxEntry *> GroupFilter::inboxEntries() const
{
    std::vector<const InboxEntry *> result;
    for (const InboxEntry *entry : m_model.inboxEntries()) {
        if (showsInboxEntry(*entry))
            result.push_back(entry);
    }
    return result;
}

std::vector<const FocusGroup *> GroupFilter::focusGroups() const
{
    std::vector<const FocusGroup *> result;
    for (const FocusGroup *focusGroup : m_model.focusGroups()) {
        if (showsFocusGroup(*focusGroup))
            result.push_back(focusGroup);
    }
    return result;
}

namespace groupfilter {

bool showsGroup(const GroupFilter *filter, const QString &groupId) { return !filter || filter->showsGroup(groupId); }
bool showsTask(const GroupFilter *filter, const QString &taskId) { return !filter || filter->showsTask(taskId); }
bool showsTabGroup(const GroupFilter *filter, const QString &tabGroupId)
{
    return !filter || filter->showsTabGroup(tabGroupId);
}
bool showsItem(const GroupFilter *filter, const QString &itemId) { return !filter || filter->showsItem(itemId); }
bool showsInboxEntry(const GroupFilter *filter, const InboxEntry &entry)
{
    return !filter || filter->showsInboxEntry(entry);
}
bool showsFocusGroup(const GroupFilter *filter, const FocusGroup &focusGroup)
{
    return !filter || filter->showsFocusGroup(focusGroup);
}
QString groupOfNew(const GroupFilter *filter) { return filter ? filter->groupId() : QString(); }

} // namespace groupfilter

} // namespace mirantepages
