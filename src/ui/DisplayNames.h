#pragma once

#include <QString>

namespace mirantepages {

class ItemKind;
struct Item;
struct TabGroup;
struct WorkspaceInfo;

// The names the user sees for entities, with a fallback for an empty name,
// so every view shows the same text.
namespace displaynames {

// The name, else "Untitled tab group".
QString tabGroupName(const TabGroup &tabGroup);
// The title, else the kind's address, else the kind's name, else "Untitled",
// after the item's title prefix and a space when it has one (decision 0103).
// kind may be nullptr, for a kind this build does not know.
QString itemTitle(const Item &item, const ItemKind *kind);
// The name, else "Untitled workspace".
QString workspaceName(const WorkspaceInfo &workspace);

} // namespace displaynames

} // namespace mirantepages
