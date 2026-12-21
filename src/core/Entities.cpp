// Adapted from mirante-core src/core/Entities.cpp.
#include "core/Entities.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>

#include <cmath>
#include <limits>
#include <utility>

namespace mirantepages {

namespace {

const QString kId = QStringLiteral("id");

QString missingOrInvalid(const QString &key)
{
    return QCoreApplication::translate("Entities", "missing or invalid \"%1\"").arg(key);
}

QString notAnObject()
{
    return QCoreApplication::translate("Entities", "not an object");
}

void setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

// Reads the known fields of one JSON object. It starts with a copy of the
// object as extra and removes each key it reads successfully, so unknown keys
// and known keys of the wrong type stay in extra.
class Reader
{
public:
    explicit Reader(const QJsonObject &json) : m_json(json), m_extra(json) {}

    QJsonObject extra() const { return m_extra; }

    // A string that must be present and not empty.
    bool required(const QString &key, QString *out, QString *error)
    {
        const QJsonValue value = m_json.value(key);
        if (!value.isString() || value.toString().isEmpty()) {
            setError(error, missingOrInvalid(key));
            return false;
        }
        *out = value.toString();
        m_extra.remove(key);
        return true;
    }

    void string(const QString &key, QString *out)
    {
        if (const auto value = take(key, [](const QJsonValue &v) { return v.isString(); }))
            *out = value->toString();
    }

    void boolean(const QString &key, bool *out)
    {
        if (const auto value = take(key, [](const QJsonValue &v) { return v.isBool(); }))
            *out = value->toBool();
    }

    void integer(const QString &key, int *out)
    {
        if (const auto value = take(key, isInteger))
            *out = static_cast<int>(value->toDouble());
    }

    void object(const QString &key, QJsonObject *out)
    {
        if (const auto value = take(key, [](const QJsonValue &v) { return v.isObject(); }))
            *out = value->toObject();
    }

    void state(const QString &key, TaskState *out)
    {
        const auto isState = [](const QJsonValue &v) {
            return v.isString() && taskStateFromString(v.toString()).has_value();
        };
        if (const auto value = take(key, isState))
            *out = *taskStateFromString(value->toString());
    }

    // One entity that must be present. An object that cannot be used makes
    // the whole entity unusable.
    template <typename T>
    bool entity(const QString &key, T *out, QString *error)
    {
        const QJsonValue value = m_json.value(key);
        if (!value.isObject()) {
            setError(error, missingOrInvalid(key));
            return false;
        }
        QString elementError;
        auto element = T::fromJson(value.toObject(), &elementError);
        if (!element) {
            setError(error, QStringLiteral("%1: %2").arg(key, elementError));
            return false;
        }
        *out = std::move(*element);
        m_extra.remove(key);
        return true;
    }

    // A list of entities. A value that is not an array falls back to an empty
    // list. An element that cannot be used makes the whole entity unusable.
    template <typename T>
    bool list(const QString &key, std::vector<T> *out, QString *error)
    {
        const auto value = take(key, [](const QJsonValue &v) { return v.isArray(); });
        if (!value)
            return true;
        const QJsonArray array = value->toArray();
        for (qsizetype i = 0; i < array.size(); ++i) {
            const QString where = QStringLiteral("%1[%2]: ").arg(key).arg(i);
            if (!array.at(i).isObject()) {
                setError(error, where + notAnObject());
                return false;
            }
            QString elementError;
            auto element = T::fromJson(array.at(i).toObject(), &elementError);
            if (!element) {
                setError(error, where + elementError);
                return false;
            }
            out->push_back(std::move(*element));
        }
        return true;
    }

    // Removes key from extra and returns its value if it is present and
    // accepted. Otherwise the key, if present, stays in extra.
    template <typename Accept>
    std::optional<QJsonValue> take(const QString &key, Accept accept)
    {
        const auto it = m_json.constFind(key);
        if (it == m_json.constEnd() || !accept(it.value()))
            return std::nullopt;
        m_extra.remove(key);
        return it.value();
    }

    static bool isInteger(const QJsonValue &v)
    {
        if (!v.isDouble())
            return false;
        const double d = v.toDouble();
        return std::floor(d) == d && d >= std::numeric_limits<int>::min()
            && d <= std::numeric_limits<int>::max();
    }

private:
    QJsonObject m_json;
    QJsonObject m_extra;
};

// Writes extra over the known fields, so a value kept in extra wins.
QJsonObject withExtra(QJsonObject json, const QJsonObject &extra)
{
    for (auto it = extra.begin(); it != extra.end(); ++it)
        json.insert(it.key(), it.value());
    return json;
}

template <typename T>
QJsonArray listToJson(const std::vector<T> &list)
{
    QJsonArray array;
    for (const T &element : list)
        array.append(element.toJson());
    return array;
}

} // namespace

QString taskStateToString(TaskState state)
{
    switch (state) {
    case TaskState::Done: return QStringLiteral("done");
    case TaskState::Archived: return QStringLiteral("archived");
    case TaskState::Active: break;
    }
    return QStringLiteral("active");
}

std::optional<TaskState> taskStateFromString(const QString &text)
{
    if (text == QLatin1String("active"))
        return TaskState::Active;
    if (text == QLatin1String("done"))
        return TaskState::Done;
    if (text == QLatin1String("archived"))
        return TaskState::Archived;
    return std::nullopt;
}

std::optional<Profile> Profile::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    Profile profile;
    if (!r.required(kId, &profile.id, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &profile.name);
    profile.extra = r.extra();
    // Version 1.1.0 kept a Chrome version per profile. Pages report a newer
    // version on their own now (decision 0058), so the profile's goes at the
    // next write, and apps that still read it stop applying it.
    profile.extra.remove(QStringLiteral("chromeVersion"));
    return profile;
}

QJsonObject Profile::toJson() const
{
    return withExtra({
        {kId, id},
        {QStringLiteral("name"), name},
    }, extra);
}

namespace {

// The rules of one entry of the workspace's plugin list. The id rule is the
// manifest's; mp_core does not link mp_plugins, so it has its own copy here.
// See docs/research/plugin-system.md#the-workspaces-plugin-list.
constexpr qsizetype kMaxWorkspacePlugins = 64;

std::optional<WorkspacePlugin> workspacePluginFromJson(const QJsonValue &value)
{
    if (!value.isObject())
        return std::nullopt;
    const QJsonObject json = value.toObject();
    static const QRegularExpression idRule(QStringLiteral("^[a-z0-9][a-z0-9-]{0,63}$"));
    const QJsonValue id = json.value(kId);
    if (!id.isString() || !idRule.match(id.toString()).hasMatch())
        return std::nullopt;
    const QJsonValue name = json.value(QStringLiteral("name"));
    if (!name.isString())
        return std::nullopt;
    const qsizetype nameLength = name.toString().trimmed().size();
    if (nameLength < 1 || nameLength > 80)
        return std::nullopt;
    const QJsonValue version = json.value(QStringLiteral("version"));
    if (!version.isString() || version.toString().isEmpty() || version.toString().size() > 64)
        return std::nullopt;
    const QJsonValue updateUrl = json.value(QStringLiteral("updateUrl"));
    if (!updateUrl.isUndefined() && !updateUrl.isString())
        return std::nullopt;

    WorkspacePlugin plugin;
    plugin.id = id.toString();
    plugin.name = name.toString();
    plugin.version = version.toString();
    plugin.updateUrl = updateUrl.toString();
    plugin.extra = json;
    for (const QString &key : {kId, QStringLiteral("name"), QStringLiteral("version"), QStringLiteral("updateUrl")})
        plugin.extra.remove(key);
    return plugin;
}

} // namespace

QJsonObject WorkspacePlugin::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("name"), name},
        {QStringLiteral("version"), version},
    };
    if (!updateUrl.isEmpty())
        json.insert(QStringLiteral("updateUrl"), updateUrl);
    return withExtra(json, extra);
}

std::optional<WorkspaceInfo> WorkspaceInfo::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    WorkspaceInfo info;
    if (!r.required(kId, &info.id, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &info.name);
    // A profile that cannot be used, or that repeats an id, is left out of
    // profiles: the workspace stays usable with the others. It is kept in
    // otherProfiles and written back unchanged.
    if (const auto value = r.take(QStringLiteral("profiles"), [](const QJsonValue &v) { return v.isArray(); })) {
        QSet<QString> seen;
        const QJsonArray array = value->toArray();
        for (const QJsonValue &element : array) {
            std::optional<Profile> profile;
            if (element.isObject())
                profile = Profile::fromJson(element.toObject());
            if (!profile || seen.contains(profile->id)) {
                info.otherProfiles.append(element);
                continue;
            }
            seen.insert(profile->id);
            info.profiles.push_back(std::move(*profile));
        }
    }
    r.string(QStringLiteral("defaultProfile"), &info.defaultProfile);
    r.object(QStringLiteral("hostIcons"), &info.hostIcons);
    // As with profiles, an entry that breaks a rule, repeats an id or comes
    // after the 64th is kept in otherPlugins and written back unchanged. A
    // value that is not an array stays in extra.
    if (const auto value = r.take(QStringLiteral("plugins"), [](const QJsonValue &v) { return v.isArray(); })) {
        QSet<QString> seen;
        const QJsonArray array = value->toArray();
        for (const QJsonValue &element : array) {
            auto plugin = workspacePluginFromJson(element);
            if (!plugin || seen.contains(plugin->id)
                || qsizetype(info.plugins.size()) >= kMaxWorkspacePlugins) {
                info.otherPlugins.append(element);
                continue;
            }
            seen.insert(plugin->id);
            info.plugins.push_back(std::move(*plugin));
        }
    }
    info.extra = r.extra();
    return info;
}

QJsonObject WorkspaceInfo::toJson() const
{
    QJsonArray allProfiles = listToJson(profiles);
    for (const QJsonValue &other : otherProfiles)
        allProfiles.append(other);
    QJsonObject json{
        {kId, id},
        {QStringLiteral("name"), name},
        {QStringLiteral("profiles"), allProfiles},
        {QStringLiteral("defaultProfile"), defaultProfile},
    };
    if (!hostIcons.isEmpty())
        json.insert(QStringLiteral("hostIcons"), hostIcons);
    if (!plugins.empty() || !otherPlugins.isEmpty()) {
        QJsonArray allPlugins = listToJson(plugins);
        for (const QJsonValue &other : otherPlugins)
            allPlugins.append(other);
        json.insert(QStringLiteral("plugins"), allPlugins);
    }
    return withExtra(json, extra);
}

QString WorkspaceInfo::hostIcon(const QString &host) const
{
    if (host.isEmpty())
        return {};
    const QString key = host.toLower();
    const auto exact = hostIcons.constFind(key);
    if (exact != hostIcons.constEnd())
        return exact->toString();
    // A key written by hand or by another tool may not be in lower case.
    for (auto it = hostIcons.constBegin(); it != hostIcons.constEnd(); ++it) {
        if (it.key().toLower() == key)
            return it->toString();
    }
    return {};
}

std::optional<Group> Group::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    Group group;
    if (!r.required(kId, &group.id, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &group.name);
    r.integer(QStringLiteral("order"), &group.order);
    r.string(QStringLiteral("colour"), &group.colour);
    r.string(QStringLiteral("profile"), &group.profile);
    group.extra = r.extra();
    return group;
}

QJsonObject Group::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("name"), name},
        {QStringLiteral("order"), order},
    };
    if (!colour.isEmpty())
        json.insert(QStringLiteral("colour"), colour);
    if (!profile.isEmpty())
        json.insert(QStringLiteral("profile"), profile);
    return withExtra(json, extra);
}

std::optional<Project> Project::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    Project project;
    if (!r.required(kId, &project.id, error)
        || !r.required(QStringLiteral("groupId"), &project.groupId, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &project.name);
    r.integer(QStringLiteral("order"), &project.order);
    r.string(QStringLiteral("trashedAt"), &project.trashedAt);
    project.extra = r.extra();
    return project;
}

QJsonObject Project::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("groupId"), groupId},
        {QStringLiteral("name"), name},
        {QStringLiteral("order"), order},
    };
    if (!trashedAt.isEmpty())
        json.insert(QStringLiteral("trashedAt"), trashedAt);
    return withExtra(json, extra);
}

std::optional<Item> Item::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    Item item;
    if (!r.required(kId, &item.id, error)
        || !r.required(QStringLiteral("kind"), &item.kind, error))
        return std::nullopt;
    r.string(QStringLiteral("title"), &item.title);
    r.boolean(QStringLiteral("titleFromPage"), &item.titleFromPage);
    r.string(QStringLiteral("titlePrefix"), &item.titlePrefix);
    r.object(QStringLiteral("config"), &item.config);
    r.string(QStringLiteral("profile"), &item.profile);
    r.string(QStringLiteral("addedAt"), &item.addedAt);
    r.string(QStringLiteral("changedAt"), &item.changedAt);
    r.string(QStringLiteral("source"), &item.source);
    r.string(QStringLiteral("icon"), &item.icon);
    r.boolean(QStringLiteral("favorite"), &item.favorite);
    r.string(QStringLiteral("shortcut"), &item.shortcut);
    item.extra = r.extra();
    return item;
}

QJsonObject Item::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("title"), title},
        {QStringLiteral("config"), config},
        {QStringLiteral("addedAt"), addedAt},
    };
    if (titleFromPage)
        json.insert(QStringLiteral("titleFromPage"), true);
    if (!titlePrefix.isEmpty())
        json.insert(QStringLiteral("titlePrefix"), titlePrefix);
    if (!changedAt.isEmpty())
        json.insert(QStringLiteral("changedAt"), changedAt);
    if (!profile.isEmpty())
        json.insert(QStringLiteral("profile"), profile);
    if (!source.isEmpty())
        json.insert(QStringLiteral("source"), source);
    if (!icon.isEmpty())
        json.insert(QStringLiteral("icon"), icon);
    if (favorite)
        json.insert(QStringLiteral("favorite"), true);
    if (!shortcut.isEmpty())
        json.insert(QStringLiteral("shortcut"), shortcut);
    return withExtra(json, extra);
}

std::optional<TabGroup> TabGroup::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    TabGroup tabGroup;
    if (!r.required(kId, &tabGroup.id, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &tabGroup.name);
    // Any string is kept, so a colour name from a newer Chrome survives.
    r.string(QStringLiteral("colour"), &tabGroup.colour);
    r.string(QStringLiteral("profile"), &tabGroup.profile);
    if (!r.list(QStringLiteral("items"), &tabGroup.items, error))
        return std::nullopt;
    tabGroup.extra = r.extra();
    return tabGroup;
}

QJsonObject TabGroup::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("name"), name},
        {QStringLiteral("colour"), colour},
        {QStringLiteral("items"), listToJson(items)},
    };
    if (!profile.isEmpty())
        json.insert(QStringLiteral("profile"), profile);
    return withExtra(json, extra);
}

std::optional<Task> Task::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    Task task;
    if (!r.required(kId, &task.id, error)
        || !r.required(QStringLiteral("projectId"), &task.projectId, error))
        return std::nullopt;
    r.string(QStringLiteral("title"), &task.title);
    r.state(QStringLiteral("state"), &task.state);
    r.integer(QStringLiteral("order"), &task.order);
    r.string(QStringLiteral("colour"), &task.colour);
    if (!r.list(QStringLiteral("tabGroups"), &task.tabGroups, error))
        return std::nullopt;
    r.string(QStringLiteral("trashedAt"), &task.trashedAt);
    task.extra = r.extra();
    return task;
}

QJsonObject Task::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("projectId"), projectId},
        {QStringLiteral("title"), title},
        {QStringLiteral("state"), taskStateToString(state)},
        {QStringLiteral("order"), order},
        {QStringLiteral("tabGroups"), listToJson(tabGroups)},
    };
    if (!colour.isEmpty())
        json.insert(QStringLiteral("colour"), colour);
    if (!trashedAt.isEmpty())
        json.insert(QStringLiteral("trashedAt"), trashedAt);
    return withExtra(json, extra);
}

std::optional<InboxEntry> InboxEntry::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    InboxEntry entry;
    if (!r.required(kId, &entry.id, error)
        || !r.entity(QStringLiteral("item"), &entry.item, error))
        return std::nullopt;
    r.string(QStringLiteral("suggestedName"), &entry.suggestedName);
    r.string(QStringLiteral("group"), &entry.group);
    entry.extra = r.extra();
    return entry;
}

QJsonObject InboxEntry::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("item"), item.toJson()},
    };
    if (!suggestedName.isEmpty())
        json.insert(QStringLiteral("suggestedName"), suggestedName);
    if (!group.isEmpty())
        json.insert(QStringLiteral("group"), group);
    return withExtra(json, extra);
}

std::optional<FocusGroup> FocusGroup::fromJson(const QJsonObject &json, QString *error)
{
    Reader r(json);
    FocusGroup group;
    if (!r.required(kId, &group.id, error))
        return std::nullopt;
    r.string(QStringLiteral("name"), &group.name);
    r.string(QStringLiteral("colour"), &group.colour);
    r.integer(QStringLiteral("order"), &group.order);
    r.string(QStringLiteral("group"), &group.group);
    // The strings of the array are the references, each once. An array that
    // also holds other values stays in extra whole, so it is written back as
    // it was until the list changes.
    const QString itemsKey = QStringLiteral("items");
    const QJsonValue items = json.value(itemsKey);
    if (items.isArray()) {
        const QJsonArray array = items.toArray();
        QSet<QString> seen;
        bool allStrings = true;
        for (const QJsonValue &element : array) {
            if (!element.isString()) {
                allStrings = false;
                continue;
            }
            const QString id = element.toString();
            if (!seen.contains(id)) {
                seen.insert(id);
                group.items.append(id);
            }
        }
        if (allStrings)
            r.take(itemsKey, [](const QJsonValue &) { return true; });
    }
    group.extra = r.extra();
    return group;
}

QJsonObject FocusGroup::toJson() const
{
    QJsonObject json{
        {kId, id},
        {QStringLiteral("name"), name},
        {QStringLiteral("colour"), colour},
        {QStringLiteral("order"), order},
        {QStringLiteral("items"), QJsonArray::fromStringList(items)},
    };
    if (!group.isEmpty())
        json.insert(QStringLiteral("group"), group);
    return withExtra(json, extra);
}

// toJson() writes every field and extra, so equal JSON means equal values.
bool operator==(const Profile &a, const Profile &b) { return a.toJson() == b.toJson(); }
bool operator!=(const Profile &a, const Profile &b) { return !(a == b); }
bool operator==(const WorkspacePlugin &a, const WorkspacePlugin &b) { return a.toJson() == b.toJson(); }
bool operator!=(const WorkspacePlugin &a, const WorkspacePlugin &b) { return !(a == b); }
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
bool operator==(const FocusGroup &a, const FocusGroup &b) { return a.toJson() == b.toJson(); }
bool operator!=(const FocusGroup &a, const FocusGroup &b) { return !(a == b); }

} // namespace mirantepages
