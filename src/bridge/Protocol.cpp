#include "bridge/Protocol.h"

#include "Version.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Sorting.h"
#include "core/Store.h"
#include "host/ExtensionNames.h"

#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QUrl>

#include <vector>

#include <algorithm>

namespace mirantepages {

namespace {

const QString kType = QStringLiteral("type");
const QString kId = QStringLiteral("id");
const QString kReplyTo = QStringLiteral("replyTo");
const QString kName = QStringLiteral("name");
const QString kColour = QStringLiteral("colour");
const QString kUrl = QStringLiteral("url");
const QString kTitle = QStringLiteral("title");
const QString kTabGroupId = QStringLiteral("tabGroupId");
const QString kInbox = QStringLiteral("inbox");
const QString kItemId = QStringLiteral("itemId");
const QString kEntryId = QStringLiteral("entryId");
const QString kAdded = QStringLiteral("added");
const QString kSkipped = QStringLiteral("skipped");
const QString kWebKind = QStringLiteral("web");
const QString kExtensionSource = QStringLiteral("extension");

// A field that may be missing but, when present, must be a string.
bool optionalString(const QJsonObject &object, const QString &key, QString *value)
{
    const QJsonValue field = object.value(key);
    if (field.isUndefined() || field.isNull())
        return true;
    if (!field.isString())
        return false;
    *value = field.toString();
    return true;
}

// The text cut to the protocol's limit, without splitting a surrogate pair.
QString cut(const QString &text)
{
    if (text.size() <= protocol::kMaxTitleLength)
        return text;
    qsizetype length = protocol::kMaxTitleLength;
    if (text.at(length - 1).isHighSurrogate())
        --length;
    return text.left(length);
}

// The longest address the app keeps. Longer ones are counted as skipped, so
// a stray huge address does not reach the workspace's files.
constexpr qsizetype kMaxUrlLength = 64 * 1024;

// The http or https address of an entry of addItems, or an empty one. The
// address is parsed in Qt's tolerant mode, which percent-encodes characters
// such as "{", "|" and "^" that Chrome leaves as they are in queries and
// paths.
QUrl pageAddress(const QJsonValue &entry)
{
    const QJsonValue url = entry.toObject().value(kUrl);
    if (!url.isString() || url.toString().size() > kMaxUrlLength)
        return {};
    const QUrl address(url.toString(), QUrl::TolerantMode);
    const QString scheme = address.scheme().toLower();
    if (!address.isValid() || address.host().isEmpty()
        || (scheme != QLatin1String("http") && scheme != QLatin1String("https")))
        return {};
    return address;
}

// The form of an address that findPages compares: without a trailing slash
// at the end of its path, without an empty fragment ("#"), and fully
// encoded. Two addresses with the same form are the same page.
QString addressKey(const QUrl &address)
{
    QUrl url = address.adjusted(QUrl::StripTrailingSlash | QUrl::NormalizePathSegments);
    if (url.path() == QLatin1String("/"))   // StripTrailingSlash keeps a lone "/"
        url.setPath(QString());
    if (url.fragment().isEmpty())
        url.setFragment(QString());
    return url.toString(QUrl::FullyEncoded);
}

} // namespace

namespace protocol {

QJsonObject errorReply(const QJsonValue &id, const QString &code, const QString &message)
{
    return QJsonObject{
        {kType, QStringLiteral("error")},
        {kReplyTo, id},
        {QStringLiteral("code"), code},
        {QStringLiteral("message"), message},
    };
}

} // namespace protocol

bool ConnectionInfo::mismatch() const { return helloDone && protocol != extension::kProtocol; }

struct ProtocolHandler::Private {
    Private(ProtocolHandler &handler, Model &workspaceModel, DeviceSettings &deviceSettings)
        : q(handler), model(workspaceModel), settings(deviceSettings)
    {
    }

    ProtocolHandler &q;
    Model &model;
    DeviceSettings &settings;
    const Store *store = nullptr;
    const GroupFilter *filter = nullptr;
    QString workspaceDir;

    // One request being answered.
    struct Request {
        QJsonValue id;
        QString type;
        const QJsonObject *message = nullptr;   // never null
    };

    QJsonObject reply(const Request &request, QJsonObject fields = {}) const
    {
        fields.insert(kType, request.type);
        fields.insert(kReplyTo, request.id);
        return fields;
    }

    QJsonObject badRequest(const QJsonValue &id, const QString &why) const
    {
        return protocol::errorReply(id, QLatin1String(protocol::kBadRequest),
                                    ProtocolHandler::tr("The request is not valid: %1").arg(why));
    }

    bool hasWorkspace() const
    {
        if (store)
            return !store->dir().isEmpty();
        return !model.workspace().id.isEmpty();
    }

    QString folder() const { return store ? store->dir() : workspaceDir; }

    QJsonObject noWorkspace(const QJsonValue &id) const
    {
        return protocol::errorReply(id, QLatin1String(protocol::kNoWorkspace),
                                    ProtocolHandler::tr("No workspace is open."));
    }

    QJsonObject readOnly(const QJsonValue &id) const
    {
        return protocol::errorReply(id, QLatin1String(protocol::kReadOnly),
                                    ProtocolHandler::tr("The workspace cannot be changed."));
    }

    QJsonObject unknownTabGroup(const QJsonValue &id) const
    {
        return protocol::errorReply(id, QLatin1String(protocol::kUnknownTabGroup),
                                    ProtocolHandler::tr("The tab group is not in the workspace."));
    }

    // A tab group that the extension may name: known, and not in the trash.
    const TabGroup *liveTabGroup(const QString &id) const
    {
        const TabGroup *tabGroup = model.tabGroup(id);
        const Task *task = model.taskOfTabGroup(id);
        if (!tabGroup || !task || model.taskInTrash(task->id))
            return nullptr;
        return tabGroup;
    }

    bool canChange(const QString &relPath) const { return !store || store->canChange(relPath); }

    QJsonObject hello(const Request &request, ConnectionInfo &connection) const
    {
        const QJsonValue protocolValue = request.message->value(QStringLiteral("protocol"));
        QString extensionVersion;
        if (!protocolValue.isDouble())
            return badRequest(request.id, ProtocolHandler::tr("hello needs a protocol number."));
        if (!optionalString(*request.message, QStringLiteral("extensionVersion"), &extensionVersion))
            return badRequest(request.id, ProtocolHandler::tr("extensionVersion must be text."));
        connection.helloDone = true;
        connection.protocol = protocolValue.toInt();
        connection.extensionVersion = extensionVersion;

        QJsonValue workspace = QJsonValue::Null;
        if (hasWorkspace()) {
            const WorkspaceInfo &info = model.workspace();
            workspace = QJsonObject{{kId, info.id}, {kName, info.name}};
        }
        return reply(request, QJsonObject{
                                  {QStringLiteral("protocol"), extension::kProtocol},
                                  {QStringLiteral("appVersion"), QStringLiteral(MP_VERSION)},
                                  {QStringLiteral("workspace"), workspace},
                              });
    }

    // The sidebar's tree without the trash and closed tasks, and the recent
    // tab groups found in it.
    QJsonObject listDestinations(const Request &request) const
    {
        QSet<QString> tabGroupIds;
        QJsonArray groups;
        for (const Group *group : sorting::sortedGroups(model.groups())) {
            if (!groupfilter::showsGroup(filter, group->id))
                continue;
            QJsonArray projects;
            for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
                QJsonArray tasks;
                for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), false)) {
                    QJsonArray tabGroups;
                    for (const TabGroup &tabGroup : task->tabGroups) {
                        // A tab group that two tasks hold for a moment, while
                        // a move made elsewhere reloads, is listed once.
                        if (tabGroupIds.contains(tabGroup.id))
                            continue;
                        tabGroupIds.insert(tabGroup.id);
                        tabGroups.append(
                            QJsonObject{{kId, tabGroup.id}, {kName, tabGroup.name}, {kColour, tabGroup.colour}});
                    }
                    tasks.append(QJsonObject{
                        {kId, task->id}, {kName, task->title}, {QStringLiteral("tabGroups"), tabGroups}});
                }
                projects.append(
                    QJsonObject{{kId, project->id}, {kName, project->name}, {QStringLiteral("tasks"), tasks}});
            }
            groups.append(QJsonObject{{kId, group->id},
                                      {kName, group->name},
                                      {kColour, groupcolours::of(*group)},
                                      {QStringLiteral("projects"), projects}});
        }

        QJsonArray recent;
        if (hasWorkspace()) {
            for (const QString &id : settings.recentDestinations(folder())) {
                if (tabGroupIds.contains(id))
                    recent.append(id);
            }
        }
        return reply(request, QJsonObject{{QStringLiteral("groups"), groups}, {QStringLiteral("recent"), recent}});
    }

    QJsonObject addItems(const Request &request)
    {
        const QJsonValue targetValue = request.message->value(QStringLiteral("target"));
        const QJsonValue itemsValue = request.message->value(QStringLiteral("items"));
        if (!targetValue.isObject())
            return badRequest(request.id, ProtocolHandler::tr("addItems needs a target."));
        if (!itemsValue.isArray())
            return badRequest(request.id, ProtocolHandler::tr("addItems needs a list of items."));
        const QJsonObject target = targetValue.toObject();
        const QJsonArray entries = itemsValue.toArray();

        // Which target, with its fields checked.
        enum class Kind { Inbox, TabGroup, NewTabGroup };
        Kind kind = Kind::Inbox;
        QString suggestedName;
        QString tabGroupId;
        QString taskId;
        QString name;
        QString colour;
        if (target.value(kInbox).toBool(false)) {
            if (!optionalString(target, QStringLiteral("suggestedName"), &suggestedName))
                return badRequest(request.id, ProtocolHandler::tr("suggestedName must be text."));
        } else if (target.contains(kTabGroupId)) {
            kind = Kind::TabGroup;
            if (!target.value(kTabGroupId).isString())
                return badRequest(request.id, ProtocolHandler::tr("tabGroupId must be text."));
            tabGroupId = target.value(kTabGroupId).toString();
        } else if (target.value(QStringLiteral("newTabGroup")).isObject()) {
            kind = Kind::NewTabGroup;
            const QJsonObject newTabGroup = target.value(QStringLiteral("newTabGroup")).toObject();
            if (!newTabGroup.value(QStringLiteral("taskId")).isString())
                return badRequest(request.id, ProtocolHandler::tr("newTabGroup needs a taskId."));
            taskId = newTabGroup.value(QStringLiteral("taskId")).toString();
            if (!optionalString(newTabGroup, kName, &name) || !optionalString(newTabGroup, kColour, &colour))
                return badRequest(request.id, ProtocolHandler::tr("The name and colour must be text."));
        } else {
            return badRequest(request.id, ProtocolHandler::tr("The target is not one the app knows."));
        }

        if (entries.size() > protocol::kMaxItems)
            return protocol::errorReply(
                request.id, QLatin1String(protocol::kTooManyItems),
                ProtocolHandler::tr("At most %1 pages can be sent at once.").arg(protocol::kMaxItems));
        if (!hasWorkspace())
            return noWorkspace(request.id);
        if (store && store->isReadOnly())
            return readOnly(request.id);

        // The destination, before anything changes.
        const Task *task = nullptr;
        if (kind == Kind::TabGroup) {
            if (!liveTabGroup(tabGroupId))
                return unknownTabGroup(request.id);
            task = model.taskOfTabGroup(tabGroupId);
        } else if (kind == Kind::NewTabGroup) {
            task = model.task(taskId);
            if (!task || task->isClosed() || model.taskInTrash(task->id))
                return protocol::errorReply(
                    request.id, QLatin1String(protocol::kUnknownTask),
                    ProtocolHandler::tr("The task is not in the workspace, or is not active."));
        }
        if (task && !canChange(store::taskPath(task->id)))
            return readOnly(request.id);

        std::vector<Item> items;
        int skipped = 0;
        for (const QJsonValue &entry : entries) {
            const QUrl address = pageAddress(entry);
            if (address.isEmpty()) {
                ++skipped;
                continue;
            }
            // The tab's title stays as Chrome showed it. Only an item that
            // came without one follows its page's title (decision 0046).
            QString title = cut(entry.toObject().value(kTitle).toString().trimmed());
            const bool untitled = title.isEmpty();
            if (untitled)
                title = address.host();
            Item item = edits::newItem(kWebKind, title, QJsonObject{{kUrl, address.toString()}});
            item.titleFromPage = untitled;
            item.source = kExtensionSource;
            items.push_back(std::move(item));
        }
        const int added = static_cast<int>(items.size());
        const QJsonObject counts{{kAdded, added}, {kSkipped, skipped}};

        if (kind == Kind::Inbox) {
            std::vector<InboxEntry> inbox;
            for (Item &item : items) {
                InboxEntry entry;
                entry.id = edits::newId();
                entry.item = std::move(item);
                entry.suggestedName = cut(suggestedName.trimmed());
                entry.group = groupfilter::groupOfNew(filter);
                if (!canChange(store::inboxPath(entry.id)))
                    return readOnly(request.id);
                inbox.push_back(std::move(entry));
            }
            for (const InboxEntry &entry : inbox)
                model.setInboxEntry(entry);
            QJsonObject fields = counts;
            fields.insert(kInbox, true);
            return reply(request, fields);
        }

        if (kind == Kind::TabGroup) {
            if (!items.empty()) {
                Task changed = *task;
                for (const Item &item : items)
                    changed = edits::insertItem(std::move(changed), tabGroupId, item, -1);
                model.setTask(changed);
            }
        } else {
            name = cut(name.trimmed());
            if (name.isEmpty())
                name = ProtocolHandler::tr("New Tab Group");
            if (!tabgroupcolours::isKnown(colour))
                colour = QStringLiteral("grey");
            TabGroup tabGroup = edits::newTabGroup(name, colour);
            tabGroup.items = std::move(items);
            tabGroupId = tabGroup.id;
            model.setTask(edits::insertTabGroup(*task, tabGroup, -1));
        }
        settings.addRecentDestination(folder(), tabGroupId);
        QJsonObject fields = counts;
        fields.insert(kTabGroupId, tabGroupId);
        return reply(request, fields);
    }

    // Where each address the extension asks about is saved: in which tab
    // groups, of active and closed tasks, and in the Inbox. Items in the
    // trash are left out. Each place names the first item, or Inbox entry,
    // that holds the page, so openInApp can show it. The answer names
    // places and ids only; it gives no addresses beyond those asked about.
    QJsonObject findPages(const Request &request) const
    {
        const QJsonValue urlsValue = request.message->value(QStringLiteral("urls"));
        if (!urlsValue.isArray())
            return badRequest(request.id, ProtocolHandler::tr("findPages needs a list of addresses."));
        const QJsonArray urls = urlsValue.toArray();
        if (urls.size() > protocol::kMaxItems)
            return protocol::errorReply(
                request.id, QLatin1String(protocol::kTooManyItems),
                ProtocolHandler::tr("At most %1 addresses can be looked up at once.").arg(protocol::kMaxItems));
        if (!hasWorkspace())
            return noWorkspace(request.id);

        // The keys asked about, so only their places are gathered.
        QHash<QString, QJsonArray> places;
        std::vector<QString> keys;
        keys.reserve(urls.size());
        for (const QJsonValue &url : urls) {
            const QUrl address = pageAddress(QJsonObject{{kUrl, url}});
            const QString key = address.isEmpty() ? QString() : addressKey(address);
            keys.push_back(key);
            if (!key.isEmpty())
                places.insert(key, {});
        }

        const auto keyOf = [](const Item &item) {
            if (item.kind != kWebKind)
                return QString();
            const QUrl address = pageAddress(QJsonObject{{kUrl, item.config.value(kUrl)}});
            return address.isEmpty() ? QString() : addressKey(address);
        };
        const auto addPlace = [&places](const QString &key, const QJsonObject &place) {
            const auto it = places.find(key);
            if (it == places.end())
                return;
            // A tab group that holds the page twice, or the Inbox, is named
            // once, with its first item.
            const auto samePlace = [&place](const QJsonValue &other) {
                const QJsonObject known = other.toObject();
                return known.value(kInbox) == place.value(kInbox)
                    && known.value(kTabGroupId) == place.value(kTabGroupId);
            };
            if (std::none_of(it->begin(), it->end(), samePlace))
                it->append(place);
        };

        if (!places.isEmpty()) {
            for (const Group *group : sorting::sortedGroups(model.groups())) {
                if (!groupfilter::showsGroup(filter, group->id))
                    continue;
                for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
                    for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                        const QJsonArray path{group->name, project->name, task->title};
                        for (const TabGroup &tabGroup : task->tabGroups) {
                            for (const Item &item : tabGroup.items) {
                                addPlace(keyOf(item), QJsonObject{{kTabGroupId, tabGroup.id},
                                                                  {kName, tabGroup.name},
                                                                  {QStringLiteral("path"), path},
                                                                  {kItemId, item.id}});
                            }
                        }
                    }
                }
            }
            for (const InboxEntry *entry : model.inboxEntries()) {
                if (groupfilter::showsInboxEntry(filter, *entry))
                    addPlace(keyOf(entry->item), QJsonObject{{kInbox, true}, {kEntryId, entry->id}});
            }
        }

        QJsonArray found;
        for (const QString &key : keys)
            found.append(key.isEmpty() ? QJsonArray() : places.value(key));
        return reply(request, QJsonObject{{QStringLiteral("found"), found}});
    }

    // Shows a tab group, at itemId when it holds that item, or the Inbox,
    // with entryId selected when it is there. An unknown item or entry
    // shows the tab group or the Inbox alone.
    QJsonObject openInApp(const Request &request)
    {
        const QJsonObject &message = *request.message;
        const QJsonValue itemValue = message.value(kItemId);
        const QJsonValue entryValue = message.value(kEntryId);
        if ((!itemValue.isUndefined() && !itemValue.isString()) || (!entryValue.isUndefined() && !entryValue.isString()))
            return badRequest(request.id, ProtocolHandler::tr("openInApp's itemId and entryId must be text."));
        if (message.value(kInbox).toBool(false)) {
            if (!hasWorkspace())
                return noWorkspace(request.id);
            const InboxEntry *entry = model.inboxEntry(entryValue.toString());
            const bool shown = entry && groupfilter::showsInboxEntry(filter, *entry);
            emit q.openInboxRequested(shown ? entry->id : QString());
            return reply(request);
        }
        const QJsonValue id = message.value(kTabGroupId);
        if (!id.isString())
            return badRequest(request.id, ProtocolHandler::tr("openInApp needs a tabGroupId, or inbox."));
        if (!hasWorkspace())
            return noWorkspace(request.id);
        const TabGroup *tabGroup = liveTabGroup(id.toString());
        if (!tabGroup)
            return unknownTabGroup(request.id);
        const QString itemId = itemValue.toString();
        const bool holds = std::any_of(tabGroup->items.begin(), tabGroup->items.end(),
                                       [&itemId](const Item &item) { return item.id == itemId; });
        emit q.openInAppRequested(tabGroup->id, holds ? itemId : QString());
        return reply(request);
    }
};

ProtocolHandler::ProtocolHandler(Model &model, DeviceSettings &settings, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(*this, model, settings))
{
}

ProtocolHandler::~ProtocolHandler() = default;

void ProtocolHandler::setStore(const Store *store) { d->store = store; }

void ProtocolHandler::setWorkspaceDir(const QString &dir) { d->workspaceDir = dir; }

void ProtocolHandler::setGroupFilter(const GroupFilter *filter) { d->filter = filter; }

QJsonObject ProtocolHandler::handle(const QJsonObject &message, ConnectionInfo &connection)
{
    // Answers to the app's requests, and events, get no answer.
    if (message.contains(kReplyTo) || !message.contains(kId))
        return {};
    const QJsonValue id = message.value(kId);
    if (!id.isString() && !id.isDouble())
        return d->badRequest(id, tr("The id must be text or a number."));
    if (!message.value(kType).isString())
        return d->badRequest(id, tr("The request has no type."));
    const Private::Request request{id, message.value(kType).toString(), &message};

    if (request.type == QLatin1String("hello"))
        return d->hello(request, connection);
    if (connection.mismatch())
        return protocol::errorReply(id, QLatin1String(protocol::kProtocolMismatch),
                                    tr("The extension speaks protocol %1 and the app protocol %2.")
                                        .arg(connection.protocol)
                                        .arg(extension::kProtocol));
    if (request.type == QLatin1String("listDestinations"))
        return d->listDestinations(request);
    if (request.type == QLatin1String("addItems"))
        return d->addItems(request);
    if (request.type == QLatin1String("findPages"))
        return d->findPages(request);
    if (request.type == QLatin1String("openInApp"))
        return d->openInApp(request);
    if (request.type == QLatin1String("startApp"))
        return d->reply(request, QJsonObject{{QStringLiteral("running"), true}});
    return protocol::errorReply(id, QLatin1String(protocol::kUnknownType),
                                tr("The app does not know requests of type %1.").arg(request.type));
}

} // namespace mirantepages
