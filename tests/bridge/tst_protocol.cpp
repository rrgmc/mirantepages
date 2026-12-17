// Tests ProtocolHandler against a model built by hand: hello with and
// without a workspace, and a protocol mismatch; listDestinations without the
// trash and closed tasks, in the sidebar's order, with colours, and the
// recent tab groups found in it; addItems to the Inbox, to a tab group and to
// a new tab group, with addresses skipped, the item limit, titles and names
// cut and defaulted, colours checked, unknown and trashed destinations, a
// read-only store, a task file that cannot be changed, no workspace, and the
// recent destination recorded; openInApp; startApp; unknown types; bad
// requests; and messages that are not requests.
#include "bridge/Protocol.h"

#include "Version.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <utility>
#include <vector>

using namespace mirantepages;

namespace {

const QString workId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString homeId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString alphaId = QStringLiteral("a0000000-0000-4000-8000-000000000003");
const QString backendId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString frontendId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString oldId = QStringLiteral("b0000000-0000-4000-8000-000000000003");
const QString gardenId = QStringLiteral("b0000000-0000-4000-8000-000000000004");
const QString loginId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString deployId = QStringLiteral("c0000000-0000-4000-8000-000000000002");
const QString cacheId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString legacyId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString buttonId = QStringLiteral("c0000000-0000-4000-8000-000000000005");
const QString apiId = QStringLiteral("c0000000-0000-4000-8000-000000000006");
const QString oldTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000007");
const QString plantsId = QStringLiteral("c0000000-0000-4000-8000-000000000008");
const QString docsId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString reviewId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString shippedId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString goneId = QStringLiteral("d0000000-0000-4000-8000-000000000004");
const QString specId = QStringLiteral("d0000000-0000-4000-8000-000000000005");
const QString seedsId = QStringLiteral("d0000000-0000-4000-8000-000000000006");
const QString itemA = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString itemB = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString unknownId = QStringLiteral("90000000-0000-4000-8000-000000000000");

const QString trashedAt = QStringLiteral("2026-12-05T14:30:00Z");

Group group(const QString &id, const QString &name, int order, const QString &colour = {})
{
    Group group;
    group.id = id;
    group.name = name;
    group.order = order;
    group.colour = colour;
    return group;
}

Project project(const QString &id, const QString &groupId, const QString &name, int order,
                const QString &trashed = {})
{
    Project project;
    project.id = id;
    project.groupId = groupId;
    project.name = name;
    project.order = order;
    project.trashedAt = trashed;
    return project;
}

Item item(const QString &id, const QString &title)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = title;
    item.config.insert(QStringLiteral("url"), QStringLiteral("https://example.com/") + title);
    item.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
    return item;
}

TabGroup tabGroup(const QString &id, const QString &name, const QString &colour, std::vector<Item> items = {})
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = name;
    tabGroup.colour = colour;
    tabGroup.items = std::move(items);
    return tabGroup;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          std::vector<TabGroup> tabGroups = {}, TaskState state = TaskState::Active, const QString &trashed = {})
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = title;
    task.order = order;
    task.tabGroups = std::move(tabGroups);
    task.state = state;
    task.trashedAt = trashed;
    return task;
}

// Work (#123456): Backend, Frontend, and Old in the trash. Alpha, empty, and
// Home with a palette colour, both at order 1, so Alpha comes first by name.
ModelData fixture()
{
    ModelData data;
    data.workspace.id = QStringLiteral("10000000-0000-4000-8000-000000000001");
    data.workspace.name = QStringLiteral("Office");
    data.groups = {group(homeId, QStringLiteral("Home"), 1), group(workId, QStringLiteral("Work"), 0, QStringLiteral("#123456")),
                   group(alphaId, QStringLiteral("alpha"), 1)};
    data.projects = {
        project(frontendId, workId, QStringLiteral("Frontend"), 1),
        project(backendId, workId, QStringLiteral("Backend"), 0),
        project(oldId, workId, QStringLiteral("Old"), 2, trashedAt),
        project(gardenId, homeId, QStringLiteral("Garden"), 0),
    };
    data.tasks = {
        task(loginId, backendId, QStringLiteral("Login"), 0,
             {tabGroup(docsId, QStringLiteral("Docs"), QStringLiteral("blue"),
                       {item(itemA, QStringLiteral("A")), item(itemB, QStringLiteral("B"))}),
              tabGroup(reviewId, QStringLiteral("Review"), QStringLiteral("red"))}),
        task(deployId, backendId, QStringLiteral("Deploy"), 1,
             {tabGroup(shippedId, QStringLiteral("Shipped"), QStringLiteral("green"))}, TaskState::Done),
        task(cacheId, backendId, QStringLiteral("Cache"), 2, {}, TaskState::Archived),
        task(legacyId, backendId, QStringLiteral("Legacy"), 3,
             {tabGroup(goneId, QStringLiteral("Gone"), QStringLiteral("grey"))}, TaskState::Active, trashedAt),
        // Both at order 0: API before Button by title.
        task(buttonId, frontendId, QStringLiteral("Button"), 0),
        task(apiId, frontendId, QStringLiteral("API"), 0),
        task(oldTaskId, oldId, QStringLiteral("Old Task"), 0,
             {tabGroup(specId, QStringLiteral("Spec"), QStringLiteral("cyan"))}),
        task(plantsId, gardenId, QStringLiteral("Plants"), 0,
             {tabGroup(seedsId, QStringLiteral("Seeds"), QStringLiteral("unknown-colour"))}),
    };
    return data;
}

QJsonObject message(const QString &type, const QJsonObject &fields = {}, const QJsonValue &id = QStringLiteral("7"))
{
    QJsonObject result = fields;
    result.insert(QStringLiteral("type"), type);
    result.insert(QStringLiteral("id"), id);
    return result;
}

QJsonObject page(const QString &url, const QString &title = {})
{
    QJsonObject entry{{QStringLiteral("url"), url}};
    if (!title.isNull())
        entry.insert(QStringLiteral("title"), title);
    return entry;
}

QJsonObject addItems(const QJsonObject &target, const QJsonArray &items)
{
    return message(QStringLiteral("addItems"),
                   QJsonObject{{QStringLiteral("target"), target}, {QStringLiteral("items"), items}});
}

QJsonObject inboxTarget(const QString &suggestedName = {})
{
    QJsonObject target{{QStringLiteral("inbox"), true}};
    if (!suggestedName.isNull())
        target.insert(QStringLiteral("suggestedName"), suggestedName);
    return target;
}

QJsonObject tabGroupTarget(const QString &id) { return QJsonObject{{QStringLiteral("tabGroupId"), id}}; }

QJsonObject newTabGroupTarget(const QString &taskId, const QJsonValue &name, const QJsonValue &colour)
{
    QJsonObject newTabGroup{{QStringLiteral("taskId"), taskId}};
    if (!name.isUndefined())
        newTabGroup.insert(QStringLiteral("name"), name);
    if (!colour.isUndefined())
        newTabGroup.insert(QStringLiteral("colour"), colour);
    return QJsonObject{{QStringLiteral("newTabGroup"), newTabGroup}};
}

QString code(const QJsonObject &answer) { return answer.value(QStringLiteral("code")).toString(); }

QStringList itemIds(const TabGroup *tabGroup)
{
    QStringList ids;
    if (tabGroup) {
        for (const Item &entry : tabGroup->items)
            ids << entry.id;
    }
    return ids;
}

QStringList tabGroupIds(const Task *owner)
{
    QStringList ids;
    if (owner) {
        for (const TabGroup &entry : owner->tabGroups)
            ids << entry.id;
    }
    return ids;
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(content) == content.size();
}

bool hasProblem(const Store &store, const QString &file)
{
    for (const LoadProblem &problem : store.problems()) {
        if (problem.file == file)
            return true;
    }
    return false;
}

constexpr int kTimeout = 5000;

} // namespace

class TestProtocol : public QObject {
    Q_OBJECT

    QTemporaryDir dir;
    QString workspaceDir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<Model> model;
    std::unique_ptr<ProtocolHandler> handler;
    ConnectionInfo connection;
    int settingsCount = 0;

    QJsonObject handle(const QJsonObject &request) { return handler->handle(request, connection); }

    // An error answer to the request of id "7" with code.
    void verifyError(const QJsonObject &answer, const char *expected)
    {
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("error"));
        QCOMPARE(answer.value(QStringLiteral("replyTo")).toString(), QStringLiteral("7"));
        QCOMPARE(code(answer), QLatin1String(expected));
        QVERIFY(!answer.value(QStringLiteral("message")).toString().isEmpty());
    }

    QJsonObject findPages(const QJsonArray &urls)
    {
        return handle(message(QStringLiteral("findPages"), {{QStringLiteral("urls"), urls}}));
    }

    // Adds a web item with the address to the tab group of the task.
    // The new item's id.
    QString addSaved(const QString &taskId, const QString &tabGroupId, const QString &url)
    {
        Item saved = item(edits::newId(), QStringLiteral("Saved"));
        saved.config.insert(QStringLiteral("url"), url);
        const Task *owner = model->task(taskId);
        if (!owner)
            return {};
        model->setTask(edits::insertItem(*owner, tabGroupId, saved, -1));
        return saved.id;
    }

    // The new entry's id.
    QString addInbox(const QString &url)
    {
        InboxEntry entry;
        entry.id = edits::newId();
        entry.item = item(edits::newId(), QStringLiteral("Inbox"));
        entry.item.config.insert(QStringLiteral("url"), url);
        model->setInboxEntry(entry);
        return entry.id;
    }

    static QJsonObject placeJson(const QString &tabGroupId, const QString &name, const QStringList &path,
                                 const QString &itemId)
    {
        return QJsonObject{{QStringLiteral("tabGroupId"), tabGroupId},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("path"), QJsonArray::fromStringList(path)},
                           {QStringLiteral("itemId"), itemId}};
    }

private slots:
    void init()
    {
        QVERIFY(dir.isValid());
        workspaceDir = dir.filePath(QStringLiteral("workspace"));
        // A new file for each test, since QSettings caches files it read.
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings-%1.ini").arg(++settingsCount)));
        model = std::make_unique<Model>();
        model->reset(fixture());
        handler = std::make_unique<ProtocolHandler>(*model, *settings);
        handler->setWorkspaceDir(workspaceDir);
        connection = ConnectionInfo();
    }

    void cleanup()
    {
        handler.reset();
        model.reset();
        settings.reset();
    }

    void errorReplyShape()
    {
        const QJsonObject answer = protocol::errorReply(QStringLiteral("3"), QStringLiteral("readOnly"),
                                                        QStringLiteral("Nope."));
        QCOMPARE(answer, (QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                                      {QStringLiteral("replyTo"), QStringLiteral("3")},
                                      {QStringLiteral("code"), QStringLiteral("readOnly")},
                                      {QStringLiteral("message"), QStringLiteral("Nope.")}}));
    }

    // Events and answers to the app's requests get no answer.
    void notRequests()
    {
        QVERIFY(handle(QJsonObject{{QStringLiteral("type"), QStringLiteral("listDestinations")}}).isEmpty());
        QVERIFY(handle(QJsonObject{{QStringLiteral("type"), QStringLiteral("openTabs")},
                                   {QStringLiteral("replyTo"), QStringLiteral("app-1")},
                                   {QStringLiteral("opened"), 2}})
                    .isEmpty());
        QVERIFY(handle(QJsonObject{{QStringLiteral("type"), QStringLiteral("error")},
                                   {QStringLiteral("replyTo"), QStringLiteral("app-2")},
                                   {QStringLiteral("id"), QStringLiteral("x")}})
                    .isEmpty());
        QVERIFY(handle(QJsonObject{}).isEmpty());
    }

    void badRequests()
    {
        // No type, or a type that is not text.
        verifyError(handle(QJsonObject{{QStringLiteral("id"), QStringLiteral("7")}}), protocol::kBadRequest);
        verifyError(handle(QJsonObject{{QStringLiteral("id"), QStringLiteral("7")}, {QStringLiteral("type"), 3}}),
                    protocol::kBadRequest);
        // An id that is neither text nor a number is still echoed.
        const QJsonObject objectId = handle(message(QStringLiteral("startApp"), {}, QJsonObject{{QStringLiteral("a"), 1}}));
        QCOMPARE(code(objectId), QLatin1String(protocol::kBadRequest));
        QCOMPARE(objectId.value(QStringLiteral("replyTo")), QJsonValue(QJsonObject{{QStringLiteral("a"), 1}}));

        // hello's fields.
        verifyError(handle(message(QStringLiteral("hello"))), protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), QStringLiteral("1")}})),
                    protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("hello"),
                                   {{QStringLiteral("protocol"), 1}, {QStringLiteral("extensionVersion"), 1}})),
                    protocol::kBadRequest);
        QVERIFY(!connection.helloDone);

        // addItems' fields.
        const QJsonArray one{page(QStringLiteral("https://example.com/"))};
        verifyError(handle(message(QStringLiteral("addItems"), {{QStringLiteral("items"), one}})), protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("addItems"), {{QStringLiteral("target"), inboxTarget()}})),
                    protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("addItems"),
                                   {{QStringLiteral("target"), inboxTarget()}, {QStringLiteral("items"), page({})}})),
                    protocol::kBadRequest);
        verifyError(handle(addItems(QJsonObject{{QStringLiteral("somewhere"), true}}, one)), protocol::kBadRequest);
        verifyError(handle(addItems(QJsonObject{{QStringLiteral("inbox"), false}}, one)), protocol::kBadRequest);
        verifyError(handle(addItems(QJsonObject{{QStringLiteral("inbox"), true}, {QStringLiteral("suggestedName"), 5}}, one)),
                    protocol::kBadRequest);
        verifyError(handle(addItems(QJsonObject{{QStringLiteral("tabGroupId"), 5}}, one)), protocol::kBadRequest);
        verifyError(handle(addItems(QJsonObject{{QStringLiteral("newTabGroup"), QJsonObject{}}}, one)),
                    protocol::kBadRequest);
        verifyError(handle(addItems(newTabGroupTarget(loginId, 5, QStringLiteral("blue")), one)), protocol::kBadRequest);
        verifyError(handle(addItems(newTabGroupTarget(loginId, QStringLiteral("X"), 5), one)), protocol::kBadRequest);

        // openInApp's fields.
        verifyError(handle(message(QStringLiteral("openInApp"))), protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), 1}})),
                    protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("openInApp"),
                                   {{QStringLiteral("tabGroupId"), docsId}, {QStringLiteral("itemId"), 1}})),
                    protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("openInApp"),
                                   {{QStringLiteral("inbox"), true}, {QStringLiteral("entryId"), 1}})),
                    protocol::kBadRequest);

        // Nothing changed.
        QVERIFY(model->inboxEntries().empty());
        QCOMPARE(itemIds(model->tabGroup(docsId)), (QStringList{itemA, itemB}));
        QCOMPARE(tabGroupIds(model->task(loginId)), (QStringList{docsId, reviewId}));
    }

    void unknownType()
    {
        verifyError(handle(message(QStringLiteral("deleteEverything"))), protocol::kUnknownType);
    }

    void numberIdsAreEchoed()
    {
        const QJsonObject answer = handle(message(QStringLiteral("startApp"), {}, 12));
        QCOMPARE(answer.value(QStringLiteral("replyTo")), QJsonValue(12));
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("startApp"));
    }

    void helloWithWorkspace()
    {
        const QJsonObject answer = handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), 1},
                                                                            {QStringLiteral("extensionVersion"),
                                                                             QStringLiteral("0.1.0")}}));
        QCOMPARE(answer, (QJsonObject{
                             {QStringLiteral("type"), QStringLiteral("hello")},
                             {QStringLiteral("replyTo"), QStringLiteral("7")},
                             {QStringLiteral("protocol"), 1},
                             {QStringLiteral("appVersion"), QStringLiteral(MP_VERSION)},
                             {QStringLiteral("workspace"),
                              QJsonObject{{QStringLiteral("id"), QStringLiteral("10000000-0000-4000-8000-000000000001")},
                                          {QStringLiteral("name"), QStringLiteral("Office")}}},
                         }));
        QVERIFY(connection.helloDone);
        QCOMPARE(connection.protocol, 1);
        QCOMPARE(connection.extensionVersion, QStringLiteral("0.1.0"));
        QVERIFY(!connection.mismatch());
    }

    void helloWithoutWorkspace()
    {
        model->reset(ModelData());
        const QJsonObject answer = handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), 1}}));
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("hello"));
        QVERIFY(answer.contains(QStringLiteral("workspace")));
        QVERIFY(answer.value(QStringLiteral("workspace")).isNull());
        QVERIFY(connection.extensionVersion.isEmpty());
    }

    void protocolMismatch()
    {
        // Requests before hello are answered as usual.
        QCOMPARE(handle(message(QStringLiteral("startApp"))).value(QStringLiteral("running")), QJsonValue(true));

        const QJsonObject answer = handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), 2},
                                                                            {QStringLiteral("extensionVersion"),
                                                                             QStringLiteral("9.0.0")}}));
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("hello"));
        QCOMPARE(answer.value(QStringLiteral("protocol")), QJsonValue(1));
        QVERIFY(connection.mismatch());

        verifyError(handle(message(QStringLiteral("listDestinations"))), protocol::kProtocolMismatch);
        verifyError(handle(addItems(inboxTarget(), {page(QStringLiteral("https://example.com/"))})),
                    protocol::kProtocolMismatch);
        verifyError(handle(message(QStringLiteral("startApp"))), protocol::kProtocolMismatch);
        verifyError(handle(message(QStringLiteral("whatever"))), protocol::kProtocolMismatch);
        QVERIFY(model->inboxEntries().empty());

        // A later hello with the app's protocol ends it.
        handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), 1}}));
        QVERIFY(!connection.mismatch());
        QCOMPARE(handle(message(QStringLiteral("listDestinations"))).value(QStringLiteral("type")).toString(),
                 QStringLiteral("listDestinations"));
    }

    void listDestinations()
    {
        const QJsonObject answer = handle(message(QStringLiteral("listDestinations")));
        const auto tabGroupJson = [](const QString &id, const QString &name, const QString &colour) {
            return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("colour"), colour}};
        };
        const auto taskJson = [](const QString &id, const QString &name, const QJsonArray &tabGroups) {
            return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("tabGroups"), tabGroups}};
        };
        const auto projectJson = [](const QString &id, const QString &name, const QJsonArray &tasks) {
            return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("tasks"), tasks}};
        };
        const auto groupJson = [](const QString &id, const QString &name, const QString &colour,
                                  const QJsonArray &projects) {
            return QJsonObject{{QStringLiteral("id"), id},
                               {QStringLiteral("name"), name},
                               {QStringLiteral("colour"), colour},
                               {QStringLiteral("projects"), projects}};
        };
        const QJsonArray expected{
            groupJson(workId, QStringLiteral("Work"), QStringLiteral("#123456"),
                      {projectJson(backendId, QStringLiteral("Backend"),
                                   {taskJson(loginId, QStringLiteral("Login"),
                                             {tabGroupJson(docsId, QStringLiteral("Docs"), QStringLiteral("blue")),
                                              tabGroupJson(reviewId, QStringLiteral("Review"), QStringLiteral("red"))})}),
                       projectJson(frontendId, QStringLiteral("Frontend"),
                                   {taskJson(apiId, QStringLiteral("API"), {}),
                                    taskJson(buttonId, QStringLiteral("Button"), {})})}),
            groupJson(alphaId, QStringLiteral("alpha"), groupcolours::fallback(alphaId), {}),
            groupJson(homeId, QStringLiteral("Home"), groupcolours::fallback(homeId),
                      {projectJson(gardenId, QStringLiteral("Garden"),
                                   {taskJson(plantsId, QStringLiteral("Plants"),
                                             {tabGroupJson(seedsId, QStringLiteral("Seeds"),
                                                           QStringLiteral("unknown-colour"))})})}),
        };
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("listDestinations"));
        QCOMPARE(answer.value(QStringLiteral("replyTo")).toString(), QStringLiteral("7"));
        QCOMPARE(answer.value(QStringLiteral("groups")).toArray(), expected);
        QCOMPARE(answer.value(QStringLiteral("recent")).toArray(), QJsonArray());
    }

    // Only ids of tab groups in the tree, most recent first.
    void listDestinationsFiltersRecent()
    {
        for (const QString &id : {docsId, shippedId, goneId, unknownId, specId, seedsId})
            settings->addRecentDestination(workspaceDir, id);
        const QJsonObject answer = handle(message(QStringLiteral("listDestinations")));
        QCOMPARE(answer.value(QStringLiteral("recent")).toArray(), (QJsonArray{seedsId, docsId}));
    }

    void listDestinationsWithoutWorkspace()
    {
        model->reset(ModelData());
        settings->addRecentDestination(workspaceDir, docsId);
        const QJsonObject answer = handle(message(QStringLiteral("listDestinations")));
        QCOMPARE(answer.value(QStringLiteral("groups")).toArray(), QJsonArray());
        QCOMPARE(answer.value(QStringLiteral("recent")).toArray(), QJsonArray());
    }

    void addItemsToInbox()
    {
        const QString longTitle(protocol::kMaxTitleLength + 20, QLatin1Char('x'));
        const QJsonArray items{
            page(QStringLiteral("https://one.example/a?b=1"), QStringLiteral("  One  ")),
            page(QStringLiteral("ftp://files.example/"), QStringLiteral("FTP")),
            page(QStringLiteral("HTTP://two.example/"), QString()),
            page(QStringLiteral("javascript:alert(1)"), QStringLiteral("JS")),
            QJsonObject{{QStringLiteral("title"), QStringLiteral("No address")}},
            QStringLiteral("https://not-an-object.example/"),
            QJsonObject{{QStringLiteral("url"), 5}},
            page(QStringLiteral("http://three.example/"), longTitle),
            page(QStringLiteral("https:///no-host"), QStringLiteral("No host")),
            page(QStringLiteral("chrome://settings"), QStringLiteral("Settings")),
            page(QStringLiteral("https://four.example/"), QStringLiteral("   ")),
        };
        const QJsonObject answer = handle(addItems(inboxTarget(QStringLiteral("Research")), items));
        QCOMPARE(answer, (QJsonObject{{QStringLiteral("type"), QStringLiteral("addItems")},
                                      {QStringLiteral("replyTo"), QStringLiteral("7")},
                                      {QStringLiteral("inbox"), true},
                                      {QStringLiteral("added"), 4},
                                      {QStringLiteral("skipped"), 7}}));

        const std::vector<const InboxEntry *> entries = model->inboxEntries();
        QCOMPARE(entries.size(), std::size_t(4));
        QStringList urls;
        QStringList titles;
        for (const InboxEntry *entry : entries) {
            QCOMPARE(entry->suggestedName, QStringLiteral("Research"));
            QCOMPARE(entry->item.kind, QStringLiteral("web"));
            // Only an entry without a title follows its page's title.
            const bool untitled = entry->item.title.endsWith(QLatin1String(".example"));
            QCOMPARE(entry->item.titleFromPage, untitled);
            QCOMPARE(entry->item.source, QStringLiteral("extension"));
            QVERIFY(!entry->item.addedAt.isEmpty());
            QVERIFY(!entry->item.id.isEmpty());
            QVERIFY(!entry->id.isEmpty());
            QCOMPARE(entry->item.config.keys(), QStringList{QStringLiteral("url")});
            urls << entry->item.config.value(QStringLiteral("url")).toString();
            titles << entry->item.title;
        }
        // Entries are sorted by addedAt, then id, so compare as sets.
        urls.sort();
        titles.sort();
        QCOMPARE(urls, (QStringList{QStringLiteral("http://three.example/"), QStringLiteral("http://two.example/"),
                                    QStringLiteral("https://four.example/"), QStringLiteral("https://one.example/a?b=1")}));
        QCOMPARE(titles, (QStringList{QStringLiteral("One"), QStringLiteral("four.example"), QStringLiteral("two.example"),
                                      QString(protocol::kMaxTitleLength, QLatin1Char('x'))}));
        // The Inbox records no recent destination.
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
    }

    // Chrome leaves "{", "}", "|" and "^" unencoded in queries and paths,
    // and a stray "%" may appear. Such addresses are kept, encoded; one
    // longer than 64 KiB is skipped.
    void addItemsKeepsLooseAddresses()
    {
        const QString longUrl = QStringLiteral("https://long.example/?q=") + QString(64 * 1024, QLatin1Char('a'));
        const QJsonArray items{
            page(QStringLiteral("https://example.com/search?q={foo}"), QStringLiteral("Braces")),
            page(QStringLiteral("https://grafana.example/d/x?var-a=a|b"), QStringLiteral("Pipe")),
            page(QStringLiteral("https://example.com/a|b^c"), QStringLiteral("Path")),
            page(QStringLiteral("https://example.com/x?q=a%zz"), QStringLiteral("Percent")),
            page(longUrl, QStringLiteral("Long")),
        };
        const QJsonObject answer = handle(addItems(inboxTarget(), items));
        QCOMPARE(answer.value(QStringLiteral("added")), QJsonValue(4));
        QCOMPARE(answer.value(QStringLiteral("skipped")), QJsonValue(1));
        for (const InboxEntry *entry : model->inboxEntries()) {
            const QUrl url(entry->item.config.value(QStringLiteral("url")).toString());
            QVERIFY2(url.isValid(), qPrintable(url.toString()));
            QVERIFY(url.host().endsWith(QLatin1String("example")) || url.host().endsWith(QLatin1String(".com")));
        }
    }

    void addItemsToInboxWithoutSuggestedName()
    {
        // Inbox entries have no row of their own in the sidebar.
        QSignalSpy added(handler.get(), &ProtocolHandler::itemsAdded);
        handle(addItems(inboxTarget(), {page(QStringLiteral("https://one.example/"), QStringLiteral("One"))}));
        handle(addItems(inboxTarget(QStringLiteral("  ")), {page(QStringLiteral("https://two.example/"), QStringLiteral("Two"))}));
        const QString longName(protocol::kMaxTitleLength + 1, QLatin1Char('n'));
        handle(addItems(inboxTarget(longName), {page(QStringLiteral("https://three.example/"), QStringLiteral("Three"))}));
        const std::vector<const InboxEntry *> entries = model->inboxEntries();
        QCOMPARE(entries.size(), std::size_t(3));
        QStringList names;
        for (const InboxEntry *entry : entries)
            names << entry->suggestedName;
        names.sort();
        QCOMPARE(names, (QStringList{QString(), QString(), QString(protocol::kMaxTitleLength, QLatin1Char('n'))}));
        QCOMPARE(added.count(), 0);
    }

    void addNothingToInbox()
    {
        const QJsonObject answer = handle(addItems(inboxTarget(), {page(QStringLiteral("file:///etc/hosts"))}));
        QCOMPARE(answer.value(QStringLiteral("inbox")), QJsonValue(true));
        QCOMPARE(answer.value(QStringLiteral("added")), QJsonValue(0));
        QCOMPARE(answer.value(QStringLiteral("skipped")), QJsonValue(1));
        QVERIFY(model->inboxEntries().empty());
        QCOMPARE(handle(addItems(inboxTarget(), {})).value(QStringLiteral("added")), QJsonValue(0));
        QVERIFY(model->inboxEntries().empty());
    }

    void addItemsToTabGroup()
    {
        QSignalSpy changed(model.get(), &Model::taskChanged);
        QSignalSpy added(handler.get(), &ProtocolHandler::itemsAdded);
        settings->addRecentDestination(workspaceDir, seedsId);
        const QJsonObject answer =
            handle(addItems(tabGroupTarget(docsId), {page(QStringLiteral("https://c.example/"), QStringLiteral("C")),
                                                     page(QStringLiteral("mailto:x@example.com")),
                                                     page(QStringLiteral("https://d.example/"), QStringLiteral("D"))}));
        const TabGroup *docs = model->tabGroup(docsId);
        QVERIFY(docs);
        QCOMPARE(docs->items.size(), std::size_t(4));
        const QString c = docs->items[2].id;
        const QString d = docs->items[3].id;
        QCOMPARE(answer, (QJsonObject{{QStringLiteral("type"), QStringLiteral("addItems")},
                                      {QStringLiteral("replyTo"), QStringLiteral("7")},
                                      {QStringLiteral("tabGroupId"), docsId},
                                      {QStringLiteral("itemIds"), QJsonArray{c, d}},
                                      {QStringLiteral("added"), 2},
                                      {QStringLiteral("skipped"), 1}}));
        // The sidebar shows the new items' rows.
        QCOMPARE(added.count(), 1);
        QCOMPARE(added.at(0).at(0).toString(), docsId);
        QCOMPARE(added.at(0).at(1).toStringList(), (QStringList{c, d}));
        QCOMPARE(docs->items[0].id, itemA);
        QCOMPARE(docs->items[1].id, itemB);
        QCOMPARE(docs->items[2].title, QStringLiteral("C"));
        QCOMPARE(docs->items[2].config.value(QStringLiteral("url")).toString(), QStringLiteral("https://c.example/"));
        QCOMPARE(docs->items[2].source, QStringLiteral("extension"));
        QVERIFY(!docs->items[2].titleFromPage); // the title came with the tab
        QCOMPARE(docs->items[3].title, QStringLiteral("D"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toString(), loginId);
        QCOMPARE(settings->recentDestinations(workspaceDir), (QStringList{docsId, seedsId}));
        QVERIFY(model->inboxEntries().empty());
    }

    // A done task's tab group still takes pages; only a new tab group needs
    // an active task.
    void addItemsToTabGroupOfClosedTask()
    {
        const QJsonObject answer =
            handle(addItems(tabGroupTarget(shippedId), {page(QStringLiteral("https://c.example/"), QStringLiteral("C"))}));
        QCOMPARE(answer.value(QStringLiteral("tabGroupId")).toString(), shippedId);
        QCOMPARE(model->tabGroup(shippedId)->items.size(), std::size_t(1));
    }

    void unknownTabGroups()
    {
        const QJsonArray one{page(QStringLiteral("https://c.example/"), QStringLiteral("C"))};
        for (const QString &id : {unknownId, goneId, specId, QString()}) {
            verifyError(handle(addItems(tabGroupTarget(id), one)), protocol::kUnknownTabGroup);
        }
        QVERIFY(model->tabGroup(goneId)->items.empty());
        QVERIFY(model->tabGroup(specId)->items.empty());
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
    }

    void addItemsToNewTabGroup()
    {
        const QJsonObject answer = handle(addItems(newTabGroupTarget(loginId, QStringLiteral(" Review MR 13500 "),
                                                                     QStringLiteral("purple")),
                                                   {page(QStringLiteral("https://c.example/"), QStringLiteral("C")),
                                                    page(QStringLiteral("https://d.example/"), QStringLiteral("D")),
                                                    page(QStringLiteral("about:blank"))}));
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("addItems"));
        QCOMPARE(answer.value(QStringLiteral("added")), QJsonValue(2));
        QCOMPARE(answer.value(QStringLiteral("skipped")), QJsonValue(1));
        QVERIFY(!answer.contains(QStringLiteral("inbox")));
        const QString newId = answer.value(QStringLiteral("tabGroupId")).toString();
        QCOMPARE(tabGroupIds(model->task(loginId)), (QStringList{docsId, reviewId, newId}));
        const TabGroup *made = model->tabGroup(newId);
        QVERIFY(made);
        QCOMPARE(made->name, QStringLiteral("Review MR 13500"));
        QCOMPARE(made->colour, QStringLiteral("purple"));
        QCOMPARE(made->items.size(), std::size_t(2));
        QCOMPARE(made->items[0].title, QStringLiteral("C"));
        QCOMPARE(made->items[1].title, QStringLiteral("D"));
        QCOMPARE(made->items[1].source, QStringLiteral("extension"));
        QCOMPARE(answer.value(QStringLiteral("itemIds")).toArray(), (QJsonArray{made->items[0].id, made->items[1].id}));
        QCOMPARE(settings->recentDestinations(workspaceDir), QStringList{newId});
    }

    void newTabGroupNamesAndColours_data()
    {
        QTest::addColumn<QJsonValue>("name");
        QTest::addColumn<QJsonValue>("colour");
        QTest::addColumn<QString>("expectedName");
        QTest::addColumn<QString>("expectedColour");
        const QString longName = QString(protocol::kMaxTitleLength, QLatin1Char('n')) + QStringLiteral("cut");
        QTest::newRow("no name or colour") << QJsonValue(QJsonValue::Undefined) << QJsonValue(QJsonValue::Undefined)
                                           << QStringLiteral("New Tab Group") << QStringLiteral("grey");
        QTest::newRow("empty name") << QJsonValue(QStringLiteral("  ")) << QJsonValue(QStringLiteral("cyan"))
                                    << QStringLiteral("New Tab Group") << QStringLiteral("cyan");
        QTest::newRow("unknown colour") << QJsonValue(QStringLiteral("Mine")) << QJsonValue(QStringLiteral("magenta"))
                                        << QStringLiteral("Mine") << QStringLiteral("grey");
        QTest::newRow("hex colour") << QJsonValue(QStringLiteral("Mine")) << QJsonValue(QStringLiteral("#ff0000"))
                                    << QStringLiteral("Mine") << QStringLiteral("grey");
        QTest::newRow("null fields") << QJsonValue(QJsonValue::Null) << QJsonValue(QJsonValue::Null)
                                     << QStringLiteral("New Tab Group") << QStringLiteral("grey");
        QTest::newRow("long name") << QJsonValue(longName) << QJsonValue(QStringLiteral("orange"))
                                   << QString(protocol::kMaxTitleLength, QLatin1Char('n')) << QStringLiteral("orange");
    }

    void newTabGroupNamesAndColours()
    {
        QFETCH(QJsonValue, name);
        QFETCH(QJsonValue, colour);
        QFETCH(QString, expectedName);
        QFETCH(QString, expectedColour);
        const QJsonObject answer =
            handle(addItems(newTabGroupTarget(apiId, name, colour), {page(QStringLiteral("https://c.example/"))}));
        const TabGroup *made = model->tabGroup(answer.value(QStringLiteral("tabGroupId")).toString());
        QVERIFY(made);
        QCOMPARE(made->name, expectedName);
        QCOMPARE(made->colour, expectedColour);
        // An empty title becomes the address's host.
        QCOMPARE(made->items.at(0).title, QStringLiteral("c.example"));
    }

    // A request with no item left still makes the new tab group.
    void newTabGroupWithoutItems()
    {
        QSignalSpy added(handler.get(), &ProtocolHandler::itemsAdded);
        const QJsonObject answer = handle(addItems(newTabGroupTarget(buttonId, QStringLiteral("Empty"), QStringLiteral("red")),
                                                   {page(QStringLiteral("file:///x"))}));
        QCOMPARE(answer.value(QStringLiteral("added")), QJsonValue(0));
        QCOMPARE(answer.value(QStringLiteral("skipped")), QJsonValue(1));
        const QString id = answer.value(QStringLiteral("tabGroupId")).toString();
        QCOMPARE(tabGroupIds(model->task(buttonId)), QStringList{id});
        QVERIFY(model->tabGroup(id)->items.empty());
        QCOMPARE(answer.value(QStringLiteral("itemIds")).toArray(), QJsonArray{});
        QCOMPARE(added.count(), 0);
        QCOMPARE(settings->recentDestinations(workspaceDir), QStringList{id});
    }

    void unknownTasks()
    {
        const QJsonArray one{page(QStringLiteral("https://c.example/"), QStringLiteral("C"))};
        // Unknown, done, archived, trashed, and in a trashed project.
        for (const QString &id : {unknownId, deployId, cacheId, legacyId, oldTaskId}) {
            verifyError(handle(addItems(newTabGroupTarget(id, QStringLiteral("X"), QStringLiteral("blue")), one)),
                        protocol::kUnknownTask);
        }
        QCOMPARE(tabGroupIds(model->task(deployId)), QStringList{shippedId});
        QVERIFY(model->task(cacheId)->tabGroups.empty());
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
    }

    void itemLimit()
    {
        QJsonArray items;
        for (int i = 0; i < protocol::kMaxItems; ++i)
            items.append(page(QStringLiteral("https://example.com/%1").arg(i), QStringLiteral("P%1").arg(i)));
        QCOMPARE(handle(addItems(tabGroupTarget(reviewId), items)).value(QStringLiteral("added")),
                 QJsonValue(protocol::kMaxItems));
        QCOMPARE(model->tabGroup(reviewId)->items.size(), std::size_t(protocol::kMaxItems));

        items.append(page(QStringLiteral("https://example.com/last")));
        verifyError(handle(addItems(tabGroupTarget(seedsId), items)), protocol::kTooManyItems);
        verifyError(handle(addItems(inboxTarget(), items)), protocol::kTooManyItems);
        verifyError(handle(addItems(newTabGroupTarget(apiId, QStringLiteral("X"), QStringLiteral("blue")), items)),
                    protocol::kTooManyItems);
        QVERIFY(model->tabGroup(seedsId)->items.empty());
        QVERIFY(model->inboxEntries().empty());
        QVERIFY(model->task(apiId)->tabGroups.empty());
    }

    void noWorkspace()
    {
        model->reset(ModelData());
        const QJsonArray one{page(QStringLiteral("https://c.example/"), QStringLiteral("C"))};
        verifyError(handle(addItems(inboxTarget(), one)), protocol::kNoWorkspace);
        verifyError(handle(addItems(tabGroupTarget(docsId), one)), protocol::kNoWorkspace);
        verifyError(handle(addItems(newTabGroupTarget(loginId, QStringLiteral("X"), QStringLiteral("blue")), one)),
                    protocol::kNoWorkspace);
        verifyError(handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), docsId}})),
                    protocol::kNoWorkspace);
        QVERIFY(model->inboxEntries().empty());
    }

    // The sample opens read-only: the extension changes nothing in it.
    void readOnlySample()
    {
        Model sample;
        Store store(sample);
        QVERIFY(store.open(QStringLiteral(":/sample")).opened);
        QVERIFY(store.isReadOnly());
        ProtocolHandler sampleHandler(sample, *settings);
        sampleHandler.setStore(&store);
        const std::size_t inboxBefore = sample.inboxEntries().size();
        const QJsonArray one{page(QStringLiteral("https://c.example/"), QStringLiteral("C"))};

        ConnectionInfo info;
        const QJsonObject hello = sampleHandler.handle(message(QStringLiteral("hello"), {{QStringLiteral("protocol"), 1}}), info);
        QCOMPARE(hello.value(QStringLiteral("workspace")).toObject().value(QStringLiteral("id")).toString(),
                 sample.workspace().id);
        verifyError(sampleHandler.handle(addItems(inboxTarget(), one), info), protocol::kReadOnly);

        // A tab group and a task from the sample's tree.
        const QJsonArray groups =
            sampleHandler.handle(message(QStringLiteral("listDestinations")), info).value(QStringLiteral("groups")).toArray();
        QString taskId;
        QString tabGroupId;
        for (const QJsonValue &groupValue : groups) {
            for (const QJsonValue &projectValue : groupValue.toObject().value(QStringLiteral("projects")).toArray()) {
                for (const QJsonValue &taskValue : projectValue.toObject().value(QStringLiteral("tasks")).toArray()) {
                    const QJsonArray tabGroups = taskValue.toObject().value(QStringLiteral("tabGroups")).toArray();
                    if (taskId.isEmpty() && !tabGroups.isEmpty()) {
                        taskId = taskValue.toObject().value(QStringLiteral("id")).toString();
                        tabGroupId = tabGroups.at(0).toObject().value(QStringLiteral("id")).toString();
                    }
                }
            }
        }
        QVERIFY(!taskId.isEmpty());
        const std::size_t itemsBefore = sample.tabGroup(tabGroupId)->items.size();
        const std::size_t tabGroupsBefore = sample.task(taskId)->tabGroups.size();
        verifyError(sampleHandler.handle(addItems(tabGroupTarget(tabGroupId), one), info), protocol::kReadOnly);
        verifyError(sampleHandler.handle(
                        addItems(newTabGroupTarget(taskId, QStringLiteral("X"), QStringLiteral("blue")), one), info),
                    protocol::kReadOnly);
        QCOMPARE(sample.inboxEntries().size(), inboxBefore);
        QCOMPARE(sample.tabGroup(tabGroupId)->items.size(), itemsBefore);
        QCOMPARE(sample.task(taskId)->tabGroups.size(), tabGroupsBefore);
        QVERIFY(settings->recentDestinations(store.dir()).isEmpty());
    }

    // A task file written by a newer version cannot be changed; the others
    // can, and the recent destinations are kept under the store's folder.
    void refusedTaskFile()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        for (const auto &[relPath, json] : store::serialise(*model))
            QVERIFY(writeFile(QDir(folder.path()).filePath(relPath), store::toBytes(json)));
        Model loaded;
        Store store(loaded);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        QVERIFY(!store.isReadOnly());
        ProtocolHandler storeHandler(loaded, *settings);
        storeHandler.setStore(&store);
        storeHandler.setWorkspaceDir(workspaceDir);   // ignored with a store

        const QString loginFile = store::taskPath(loginId);
        QVERIFY(writeFile(folder.filePath(loginFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","projectId":"%2","title":"Login"})")
                              .arg(loginId, backendId)
                              .toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, loginFile), kTimeout);
        QVERIFY(loaded.task(loginId));

        ConnectionInfo info;
        const QJsonArray one{page(QStringLiteral("https://c.example/"), QStringLiteral("C"))};
        verifyError(storeHandler.handle(addItems(tabGroupTarget(docsId), one), info), protocol::kReadOnly);
        verifyError(storeHandler.handle(
                        addItems(newTabGroupTarget(loginId, QStringLiteral("X"), QStringLiteral("blue")), one), info),
                    protocol::kReadOnly);
        QCOMPARE(itemIds(loaded.tabGroup(docsId)), (QStringList{itemA, itemB}));
        QCOMPARE(tabGroupIds(loaded.task(loginId)), (QStringList{docsId, reviewId}));

        // Plants' file can be changed, and so can the Inbox.
        QCOMPARE(storeHandler.handle(addItems(tabGroupTarget(seedsId), one), info).value(QStringLiteral("added")),
                 QJsonValue(1));
        QCOMPARE(storeHandler.handle(addItems(inboxTarget(), one), info).value(QStringLiteral("added")), QJsonValue(1));
        QCOMPARE(loaded.tabGroup(seedsId)->items.size(), std::size_t(1));
        QCOMPARE(loaded.inboxEntries().size(), std::size_t(1));
        QCOMPARE(settings->recentDestinations(store.dir()), QStringList{seedsId});
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
        store.close();
    }

    void openInApp()
    {
        QSignalSpy requested(handler.get(), &ProtocolHandler::openInAppRequested);
        const QJsonObject answer = handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), docsId}}));
        QCOMPARE(answer, (QJsonObject{{QStringLiteral("type"), QStringLiteral("openInApp")},
                                      {QStringLiteral("replyTo"), QStringLiteral("7")}}));
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), docsId);
        QCOMPARE(requested.at(0).at(1).toString(), QString());

        // At an item it holds; an item of another tab group is left out.
        handle(message(QStringLiteral("openInApp"),
                       {{QStringLiteral("tabGroupId"), docsId}, {QStringLiteral("itemId"), itemA}}));
        QCOMPARE(requested.at(1).at(1).toString(), itemA);
        handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), docsId},
                                                     {QStringLiteral("itemId"), QStringLiteral("nothing")}}));
        QCOMPARE(requested.at(2).at(1).toString(), QString());
        requested.clear();
        handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), docsId}}));

        // A closed task's tab group opens too.
        handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), shippedId}}));
        QCOMPARE(requested.count(), 2);

        for (const QString &id : {unknownId, goneId, specId}) {
            verifyError(handle(message(QStringLiteral("openInApp"), {{QStringLiteral("tabGroupId"), id}})),
                        protocol::kUnknownTabGroup);
        }
        QCOMPARE(requested.count(), 2);
    }

    // openInApp with inbox shows the Inbox, with a known entry selected.
    void openInboxInApp()
    {
        QSignalSpy requested(handler.get(), &ProtocolHandler::openInboxRequested);
        const QString entry = addInbox(QStringLiteral("https://inbox.example/"));
        const QJsonObject answer = handle(
            message(QStringLiteral("openInApp"), {{QStringLiteral("inbox"), true}, {QStringLiteral("entryId"), entry}}));
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("openInApp"));
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), entry);
        handle(message(QStringLiteral("openInApp"),
                       {{QStringLiteral("inbox"), true}, {QStringLiteral("entryId"), QStringLiteral("nothing")}}));
        handle(message(QStringLiteral("openInApp"), {{QStringLiteral("inbox"), true}}));
        QCOMPARE(requested.count(), 3);
        QCOMPARE(requested.at(1).at(0).toString(), QString());
        QCOMPARE(requested.at(2).at(0).toString(), QString());
    }

    // Each address gets the places that hold it, in the tree's order, with
    // the Inbox last. Closed tasks count; the trash does not.
    void findPagesNamesPlaces()
    {
        const QString shared = QStringLiteral("https://shared.example/page");
        const QString inReview = addSaved(loginId, reviewId, shared);
        addSaved(loginId, reviewId, shared);   // twice in one tab group: named once, with the first
        const QString inShipped = addSaved(deployId, shippedId, shared);
        addSaved(legacyId, goneId, shared);    // a task in the trash
        addSaved(oldTaskId, specId, shared);   // a task of a project in the trash
        const QString inSeeds = addSaved(plantsId, seedsId, shared);
        const QString firstEntry = addInbox(shared);
        const QString secondEntry = addInbox(shared);   // the Inbox is named once, with the first
        // Entries of one second are ordered by their random ids.
        QString entry;
        for (const InboxEntry *inboxEntry : model->inboxEntries()) {
            if (inboxEntry->id == firstEntry || inboxEntry->id == secondEntry) {
                entry = inboxEntry->id;
                break;
            }
        }

        const QJsonObject answer = findPages({QStringLiteral("https://example.com/A"), shared,
                                              QStringLiteral("https://nowhere.example/"), QStringLiteral("chrome://settings"),
                                              5});
        QCOMPARE(answer.value(QStringLiteral("type")).toString(), QStringLiteral("findPages"));
        QCOMPARE(answer.value(QStringLiteral("replyTo")).toString(), QStringLiteral("7"));
        const QStringList login{QStringLiteral("Work"), QStringLiteral("Backend"), QStringLiteral("Login")};
        const QJsonArray expected{
            QJsonArray{placeJson(docsId, QStringLiteral("Docs"), login, itemA)},
            QJsonArray{placeJson(reviewId, QStringLiteral("Review"), login, inReview),
                       placeJson(shippedId, QStringLiteral("Shipped"),
                                 {QStringLiteral("Work"), QStringLiteral("Backend"), QStringLiteral("Deploy")}, inShipped),
                       placeJson(seedsId, QStringLiteral("Seeds"),
                                 {QStringLiteral("Home"), QStringLiteral("Garden"), QStringLiteral("Plants")}, inSeeds),
                       QJsonObject{{QStringLiteral("inbox"), true}, {QStringLiteral("entryId"), entry}}},
            QJsonArray(),
            QJsonArray(),
            QJsonArray(),
        };
        QCOMPARE(answer.value(QStringLiteral("found")).toArray(), expected);
    }

    // With one group chosen in the group filter, listDestinations and
    // findPages name only its places, and new Inbox entries take its group.
    // See docs/ui.md#group-filter.
    void groupFilterLimitsAnswers()
    {
        const QString shared = QStringLiteral("https://shared.example/page");
        addSaved(loginId, reviewId, shared);
        const QString inSeeds = addSaved(plantsId, seedsId, shared);
        addInbox(shared);
        settings->addRecentDestination(workspaceDir, docsId);
        settings->addRecentDestination(workspaceDir, seedsId);

        GroupFilter filter(*model);
        filter.setGroupId(homeId);
        handler->setGroupFilter(&filter);

        const QJsonObject destinations = handle(message(QStringLiteral("listDestinations")));
        const QJsonArray groups = destinations.value(QStringLiteral("groups")).toArray();
        QCOMPARE(groups.size(), 1);
        QCOMPARE(groups.at(0).toObject().value(QStringLiteral("id")).toString(), homeId);
        QCOMPARE(destinations.value(QStringLiteral("recent")).toArray(), QJsonArray{seedsId});

        // The Inbox entry belongs to no group, so only Seeds counts.
        const QJsonArray found = findPages({shared}).value(QStringLiteral("found")).toArray();
        QCOMPARE(found.at(0).toArray(),
                 (QJsonArray{placeJson(seedsId, QStringLiteral("Seeds"),
                                       {QStringLiteral("Home"), QStringLiteral("Garden"), QStringLiteral("Plants")},
                                       inSeeds)}));

        const std::size_t before = model->inboxEntries().size();
        handle(addItems(inboxTarget(), {page(QStringLiteral("https://new.example/"), QStringLiteral("New"))}));
        QCOMPARE(model->inboxEntries().size(), before + 1);
        bool tagged = false;
        for (const InboxEntry *entry : model->inboxEntries()) {
            if (entry->item.title == QStringLiteral("New"))
                tagged = entry->group == homeId;
        }
        QVERIFY(tagged);
        handler->setGroupFilter(nullptr);
    }

    // A trailing slash, an empty fragment, the host's case and the
    // encoding do not matter; the scheme, the query and a fragment do.
    void findPagesMatching_data()
    {
        QTest::addColumn<QString>("saved");
        QTest::addColumn<QString>("asked");
        QTest::addColumn<bool>("same");
        QTest::newRow("exact") << "https://a.example/x" << "https://a.example/x" << true;
        QTest::newRow("trailing slash") << "https://a.example/x/" << "https://a.example/x" << true;
        QTest::newRow("root") << "https://a.example" << "https://a.example/" << true;
        QTest::newRow("empty fragment") << "https://a.example/x#" << "https://a.example/x" << true;
        QTest::newRow("host case") << "https://A.Example/x" << "https://a.example/x" << true;
        QTest::newRow("encoding") << "https://a.example/a%20b" << "https://a.example/a b" << true;
        QTest::newRow("scheme") << "http://a.example/x" << "https://a.example/x" << false;
        QTest::newRow("query") << "https://a.example/x?a=1" << "https://a.example/x?a=2" << false;
        QTest::newRow("fragment") << "https://a.example/#/one" << "https://a.example/#/two" << false;
        QTest::newRow("path case") << "https://a.example/X" << "https://a.example/x" << false;
    }

    void findPagesMatching()
    {
        QFETCH(QString, saved);
        QFETCH(QString, asked);
        QFETCH(bool, same);
        addInbox(saved);
        const QJsonArray found = findPages({asked}).value(QStringLiteral("found")).toArray();
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.at(0).toArray().size(), same ? 1 : 0);
    }

    void findPagesErrors()
    {
        verifyError(handle(message(QStringLiteral("findPages"))), protocol::kBadRequest);
        verifyError(handle(message(QStringLiteral("findPages"), {{QStringLiteral("urls"), QStringLiteral("x")}})),
                    protocol::kBadRequest);

        QJsonArray tooMany;
        for (int i = 0; i <= protocol::kMaxItems; ++i)
            tooMany.append(QStringLiteral("https://a.example/%1").arg(i));
        verifyError(findPages(tooMany), protocol::kTooManyItems);
        tooMany.removeLast();
        QCOMPARE(findPages(tooMany).value(QStringLiteral("found")).toArray().size(), protocol::kMaxItems);

        model->reset(ModelData());
        verifyError(findPages({QStringLiteral("https://a.example/")}), protocol::kNoWorkspace);
    }

    void startApp()
    {
        QCOMPARE(handle(message(QStringLiteral("startApp"))),
                 (QJsonObject{{QStringLiteral("type"), QStringLiteral("startApp")},
                              {QStringLiteral("replyTo"), QStringLiteral("7")},
                              {QStringLiteral("running"), true}}));
    }
};

QTEST_GUILESS_MAIN(TestProtocol)
#include "tst_protocol.moc"
