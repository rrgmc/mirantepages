// Stub from task T0. Task T2 implements it.
#include "core/Entities.h"

namespace mirantepages {

std::optional<Profile> Profile::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject Profile::toJson() const { return {}; }
std::optional<WorkspaceInfo> WorkspaceInfo::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject WorkspaceInfo::toJson() const { return {}; }
std::optional<Group> Group::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject Group::toJson() const { return {}; }
std::optional<Project> Project::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject Project::toJson() const { return {}; }
std::optional<Item> Item::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject Item::toJson() const { return {}; }
std::optional<TabGroup> TabGroup::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject TabGroup::toJson() const { return {}; }
std::optional<Task> Task::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject Task::toJson() const { return {}; }
std::optional<InboxEntry> InboxEntry::fromJson(const QJsonObject &, QString *) { return std::nullopt; }
QJsonObject InboxEntry::toJson() const { return {}; }

QString taskStateToString(TaskState) { return {}; }
std::optional<TaskState> taskStateFromString(const QString &) { return std::nullopt; }

bool operator==(const Profile &a, const Profile &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Profile &a, const Profile &b) { return !(a == b); }
bool operator==(const WorkspaceInfo &a, const WorkspaceInfo &b) { return a.toJson() == b.toJson(); }
bool operator!=(const WorkspaceInfo &a, const WorkspaceInfo &b) { return !(a == b); }
bool operator==(const Group &a, const Group &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Group &a, const Group &b) { return !(a == b); }
bool operator==(const Project &a, const Project &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Project &a, const Project &b) { return !(a == b); }
bool operator==(const Item &a, const Item &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Item &a, const Item &b) { return !(a == b); }
bool operator==(const TabGroup &a, const TabGroup &b) { return a.toJson() == b.toJson(); }
bool operator!=(const TabGroup &a, const TabGroup &b) { return !(a == b); }
bool operator==(const Task &a, const Task &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Task &a, const Task &b) { return !(a == b); }
bool operator==(const InboxEntry &a, const InboxEntry &b) { return a.toJson() == b.toJson(); }
bool operator!=(const InboxEntry &a, const InboxEntry &b) { return !(a == b); }

} // namespace mirantepages
