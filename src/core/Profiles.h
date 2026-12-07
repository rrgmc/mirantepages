// Adapted from mirante-core src/core/Profiles.h.
#pragma once

#include "core/Entities.h"

#include <QString>

namespace mirantepages {

class Model;

// Which login profile an item uses. See docs/data-model.md#profile. Pure
// functions of the model, for tests.
namespace profiles {

// The profile listed in the workspace with this id, or nullptr.
const Profile *find(const Model &model, const QString &id);
// Its name, or the id itself when the workspace does not list it.
QString name(const Model &model, const QString &id);

// The workspace's default: defaultProfile when the workspace lists it, else
// the first profile.
QString defaultProfile(const Model &model);
// What a group's tab groups use when they name no profile: the group's own
// profile when listed, else the default. An unknown group gives the default.
QString ofGroup(const Model &model, const QString &groupId);
// What a tab group's items use when they name no profile: the tab group's
// own when listed, else its group's.
QString ofTabGroup(const Model &model, const QString &tabGroupId);
// The profile an item of a tab group uses: the first of the item's own,
// its tab group's, its group's and the default that the workspace lists.
// An item that is in no tab group, such as an Inbox entry's, uses its own
// profile when listed, else the default.
QString ofItem(const Model &model, const QString &itemId);

} // namespace profiles

} // namespace mirantepages
