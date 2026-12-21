// Adapted from mirante-core src/core/Entities.h.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace mirantepages {

// The entities of a workspace, as stored in its JSON files. See
// docs/data-model.md.
//
// fromJson() returns std::nullopt and sets *error when the object cannot be
// used, such as an entity without an id or an item without a kind. A field of
// the wrong type falls back to its default, and its value stays in extra, so
// it is written back unchanged. Unknown keys go to extra. toJson() writes the
// known fields, then extra over them. Dates are kept as the strings read.

enum class TaskState { Active, Done, Archived };

struct Profile {
    QString id;
    QString name;
    QJsonObject extra;
    static std::optional<Profile> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

// One entry of the workspace's plugin list: a plugin the workspace uses, with
// the newest version used with it on any computer. Checked only as text here;
// mp_plugins compares the versions. See
// docs/research/plugin-system.md#the-workspaces-plugin-list.
struct WorkspacePlugin {
    QString id, name, version, updateUrl;   // updateUrl may be empty
    QJsonObject extra;                      // unknown fields of the entry
    QJsonObject toJson() const;
};

// workspace.mirantepages, without schemaVersion.
struct WorkspaceInfo {
    QString id;
    QString name;
    std::vector<Profile> profiles;   // stored order; bad or duplicate entries skipped
    // The entries of "profiles" that could not be used: not an object, no
    // id, or a repeated id. Kept in the order read, and written after the
    // usable ones, unchanged.
    QJsonArray otherProfiles;
    QString defaultProfile;          // as stored
    // Host name in lower case -> icon, such as "logo:jira"; written only
    // when not empty. Values are kept as stored. See docs/data-model.md#icons.
    QJsonObject hostIcons;
    // The plugins the workspace uses, in stored order; bad or duplicate
    // entries, and those after the 64th, skipped. Written only when either
    // list is not empty.
    std::vector<WorkspacePlugin> plugins;
    // The skipped entries of "plugins", written after the usable ones,
    // unchanged.
    QJsonArray otherPlugins;
    QJsonObject extra;
    // The icon of host, matched ignoring case; empty when none or not a string.
    QString hostIcon(const QString &host) const;
    static std::optional<WorkspaceInfo> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Group {
    QString id;
    QString name;
    int order = 0;
    QString colour;    // "#rrggbb"; empty or invalid: a palette colour by id
    QString profile;   // written only when set
    QJsonObject extra;
    static std::optional<Group> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Project {
    QString id;
    QString groupId;
    QString name;
    int order = 0;
    QString trashedAt;   // ISO 8601 UTC; empty when not in the trash
    QJsonObject extra;
    bool isTrashed() const { return !trashedAt.isEmpty(); }
    static std::optional<Project> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Item {
    QString id;
    QString kind;               // required
    QString title;
    bool titleFromPage = false; // written only when true
    QString titlePrefix;        // shown before the title, with a space; written only when set
    QJsonObject config;         // the kind's fields; kept as is for unknown kinds
    QString profile;            // written only when set
    QString addedAt;            // ISO 8601 UTC
    QString changedAt;          // ISO 8601 UTC, last edit by hand; written only when set
    QString source;             // "extension" or empty; written only when set
    QString icon;               // "logo:<slug>" or "image:<file>"; written only when set
    bool favorite = false;      // listed in Favorites; written only when true
    QString shortcut;           // keys that open the item, QKeySequence::PortableText; written only when set
    QJsonObject extra;
    static std::optional<Item> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct TabGroup {
    QString id;
    QString name;
    QString colour = QStringLiteral("grey");  // a Chrome colour name or "#rrggbb"; unknown names kept
    QString profile;                          // written only when set
    std::vector<Item> items;                  // tab order
    QJsonObject extra;
    static std::optional<TabGroup> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Task {
    QString id;
    QString projectId;
    QString title;
    TaskState state = TaskState::Active;
    int order = 0;
    QString colour;                    // "#rrggbb"; empty or invalid: none. Written only when set
    std::vector<TabGroup> tabGroups;   // sidebar order
    QString trashedAt;
    QJsonObject extra;
    bool isTrashed() const { return !trashedAt.isEmpty(); }
    bool isClosed() const { return state != TaskState::Active; }
    static std::optional<Task> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct InboxEntry {
    QString id;
    Item item;              // required
    QString suggestedName;  // written only when set
    // The group shown by the toolbar's filter when the entry was added;
    // empty when no filter was on. Written only when set. See
    // docs/ui.md#group-filter.
    QString group;
    QJsonObject extra;
    static std::optional<InboxEntry> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

// A focus tab group: references to items of any tab group or of the Inbox,
// kept together and loaded. See docs/data-model.md#focus-tab-group.
struct FocusGroup {
    QString id;
    QString name;
    QString colour = QStringLiteral("grey");  // as TabGroup::colour
    int order = 0;
    // Item ids, in tab order. Repeated ids are dropped when read. When the
    // stored array holds entries that are not strings, this holds its
    // strings, and extra holds the whole array under "items", so the file
    // keeps it until the app changes the list (edits::insertFocusItems()
    // and removeFocusItems() then drop it from extra).
    QStringList items;
    // The group shown by the toolbar's filter when it was made; empty when
    // no filter was on. Written only when set. See docs/ui.md#group-filter.
    QString group;
    QJsonObject extra;
    static std::optional<FocusGroup> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

QString taskStateToString(TaskState state);
std::optional<TaskState> taskStateFromString(const QString &text);

// Equal when their JSON is equal.
bool operator==(const Profile &a, const Profile &b);
bool operator!=(const Profile &a, const Profile &b);
bool operator==(const WorkspacePlugin &a, const WorkspacePlugin &b);
bool operator!=(const WorkspacePlugin &a, const WorkspacePlugin &b);
bool operator==(const WorkspaceInfo &a, const WorkspaceInfo &b);
bool operator!=(const WorkspaceInfo &a, const WorkspaceInfo &b);
bool operator==(const Group &a, const Group &b);
bool operator!=(const Group &a, const Group &b);
bool operator==(const Project &a, const Project &b);
bool operator!=(const Project &a, const Project &b);
bool operator==(const Item &a, const Item &b);
bool operator!=(const Item &a, const Item &b);
bool operator==(const TabGroup &a, const TabGroup &b);
bool operator!=(const TabGroup &a, const TabGroup &b);
bool operator==(const Task &a, const Task &b);
bool operator!=(const Task &a, const Task &b);
bool operator==(const InboxEntry &a, const InboxEntry &b);
bool operator!=(const InboxEntry &a, const InboxEntry &b);
bool operator==(const FocusGroup &a, const FocusGroup &b);
bool operator!=(const FocusGroup &a, const FocusGroup &b);

} // namespace mirantepages
