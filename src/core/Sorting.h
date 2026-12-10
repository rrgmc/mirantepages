// Adapted from mirante-core src/core/Sorting.h.
#pragma once

#include "core/Entities.h"

#include <vector>

namespace mirantepages::sorting {

// Groups, projects and tasks are sorted by order, then name or title ignoring
// case, then id. Tab groups and items are not sorted. Focus tab groups are
// sorted by order, then id.
bool groupBefore(const Group &a, const Group &b);
bool projectBefore(const Project &a, const Project &b);
bool taskBefore(const Task &a, const Task &b);
bool focusGroupBefore(const FocusGroup &a, const FocusGroup &b);
std::vector<const Group *> sortedGroups(std::vector<const Group *> groups);
std::vector<const Project *> sortedProjects(std::vector<const Project *> projects);     // no trashed
std::vector<const Task *> sortedTasks(std::vector<const Task *> tasks, bool showClosedTasks); // no trashed

} // namespace mirantepages::sorting
