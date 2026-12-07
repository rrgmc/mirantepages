// Stub from task T0. Task T3 implements it.
#include "core/Sorting.h"

namespace mirantepages::sorting {

bool groupBefore(const Group &, const Group &) { return false; }
bool projectBefore(const Project &, const Project &) { return false; }
bool taskBefore(const Task &, const Task &) { return false; }
std::vector<const Group *> sortedGroups(std::vector<const Group *> groups) { return groups; }
std::vector<const Project *> sortedProjects(std::vector<const Project *> projects) { return projects; }
std::vector<const Task *> sortedTasks(std::vector<const Task *> tasks, bool) { return tasks; }

} // namespace mirantepages::sorting
