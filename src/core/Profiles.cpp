// Adapted from mirante-core src/core/Profiles.cpp.
#include "core/Profiles.h"

#include "core/Model.h"

namespace mirantepages::profiles {

namespace {

bool listed(const Model &model, const QString &id)
{
    return !id.isEmpty() && find(model, id);
}

const Group *groupOfTabGroup(const Model &model, const QString &tabGroupId)
{
    const Task *task = model.taskOfTabGroup(tabGroupId);
    const Project *project = task ? model.project(task->projectId) : nullptr;
    return project ? model.group(project->groupId) : nullptr;
}

// The item of an Inbox entry, by the item's id.
const Item *inboxItem(const Model &model, const QString &itemId)
{
    for (const InboxEntry *entry : model.inboxEntries()) {
        if (entry->item.id == itemId)
            return &entry->item;
    }
    return nullptr;
}

} // namespace

const Profile *find(const Model &model, const QString &id)
{
    for (const Profile &profile : model.profiles()) {
        if (profile.id == id)
            return &profile;
    }
    return nullptr;
}

QString name(const Model &model, const QString &id)
{
    const Profile *profile = find(model, id);
    return profile ? profile->name : id;
}

QString defaultProfile(const Model &model)
{
    const QString &id = model.workspace().defaultProfile;
    if (listed(model, id))
        return id;
    // The model always lists at least one profile.
    return model.profiles().front().id;
}

QString ofGroup(const Model &model, const QString &groupId)
{
    const Group *group = model.group(groupId);
    if (group && listed(model, group->profile))
        return group->profile;
    return defaultProfile(model);
}

QString ofTabGroup(const Model &model, const QString &tabGroupId)
{
    const TabGroup *tabGroup = model.tabGroup(tabGroupId);
    if (tabGroup && listed(model, tabGroup->profile))
        return tabGroup->profile;
    const Group *group = groupOfTabGroup(model, tabGroupId);
    return group ? ofGroup(model, group->id) : defaultProfile(model);
}

QString ofItem(const Model &model, const QString &itemId)
{
    if (const Item *item = model.item(itemId)) {
        if (listed(model, item->profile))
            return item->profile;
        const TabGroup *tabGroup = model.tabGroupOfItem(itemId);
        return ofTabGroup(model, tabGroup->id);
    }
    const Item *item = inboxItem(model, itemId);
    if (item && listed(model, item->profile))
        return item->profile;
    return defaultProfile(model);
}

} // namespace mirantepages::profiles
