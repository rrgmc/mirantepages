// Adapted from mirante-core tests/ui/tst_entity_actions.cpp.
//
// Tests EntityActions on a model built by hand, with its dialogs filled in
// through setExec and its questions answered through setConfirm: creating,
// editing and the task state; moves with beforeId, hidden and trashed
// siblings included; the trash; deleting for good; removing tab groups and
// items with and without Shift, and Undo; filing Inbox entries; a new tab
// group from entries with their suggested name; and the menus. Edits apply
// over the entity as it is after the dialog; destinations are checked again
// after the picker. With a real Store: commands that change two files do
// nothing when one cannot be changed, and the read-only sample takes commands.
// The commands of open tabs: adding items and pages, a blank page, Duplicate,
// configs and titles from pages, Open in Browser and Copy All Addresses, and
// a task file that cannot be changed stops them. Several sidebar rows of one
// kind: their removal, their move, their menus, and the items' page commands.
// Focus tab groups: creating, editing, moving and deleting them with Undo;
// adding and removing references; removals that drop references and Undo
// that brings them back, in the model and in the files; Add to Focus and the
// menus of the focus rows; and focus files that cannot be changed. The +
// menus' choices for each kind, and the workspace's plugin list: added,
// raised and removed, and left alone while plugins are off, without a
// store, for the read-only sample and when the workspace file cannot be
// changed.
#include "bridge/BrowserOpener.h"
#include "bridge/ExtensionLink.h"
#include "core/DeviceSettings.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "plugins/PluginLibrary.h"
#include "ui/DestinationPicker.h"
#include "ui/EntityActions.h"
#include "ui/FocusGroupDialog.h"
#include "ui/GroupDialog.h"
#include "ui/ItemDialog.h"
#include "ui/ItemIcons.h"
#include "ui/ProjectDialog.h"
#include "ui/TabGroupDialog.h"
#include "ui/TaskDialog.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>

using namespace mirantepages;

namespace {

const QString workId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString homeId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString backendId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString frontendId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString oldId = QStringLiteral("b0000000-0000-4000-8000-000000000003");
const QString gardenId = QStringLiteral("b0000000-0000-4000-8000-000000000004");
const QString loginId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString deployId = QStringLiteral("c0000000-0000-4000-8000-000000000002");
const QString cacheId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString apiId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString buttonId = QStringLiteral("c0000000-0000-4000-8000-000000000005");
const QString legacyId = QStringLiteral("c0000000-0000-4000-8000-000000000006");
const QString docsId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString reviewId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString specId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString itemA = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString itemB = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString itemC = QStringLiteral("e0000000-0000-4000-8000-000000000003");
const QString itemD = QStringLiteral("e0000000-0000-4000-8000-000000000004");
const QString itemE = QStringLiteral("e0000000-0000-4000-8000-000000000005");
const QString entry1 = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString entry2 = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString entry3 = QStringLiteral("f0000000-0000-4000-8000-000000000003");
const QString entryItem1 = QStringLiteral("f1000000-0000-4000-8000-000000000001");
const QString entryItem2 = QStringLiteral("f1000000-0000-4000-8000-000000000002");
const QString entryItem3 = QStringLiteral("f1000000-0000-4000-8000-000000000003");

const QString focus1 = QStringLiteral("90000000-0000-4000-8000-000000000001");
const QString focus2 = QStringLiteral("90000000-0000-4000-8000-000000000002");

const QString trashedAt = QStringLiteral("2026-12-05T14:30:00Z");

FocusGroup focusGroup(const QString &id, const QString &name, int order, const QStringList &items)
{
    FocusGroup group;
    group.id = id;
    group.name = name;
    group.colour = QStringLiteral("green");
    group.order = order;
    group.items = items;
    return group;
}

// The ids a focus tab group names, visible or not; empty when it is gone.
QStringList focusIds(const Model &model, const QString &id)
{
    const FocusGroup *group = model.focusGroup(id);
    return group ? group->items : QStringList();
}

// The ids the focus tab group's file in dir names.
QStringList focusFileIds(const QString &dir, const QString &id)
{
    QFile file(QDir(dir).filePath(store::focusPath(id)));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QStringList ids;
    for (const QJsonValue &value : QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("items")).toArray())
        ids << value.toString();
    return ids;
}

Group group(const QString &id, const QString &name, int order)
{
    Group group;
    group.id = id;
    group.name = name;
    group.order = order;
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

TabGroup tabGroup(const QString &id, const QString &name, std::vector<Item> items)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = name;
    tabGroup.colour = QStringLiteral("blue");
    tabGroup.items = std::move(items);
    return tabGroup;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          TaskState state = TaskState::Active, const QString &trashed = {})
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = title;
    task.order = order;
    task.state = state;
    task.trashedAt = trashed;
    return task;
}

InboxEntry entry(const QString &id, const QString &itemId, const QString &title, const QString &suggested,
                 const QString &addedAt)
{
    InboxEntry entry;
    entry.id = id;
    entry.item = item(itemId, title);
    entry.item.addedAt = addedAt;
    entry.suggestedName = suggested;
    return entry;
}

// Work holds Backend, Frontend and Old, which is in the trash; Home holds
// Garden. Backend's tasks are Login, Deploy (done, so hidden), Cache (in the
// trash) and Api. Login has the tab groups Docs (A, B, C) and Review (D); Api
// has Spec (E). Frontend has Button; Old has Legacy. The Inbox holds three
// entries, the first two from a Chrome tab group named Research.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.groups = {group(workId, QStringLiteral("Work"), 0), group(homeId, QStringLiteral("Home"), 1)};
    data.projects = {
        project(backendId, workId, QStringLiteral("Backend"), 0),
        project(frontendId, workId, QStringLiteral("Frontend"), 1),
        project(oldId, workId, QStringLiteral("Old"), 2, trashedAt),
        project(gardenId, homeId, QStringLiteral("Garden"), 0),
    };
    Task login = task(loginId, backendId, QStringLiteral("Login"), 0);
    login.tabGroups = {
        tabGroup(docsId, QStringLiteral("Docs"),
                 {item(itemA, QStringLiteral("A")), item(itemB, QStringLiteral("B")), item(itemC, QStringLiteral("C"))}),
        tabGroup(reviewId, QStringLiteral("Review"), {item(itemD, QStringLiteral("D"))}),
    };
    Task api = task(apiId, backendId, QStringLiteral("Api"), 3);
    api.tabGroups = {tabGroup(specId, QStringLiteral("Spec"), {item(itemE, QStringLiteral("E"))})};
    data.tasks = {
        login,
        task(deployId, backendId, QStringLiteral("Deploy"), 1, TaskState::Done),
        task(cacheId, backendId, QStringLiteral("Cache"), 2, TaskState::Active, trashedAt),
        api,
        task(buttonId, frontendId, QStringLiteral("Button"), 0),
        task(legacyId, oldId, QStringLiteral("Legacy"), 0),
    };
    data.inbox = {
        entry(entry1, entryItem1, QStringLiteral("X"), QStringLiteral("Research"), QStringLiteral("2026-12-01T09:00:00Z")),
        entry(entry2, entryItem2, QStringLiteral("Y"), QStringLiteral("Research"), QStringLiteral("2026-12-01T09:01:00Z")),
        entry(entry3, entryItem3, QStringLiteral("Z"), QString(), QStringLiteral("2026-12-01T09:02:00Z")),
    };
    return data;
}

constexpr int kTimeout = 10000;

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

// Writes every file of the model into dir, as a workspace.
bool writeWorkspace(const QString &dir, const Model &model)
{
    for (const auto &[relPath, json] : store::serialise(model)) {
        if (!writeFile(QDir(dir).filePath(relPath), store::toBytes(json)))
            return false;
    }
    return true;
}

bool hasProblem(const Store &store, const QString &file)
{
    for (const LoadProblem &problem : store.problems()) {
        if (problem.file == file)
            return true;
    }
    return false;
}

// Every file under dir, with its content, by relative path.
std::map<QString, QByteArray> filesOf(const QString &dir)
{
    std::map<QString, QByteArray> files;
    QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        files[QDir(dir).relativeFilePath(path)] = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    return files;
}

QStringList itemIds(const TabGroup *tabGroup)
{
    QStringList ids;
    if (tabGroup) {
        for (const Item &item : tabGroup->items)
            ids << item.id;
    }
    return ids;
}

QStringList tabGroupIds(const Task *task)
{
    QStringList ids;
    if (task) {
        for (const TabGroup &tabGroup : task->tabGroups)
            ids << tabGroup.id;
    }
    return ids;
}

// The menu's entries: "-" for a separator, "Title ▸" for a submenu.
QStringList texts(const QMenu &menu)
{
    QStringList result;
    for (const QAction *action : menu.actions()) {
        if (action->isSeparator())
            result << QStringLiteral("-");
        else if (action->menu())
            result << action->text() + QStringLiteral(" ▸");
        else
            result << action->text();
    }
    return result;
}

QAction *actionNamed(const QMenu &menu, const QString &text)
{
    for (QAction *action : menu.actions()) {
        if (action->text() == text)
            return action;
    }
    return nullptr;
}

QMenu *submenuNamed(const QMenu &menu, const QString &text)
{
    QAction *action = actionNamed(menu, text);
    return action ? action->menu() : nullptr;
}

// A page view that counts the commands it gets.
class FakeView : public ItemView {
public:
    bool heavy = true;
    bool away = false;
    QString title;
    int reloads = 0;
    int backs = 0;

    bool isHeavy() const override { return heavy; }
    QString pageTitle() const override { return title; }
    bool isAwayFromSaved() const override { return away; }
    void reload() override { ++reloads; }
    void backToSaved() override { ++backs; }
};

} // namespace

class TestEntityActions : public QObject
{
    Q_OBJECT

    QTemporaryDir dir;
    Model model;
    KindRegistry kinds;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    const QString workspaceDir = QStringLiteral("/workspace/test");

    // What the next dialogs do: each is called with the dialog in turn.
    std::vector<std::function<bool(QDialog &)>> dialogs;
    int dialogCount = 0;
    // The questions asked, and the answer given.
    QStringList questions;
    bool answer = true;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
    // created() and undoOffered().
    std::vector<std::pair<SidebarModel::Kind, QString>> createdRows;
    QStringList undoTexts;
    // What inform() told.
    QStringList informs;

    template <typename Dialog>
    void expect(std::function<bool(Dialog &)> fill)
    {
        dialogs.push_back([fill](QDialog &dialog) {
            auto *typed = qobject_cast<Dialog *>(&dialog);
            if (!typed) {
                qWarning("Unexpected dialog %s", dialog.metaObject()->className());
                return false;
            }
            return fill(*typed);
        });
    }

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        registerKinds(kinds);
    }

    void init()
    {
        model.reset(modelData());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        actions->setWorkspaceDir(workspaceDir);
        dialogs.clear();
        dialogCount = 0;
        questions.clear();
        answer = true;
        modifiers = Qt::NoModifier;
        createdRows.clear();
        undoTexts.clear();
        informs.clear();
        actions->setInform([this](const QString &text) { informs << text; });
        actions->setExec([this](QDialog &dialog) {
            const int index = dialogCount++;
            if (index >= static_cast<int>(dialogs.size())) {
                qWarning("No dialog expected: %s", dialog.metaObject()->className());
                return false;
            }
            return dialogs[static_cast<std::size_t>(index)](dialog);
        });
        actions->setConfirm([this](const QString &question) {
            questions << question;
            return answer;
        });
        actions->setModifiers([this] { return modifiers; });
        connect(actions.get(), &EntityActions::created, this,
                [this](SidebarModel::Kind kind, const QString &id) { createdRows.emplace_back(kind, id); });
        connect(actions.get(), &EntityActions::undoOffered, this, [this](const QString &text) { undoTexts << text; });
    }

    void cleanup()
    {
        actions.reset();
        settings.reset();
        QFile::remove(dir.filePath(QStringLiteral("settings.ini")));
    }

    // Creating.

    void newGroupComesLast()
    {
        expect<GroupDialog>([](GroupDialog &dialog) {
            dialog.setName(QStringLiteral("Hobbies"));
            dialog.setColour(QStringLiteral("#336699"));
            return true;
        });
        const QString id = actions->newGroup();
        QVERIFY(!id.isEmpty());
        const Group *created = model.group(id);
        QVERIFY(created);
        QCOMPARE(created->name, QStringLiteral("Hobbies"));
        QCOMPARE(created->colour, QStringLiteral("#336699"));
        QCOMPARE(created->order, 2);
        QCOMPARE(createdRows.size(), std::size_t(1));
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::Group);
        QCOMPARE(createdRows.front().second, id);
    }

    void cancelledCreationChangesNothing()
    {
        expect<GroupDialog>([](GroupDialog &) { return false; });
        expect<ProjectDialog>([](ProjectDialog &) { return false; });
        expect<TaskDialog>([](TaskDialog &) { return false; });
        expect<TabGroupDialog>([](TabGroupDialog &) { return false; });
        expect<ItemDialog>([](ItemDialog &) { return false; });
        QVERIFY(actions->newGroup().isEmpty());
        QVERIFY(actions->newProject(workId).isEmpty());
        QVERIFY(actions->newTask(backendId).isEmpty());
        QVERIFY(actions->newTabGroup(loginId).isEmpty());
        QVERIFY(actions->newItem(docsId, QStringLiteral("web")).isEmpty());
        QCOMPARE(dialogCount, 5);
        QCOMPARE(model.groups().size(), std::size_t(2));
        QCOMPARE(model.projects().size(), std::size_t(4));
        QCOMPARE(model.tasks().size(), std::size_t(6));
        QCOMPARE(model.task(loginId)->tabGroups.size(), std::size_t(2));
        QCOMPARE(model.tabGroup(docsId)->items.size(), std::size_t(3));
        QVERIFY(createdRows.empty());
    }

    void unknownParentsOpenNoDialog()
    {
        QVERIFY(actions->newProject(QStringLiteral("unknown")).isEmpty());
        QVERIFY(actions->newProject(backendId).isEmpty());   // a project is not a group
        QVERIFY(actions->newTask(workId).isEmpty());
        QVERIFY(actions->newTabGroup(backendId).isEmpty());
        QVERIFY(actions->newItem(loginId, QStringLiteral("web")).isEmpty());
        QVERIFY(actions->newItem(docsId, QStringLiteral("unknown")).isEmpty());
        QCOMPARE(dialogCount, 0);
    }

    void newProjectComesLastCountingTrashed()
    {
        expect<ProjectDialog>([](ProjectDialog &dialog) {
            dialog.setName(QStringLiteral("Mobile"));
            return true;
        });
        const QString id = actions->newProject(workId);
        const Project *created = model.project(id);
        QVERIFY(created);
        QCOMPARE(created->name, QStringLiteral("Mobile"));
        QCOMPARE(created->groupId, workId);
        QCOMPARE(created->order, 3);   // after Old, in the trash
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::Project);
    }

    void newTaskComesLast()
    {
        expect<TaskDialog>([](TaskDialog &dialog) {
            dialog.setTitle(QStringLiteral("Logs"));
            return true;
        });
        const QString id = actions->newTask(backendId);
        const Task *created = model.task(id);
        QVERIFY(created);
        QCOMPARE(created->title, QStringLiteral("Logs"));
        QCOMPARE(created->projectId, backendId);
        QCOMPARE(created->order, 4);   // after Deploy, done, and Cache, in the trash
        QCOMPARE(created->state, TaskState::Active);
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::Task);

        // Another project chosen in the dialog: last there.
        expect<TaskDialog>([](TaskDialog &dialog) {
            dialog.setTitle(QStringLiteral("Menu"));
            dialog.setProjectId(frontendId);
            return true;
        });
        const Task *other = model.task(actions->newTask(backendId));
        QVERIFY(other);
        QCOMPARE(other->projectId, frontendId);
        QCOMPARE(other->order, 1);
    }

    void newTabGroupComesLast()
    {
        expect<TabGroupDialog>([](TabGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Bugs"));
            dialog.setColour(QStringLiteral("red"));
            return true;
        });
        const QString id = actions->newTabGroup(loginId);
        QVERIFY(!id.isEmpty());
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId, id}));
        QCOMPARE(model.tabGroup(id)->name, QStringLiteral("Bugs"));
        QCOMPARE(model.tabGroup(id)->colour, QStringLiteral("red"));
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::TabGroup);
        QCOMPARE(createdRows.front().second, id);
    }

    void newMarkdownNoteNeedsNoDialog()
    {
        const QString id = actions->newItem(docsId, QStringLiteral("markdown"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(dialogCount, 0);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC, id}));
        const Item *note = model.item(id);
        QCOMPARE(note->kind, QStringLiteral("markdown"));
        QCOMPARE(note->title, QStringLiteral("Notes"));
        QVERIFY(!note->addedAt.isEmpty());
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::Item);
    }

    void newWebPageThroughItsDialog()
    {
        bool hasAddress = false;
        expect<ItemDialog>([&hasAddress](ItemDialog &dialog) {
            // A new item: an empty title takes the kind's default.
            hasAddress = dialog.hasAddress();
            dialog.setAddress(QStringLiteral("https://www.example.org/page"));
            return true;
        });
        const QString id = actions->newItem(reviewId, QStringLiteral("web"));
        QVERIFY(hasAddress);
        const Item *page = model.item(id);
        QVERIFY(page);
        QCOMPARE(page->kind, QStringLiteral("web"));
        QCOMPARE(page->title, QStringLiteral("example.org"));
        QCOMPARE(page->config.value(QStringLiteral("url")).toString(), QStringLiteral("https://www.example.org/page"));
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, id}));
    }

    // Editing.

    void editGroup()
    {
        expect<GroupDialog>([](GroupDialog &dialog) {
            dialog.setName(QStringLiteral("Office"));
            return true;
        });
        actions->editGroup(workId);
        QCOMPARE(model.group(workId)->name, QStringLiteral("Office"));
        QCOMPARE(model.group(workId)->order, 0);
        QVERIFY(createdRows.empty());
    }

    void editProjectToAnotherGroupGoesLast()
    {
        expect<ProjectDialog>([](ProjectDialog &dialog) {
            dialog.setName(QStringLiteral("Web"));
            dialog.setGroupId(homeId);
            return true;
        });
        actions->editProject(frontendId);
        const Project *edited = model.project(frontendId);
        QCOMPARE(edited->name, QStringLiteral("Web"));
        QCOMPARE(edited->groupId, homeId);
        QCOMPARE(edited->order, 1);

        // The same group keeps the order.
        expect<ProjectDialog>([](ProjectDialog &dialog) {
            dialog.setName(QStringLiteral("Server"));
            return true;
        });
        actions->editProject(backendId);
        QCOMPARE(model.project(backendId)->name, QStringLiteral("Server"));
        QCOMPARE(model.project(backendId)->order, 0);
    }

    void editTaskKeepsTabGroups()
    {
        expect<TaskDialog>([](TaskDialog &dialog) {
            dialog.setTitle(QStringLiteral("Sign in"));
            dialog.setState(TaskState::Done);
            dialog.setProjectId(frontendId);
            return true;
        });
        actions->editTask(loginId);
        const Task *edited = model.task(loginId);
        QCOMPARE(edited->title, QStringLiteral("Sign in"));
        QCOMPARE(edited->state, TaskState::Done);
        QCOMPARE(edited->projectId, frontendId);
        QCOMPARE(edited->order, 1);   // after Button
        QCOMPARE(tabGroupIds(edited), (QStringList{docsId, reviewId}));
    }

    void editTabGroupAndItem()
    {
        expect<TabGroupDialog>([](TabGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Reading"));
            dialog.setColour(QStringLiteral("green"));
            return true;
        });
        actions->editTabGroup(docsId);
        QCOMPARE(model.tabGroup(docsId)->name, QStringLiteral("Reading"));
        QCOMPARE(model.tabGroup(docsId)->colour, QStringLiteral("green"));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));

        expect<ItemDialog>([](ItemDialog &dialog) {
            dialog.setTitle(QStringLiteral("Bee"));
            return true;
        });
        actions->editItem(itemB);
        QCOMPARE(model.item(itemB)->title, QStringLiteral("Bee"));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
    }

    void editRowOpensTheRowsDialog()
    {
        expect<GroupDialog>([](GroupDialog &) { return false; });
        expect<ProjectDialog>([](ProjectDialog &) { return false; });
        expect<TaskDialog>([](TaskDialog &) { return false; });
        expect<TabGroupDialog>([](TabGroupDialog &) { return false; });
        expect<ItemDialog>([](ItemDialog &) { return false; });
        actions->editRow(SidebarModel::Kind::Group, workId);
        actions->editRow(SidebarModel::Kind::Project, backendId);
        actions->editRow(SidebarModel::Kind::Task, loginId);
        actions->editRow(SidebarModel::Kind::TabGroup, docsId);
        actions->editRow(SidebarModel::Kind::Item, itemA);
        actions->editRow(SidebarModel::Kind::Inbox, kInboxId);
        actions->editRow(SidebarModel::Kind::Trash, kTrashId);
        QCOMPARE(dialogCount, 5);
    }

    void setState()
    {
        actions->setState(loginId, TaskState::Archived);
        QCOMPARE(model.task(loginId)->state, TaskState::Archived);
        actions->setState(deployId, TaskState::Active);
        QCOMPARE(model.task(deployId)->state, TaskState::Active);
        actions->setState(QStringLiteral("unknown"), TaskState::Done);
    }

    // Moving.

    void moveGroup()
    {
        actions->moveGroup(homeId, workId);
        QCOMPARE(model.group(homeId)->order, 0);
        QCOMPARE(model.group(workId)->order, 1);
        actions->moveGroup(homeId, QString());
        QCOMPARE(model.group(workId)->order, 0);
        QCOMPARE(model.group(homeId)->order, 1);
        // Before itself: it stays.
        actions->moveGroup(workId, workId);
        QCOMPARE(model.group(workId)->order, 0);
        QCOMPARE(model.group(homeId)->order, 1);
    }

    void moveProjectWithinAndAcross()
    {
        actions->moveProject(frontendId, workId, backendId);
        QCOMPARE(model.project(frontendId)->order, 0);
        QCOMPARE(model.project(backendId)->order, 1);
        QCOMPARE(model.project(oldId)->order, 2);

        // Before Old, which is in the trash and hidden.
        actions->moveProject(gardenId, workId, oldId);
        const Project *garden = model.project(gardenId);
        QCOMPARE(garden->groupId, workId);
        QCOMPARE(garden->order, 2);
        QCOMPARE(model.project(oldId)->order, 3);
        QVERIFY(model.projectsOfGroup(homeId).empty());

        // An id that is not a sibling there is the end.
        actions->moveProject(gardenId, homeId, backendId);
        QCOMPARE(model.project(gardenId)->groupId, homeId);
        QCOMPARE(model.project(gardenId)->order, 0);
        actions->moveProject(backendId, workId, QStringLiteral("unknown"));
        QCOMPARE(model.project(backendId)->order, 2);   // after Frontend and Old
        QCOMPARE(model.project(oldId)->order, 1);
    }

    void moveTaskBeforeHiddenSiblings()
    {
        // Before Deploy, done and hidden.
        actions->moveTask(apiId, backendId, deployId);
        QCOMPARE(model.task(loginId)->order, 0);
        QCOMPARE(model.task(apiId)->order, 1);
        QCOMPARE(model.task(deployId)->order, 2);
        QCOMPARE(model.task(cacheId)->order, 3);

        // To another project, at the end; it keeps its state and tab groups.
        actions->moveTask(deployId, frontendId, QString());
        const Task *deploy = model.task(deployId);
        QCOMPARE(deploy->projectId, frontendId);
        QCOMPARE(deploy->order, 1);
        QCOMPARE(deploy->state, TaskState::Done);

        actions->moveTask(loginId, frontendId, buttonId);
        QCOMPARE(model.task(loginId)->projectId, frontendId);
        QCOMPARE(model.task(loginId)->order, 0);
        QCOMPARE(model.task(buttonId)->order, 1);
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
    }

    void wrongParentsAreRefused()
    {
        const ModelData before = modelData();
        actions->moveProject(backendId, loginId, QString());      // a task is not a group
        actions->moveTask(loginId, workId, QString());            // a group is not a project
        actions->moveTask(loginId, loginId, QString());           // into itself
        actions->moveTabGroup(docsId, backendId, QString());      // a project is not a task
        actions->moveTabGroup(docsId, docsId, QString());         // into itself
        actions->moveItem(itemA, loginId, QString());             // a task is not a tab group
        actions->moveItem(itemA, itemA, QString());
        actions->moveRow(SidebarModel::Kind::Task, loginId, loginId, QString());
        actions->moveRow(SidebarModel::Kind::Project, backendId, QStringLiteral("unknown"), QString());
        QCOMPARE(model.project(backendId)->groupId, workId);
        QCOMPARE(model.task(loginId)->projectId, backendId);
        QCOMPARE(model.task(loginId)->order, 0);
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
    }

    void moveTabGroups()
    {
        actions->moveTabGroup(reviewId, loginId, docsId);
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{reviewId, docsId}));
        // Before itself: it stays.
        actions->moveTabGroup(docsId, loginId, docsId);
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{reviewId, docsId}));
        actions->moveTabGroup(reviewId, loginId, QString());
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));

        actions->moveTabGroup(docsId, apiId, specId);
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{docsId, specId}));
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{reviewId}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        actions->moveRow(SidebarModel::Kind::TabGroup, reviewId, apiId, QStringLiteral("unknown"));
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{docsId, specId, reviewId}));
        QVERIFY(model.task(loginId)->tabGroups.empty());
    }

    void moveItems()
    {
        actions->moveItem(itemC, docsId, itemA);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemC, itemA, itemB}));
        actions->moveItem(itemC, docsId, QString());
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        actions->moveItem(itemB, docsId, itemB);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        // To another task's tab group.
        actions->moveItem(itemB, specId, itemE);
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemB, itemE}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemC}));

        actions->moveRow(SidebarModel::Kind::Item, itemD, docsId, itemC);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemD, itemC}));
        QVERIFY(model.tabGroup(reviewId)->items.empty());
    }

    void moveRowDispatchesByKind()
    {
        actions->moveRow(SidebarModel::Kind::Group, homeId, QString(), workId);
        QCOMPARE(model.group(homeId)->order, 0);
        actions->moveRow(SidebarModel::Kind::Project, gardenId, workId, QString());
        QCOMPARE(model.project(gardenId)->groupId, workId);
        actions->moveRow(SidebarModel::Kind::Task, buttonId, backendId, loginId);
        QCOMPARE(model.task(buttonId)->projectId, backendId);
        QCOMPARE(model.task(buttonId)->order, 0);
    }

    void moveTabGroupToATask()
    {
        QStringList shown;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(apiId);
            return true;
        });
        actions->moveTabGroupTo(reviewId);
        // Active tasks outside the trash, without the tab group's own task.
        QCOMPARE(shown, (QStringList{apiId, buttonId}));
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{specId, reviewId}));
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId}));

        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(buttonId);
            return false;
        });
        actions->moveTabGroupTo(reviewId);
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{specId, reviewId}));
    }

    void moveItemToATabGroup()
    {
        settings->addRecentDestination(workspaceDir, specId);
        QStringList shown;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(reviewId);
            return true;
        });
        actions->moveItemTo(itemA);
        // Recent first; the item's own tab group left out.
        QCOMPARE(shown.first(), specId);
        QVERIFY(!shown.contains(docsId));
        QVERIFY(shown.contains(reviewId));
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, itemA}));
        QCOMPARE(settings->recentDestinations(workspaceDir), (QStringList{reviewId, specId}));

        // "New tab group in this task…": the tab group dialog, then the move.
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(apiId, true);
            return true;
        });
        expect<TabGroupDialog>([](TabGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Later"));
            return true;
        });
        actions->moveItemTo(itemA);
        const Task *api = model.task(apiId);
        QCOMPARE(api->tabGroups.size(), std::size_t(2));
        const TabGroup &later = api->tabGroups.back();
        QCOMPARE(later.name, QStringLiteral("Later"));
        QCOMPARE(itemIds(&later), (QStringList{itemA}));
        QCOMPARE(settings->recentDestinations(workspaceDir).first(), later.id);
        QCOMPARE(createdRows.size(), std::size_t(1));
        QCOMPARE(createdRows.front().second, later.id);

        // A cancelled new tab group moves nothing.
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(apiId, true);
            return true;
        });
        expect<TabGroupDialog>([](TabGroupDialog &) { return false; });
        actions->moveItemTo(itemA);
        QCOMPARE(model.tabGroupOfItem(itemA)->id, later.id);
        QCOMPARE(model.task(apiId)->tabGroups.size(), std::size_t(2));
    }

    // The trash.

    void trashAndRestore()
    {
        QCOMPARE(actions->trashedProjectCount(), 1);
        QCOMPARE(actions->trashedTaskCount(), 2);   // Cache, and Legacy in Old

        actions->trashTask(loginId);
        QVERIFY(model.task(loginId)->isTrashed());
        actions->trashProject(frontendId);
        QVERIFY(model.project(frontendId)->isTrashed());
        QCOMPARE(actions->trashedProjectCount(), 2);
        QCOMPARE(actions->trashedTaskCount(), 4);
        QVERIFY(questions.isEmpty());

        // Trashing again keeps the first date.
        const QString first = model.task(cacheId)->trashedAt;
        actions->trashTask(cacheId);
        QCOMPARE(model.task(cacheId)->trashedAt, first);

        actions->restoreTask(loginId);
        QVERIFY(!model.task(loginId)->isTrashed());
        actions->restoreProject(frontendId);
        QVERIFY(!model.project(frontendId)->isTrashed());
        QCOMPARE(actions->trashedProjectCount(), 1);
        QCOMPARE(actions->trashedTaskCount(), 2);
    }

    void restoringATaskRestoresItsProject()
    {
        actions->restoreTask(legacyId);
        QVERIFY(!model.project(oldId)->isTrashed());
        QVERIFY(!model.task(legacyId)->isTrashed());
        QCOMPARE(actions->trashedProjectCount(), 0);
        QCOMPARE(actions->trashedTaskCount(), 1);
    }

    void emptyTrash()
    {
        answer = false;
        actions->emptyTrash();
        QCOMPARE(questions, (QStringList{QStringLiteral("Permanently delete 1 project and 2 tasks in the trash?")}));
        QVERIFY(model.project(oldId));

        answer = true;
        actions->emptyTrash();
        QVERIFY(!model.project(oldId));
        QVERIFY(!model.task(legacyId));
        QVERIFY(!model.task(cacheId));
        QVERIFY(model.task(loginId));
        QCOMPARE(actions->trashedProjectCount(), 0);
        QCOMPARE(actions->trashedTaskCount(), 0);

        // Nothing to empty: no question.
        questions.clear();
        actions->emptyTrash();
        QVERIFY(questions.isEmpty());

        actions->trashTask(loginId);
        actions->emptyTrash();
        QCOMPARE(questions, (QStringList{QStringLiteral("Permanently delete 1 task in the trash?")}));
        QVERIFY(!model.task(loginId));
    }

    // Deleting for good.

    void removeGroupNamesWhatGoes()
    {
        answer = false;
        actions->removeGroup(workId);
        QCOMPARE(questions.last(), QStringLiteral("Delete group Work, its 3 projects and 6 tasks?"));
        QVERIFY(model.group(workId));

        answer = true;
        actions->removeGroup(workId);
        QVERIFY(!model.group(workId));
        QVERIFY(!model.project(backendId));
        QVERIFY(!model.project(oldId));
        QVERIFY(!model.task(legacyId));
        QVERIFY(model.project(gardenId));

        actions->removeProject(gardenId);
        QCOMPARE(questions.last(), QStringLiteral("Delete project Garden?"));
        actions->removeGroup(homeId);
        QCOMPARE(questions.last(), QStringLiteral("Delete group Home?"));
        QVERIFY(model.groups().empty());
    }

    void removeProjectAndTask()
    {
        answer = false;
        actions->removeProject(backendId);
        QCOMPARE(questions.last(), QStringLiteral("Delete project Backend and its 4 tasks?"));
        QVERIFY(model.project(backendId));
        actions->removeTask(loginId);
        QCOMPARE(questions.last(), QStringLiteral("Delete task Login and its 2 tab groups?"));
        QVERIFY(model.task(loginId));

        answer = true;
        actions->removeTask(buttonId);
        QCOMPARE(questions.last(), QStringLiteral("Delete task Button?"));
        QVERIFY(!model.task(buttonId));
        actions->removeProject(frontendId);
        QCOMPARE(questions.last(), QStringLiteral("Delete project Frontend?"));
        QVERIFY(!model.project(frontendId));
        actions->removeProject(backendId);
        QVERIFY(!model.project(backendId));
        QVERIFY(!model.task(loginId));
        QVERIFY(undoTexts.isEmpty());
    }

    void removeTabGroupAsksThenOffersUndo()
    {
        answer = false;
        actions->removeTabGroup(docsId);
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove tab group Docs and its 3 items?")}));
        QVERIFY(model.tabGroup(docsId));
        QVERIFY(undoTexts.isEmpty());

        answer = true;
        actions->removeTabGroup(docsId);
        QVERIFY(!model.tabGroup(docsId));
        QCOMPARE(undoTexts, (QStringList{QStringLiteral("Removed 'Docs'.")}));

        actions->undo();
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        // Undo is spent.
        actions->undo();
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
    }

    void shiftRemovesWithoutAsking()
    {
        modifiers = Qt::ShiftModifier;
        actions->removeTabGroup(reviewId);
        actions->removeItem(itemB);
        QVERIFY(questions.isEmpty());
        QVERIFY(!model.tabGroup(reviewId));
        QVERIFY(!model.item(itemB));
        QCOMPARE(undoTexts, (QStringList{QStringLiteral("Removed 'Review'."), QStringLiteral("Removed 'B'.")}));

        // Each removal replaces the one offered: only B comes back.
        actions->undo();
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QVERIFY(!model.tabGroup(reviewId));
    }

    void removeItemAsks()
    {
        answer = false;
        actions->removeItem(itemA);
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove A?")}));
        QVERIFY(model.item(itemA));

        answer = true;
        actions->removeItem(itemA);
        QVERIFY(!model.item(itemA));
        actions->undo();
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
    }

    // The open views write their pending edits after the question, before
    // the removal, so Undo brings the items back with them.
    void removalSavesPendingEditsFirst()
    {
        int saves = 0;
        actions->setSavePending([this, &saves] {
            ++saves;
            QCOMPARE(questions.size(), 1);
            Item edited = *model.item(itemA);
            edited.title = QStringLiteral("A, edited");
            model.setItem(docsId, edited);
        });
        answer = false;
        actions->removeItem(itemA);
        actions->setSavePending({});
        QCOMPARE(saves, 0);
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A"));

        questions.clear();
        answer = true;
        actions->setSavePending([this, &saves] {
            ++saves;
            QCOMPARE(questions.size(), 1);
            Item edited = *model.item(itemA);
            edited.title = QStringLiteral("A, edited");
            model.setItem(docsId, edited);
        });
        actions->removeItem(itemA);
        QCOMPARE(saves, 1);
        QVERIFY(!model.item(itemA));
        actions->undo();
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A, edited"));

        questions.clear();
        actions->removeTabGroup(docsId);
        QCOMPARE(saves, 2);
        actions->undo();
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A, edited"));
        actions->setSavePending({});
    }

    // Several items, as selected tabs: one question naming the count, one
    // Undo that puts them all back in their places.
    void removeItemsAsksOnce()
    {
        actions->removeItems({itemA, itemC, itemA, QStringLiteral("nope")});
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove 2 items?")}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), QStringList{itemB});
        QCOMPARE(undoTexts, (QStringList{QStringLiteral("Removed 2 items.")}));
        actions->undo();
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        answer = false;
        actions->removeItems({itemA, itemB});
        QVERIFY(model.item(itemA));
        QVERIFY(model.item(itemB));
    }

    // One picker for several items, which go to the end of the tab group
    // chosen in the order given.
    void moveItemsTo()
    {
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(reviewId);
            return true;
        });
        actions->moveItemsTo({itemC, itemA});
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, itemC, itemA}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), QStringList{itemB});
        QCOMPARE(settings->recentDestinations(workspaceDir), QStringList{reviewId});

        // Items of two tab groups can gather in either of them.
        QStringList shown;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(docsId);
            return true;
        });
        actions->moveItemsTo({itemB, itemC});
        QVERIFY(shown.contains(docsId));
        QVERIFY(shown.contains(reviewId));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemB, itemC}));
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, itemA}));
    }

    // Move to… on a focus tab group's tabs: items of Inbox entries are
    // filed, keeping their ids, so their references stay. Only Inbox items
    // file as the Inbox's Move to… does; mixed with filed items, one picker
    // takes all of them, in the order given.
    void moveItemsToFilesInboxItems()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {entryItem1, itemD, entryItem3}));
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(specId);
            return true;
        });
        actions->moveItemTo(entryItem3);
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE, entryItem3}));
        QVERIFY(!model.inboxEntry(entry3));

        QStringList shown;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(reviewId);
            return true;
        });
        actions->moveItemsTo({entryItem1, itemA});
        // The Inbox item may go to the filed item's own tab group.
        QVERIFY(shown.contains(docsId));
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, entryItem1, itemA}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemB, itemC}));
        QVERIFY(!model.inboxEntry(entry1));
        QVERIFY(model.inboxEntry(entry2));
        QCOMPARE(focusIds(model, focus1), (QStringList{entryItem1, itemD, entryItem3}));
        QCOMPARE(model.focusGroupOfItem(entryItem1)->id, focus1);
        QCOMPARE(settings->recentDestinations(workspaceDir).first(), reviewId);
        QVERIFY(informs.isEmpty());
    }

    // Several rows of one kind, as selected in the sidebar (decision 0040).

    void removeRowsOfEachKind()
    {
        // Projects and tasks go to the trash, without a question.
        actions->removeRows(SidebarModel::Kind::Task, {loginId, apiId});
        actions->removeRows(SidebarModel::Kind::Project, {frontendId, gardenId});
        QVERIFY(questions.isEmpty());
        QVERIFY(model.task(loginId)->isTrashed());
        QVERIFY(model.task(apiId)->isTrashed());
        QVERIFY(model.project(frontendId)->isTrashed());
        QVERIFY(model.project(gardenId)->isTrashed());
        model.reset(modelData());

        // With Shift, one question naming the counts, then gone for good.
        modifiers = Qt::ShiftModifier;
        answer = false;
        actions->removeRows(SidebarModel::Kind::Task, {loginId, apiId, buttonId, loginId});
        QCOMPARE(questions, (QStringList{QStringLiteral("Delete 3 tasks and their 3 tab groups?")}));
        QVERIFY(model.task(loginId));
        answer = true;
        actions->removeRows(SidebarModel::Kind::Task, {loginId, apiId, buttonId});
        QVERIFY(!model.task(loginId));
        QVERIFY(!model.task(apiId));
        QVERIFY(!model.task(buttonId));
        model.reset(modelData());

        questions.clear();
        actions->removeRows(SidebarModel::Kind::Project, {backendId, frontendId});
        QCOMPARE(questions, (QStringList{QStringLiteral("Delete 2 projects and their 5 tasks?")}));
        QVERIFY(!model.project(backendId));
        QVERIFY(!model.project(frontendId));
        model.reset(modelData());

        // Groups always ask.
        modifiers = Qt::NoModifier;
        questions.clear();
        actions->removeRows(SidebarModel::Kind::Group, {workId, homeId});
        QCOMPARE(questions, (QStringList{QStringLiteral("Delete 2 groups, their 4 projects and 6 tasks?")}));
        QVERIFY(!model.group(workId));
        QVERIFY(!model.group(homeId));
        model.reset(modelData());

        // Items: one question and one Undo, as for the selected tabs.
        questions.clear();
        actions->removeRows(SidebarModel::Kind::Item, {itemA, itemD});
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove 2 items?")}));
        QVERIFY(!model.item(itemA));
        QVERIFY(!model.item(itemD));

        // One row asks as its own command does.
        questions.clear();
        actions->removeRows(SidebarModel::Kind::Group, {homeId});
        QCOMPARE(questions, (QStringList{QStringLiteral("Delete group Home and its 1 project?")}));
    }

    void removeTabGroupsAsksOnceAndUndoes()
    {
        answer = false;
        actions->removeRows(SidebarModel::Kind::TabGroup, {reviewId, docsId, specId});
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove 3 tab groups and their 5 items?")}));
        QVERIFY(model.tabGroup(docsId));
        QVERIFY(undoTexts.isEmpty());

        answer = true;
        actions->removeRows(SidebarModel::Kind::TabGroup, {reviewId, docsId, specId});
        QVERIFY(!model.tabGroup(docsId));
        QVERIFY(!model.tabGroup(reviewId));
        QVERIFY(!model.tabGroup(specId));
        QCOMPARE(undoTexts, (QStringList{QStringLiteral("Removed 3 tab groups.")}));
        actions->undo();
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(tabGroupIds(model.task(apiId)), QStringList{specId});
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        // Shift: no question.
        questions.clear();
        modifiers = Qt::ShiftModifier;
        actions->removeTabGroups({docsId, reviewId});
        QVERIFY(questions.isEmpty());
        QVERIFY(tabGroupIds(model.task(loginId)).isEmpty());
    }

    // One picker for several tab groups, which go to the end of the task
    // chosen in the order given. Their own task is left out only when they
    // all are in it.
    void moveTabGroupsTo()
    {
        QStringList shown;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(buttonId);
            return true;
        });
        actions->moveTabGroupsTo({reviewId, docsId});
        QCOMPARE(shown, (QStringList{apiId, buttonId}));
        QCOMPARE(tabGroupIds(model.task(buttonId)), (QStringList{reviewId, docsId}));
        QVERIFY(tabGroupIds(model.task(loginId)).isEmpty());

        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(apiId);
            return true;
        });
        actions->moveTabGroupsTo({reviewId, specId});
        QCOMPARE(shown, (QStringList{loginId, apiId, buttonId}));
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{reviewId, specId}));
    }

    void undoNeedsTheParent()
    {
        modifiers = Qt::ShiftModifier;
        actions->removeItem(itemD);
        Task login = *model.task(loginId);
        login.tabGroups.pop_back();   // Review goes
        model.setTask(login);
        actions->undo();
        QVERIFY(!model.item(itemD));

        actions->removeTabGroup(specId);
        model.removeTask(apiId);
        actions->undo();
        QVERIFY(!model.tabGroup(specId));
    }

    void removeRowTrashesOrDeletes()
    {
        actions->removeRow(SidebarModel::Kind::Project, frontendId);
        QVERIFY(model.project(frontendId)->isTrashed());
        actions->removeRow(SidebarModel::Kind::Task, loginId);
        QVERIFY(model.task(loginId)->isTrashed());
        QVERIFY(questions.isEmpty());

        modifiers = Qt::ShiftModifier;
        actions->removeRow(SidebarModel::Kind::Task, apiId);
        QCOMPARE(questions.size(), 1);
        QVERIFY(!model.task(apiId));
        actions->removeRow(SidebarModel::Kind::Project, gardenId);
        QVERIFY(!model.project(gardenId));
        actions->removeRow(SidebarModel::Kind::TabGroup, reviewId);
        QVERIFY(!model.tabGroup(reviewId));
        actions->removeRow(SidebarModel::Kind::Item, itemA);
        QVERIFY(!model.item(itemA));
        QCOMPARE(questions.size(), 2);

        modifiers = Qt::NoModifier;
        actions->removeRow(SidebarModel::Kind::Group, homeId);
        QCOMPARE(questions.last(), QStringLiteral("Delete group Home?"));
        QVERIFY(!model.group(homeId));
        actions->removeRow(SidebarModel::Kind::Inbox, kInboxId);
        actions->removeRow(SidebarModel::Kind::Trash, kTrashId);
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));
    }

    // The Inbox.

    void fileEntriesInListOrder()
    {
        actions->fileEntries({entry2, entry1}, docsId, itemB);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, entryItem2, entryItem1, itemB, itemC}));
        QVERIFY(!model.inboxEntry(entry1));
        QVERIFY(!model.inboxEntry(entry2));
        QVERIFY(model.inboxEntry(entry3));
        QCOMPARE(model.item(entryItem1)->title, QStringLiteral("X"));
        QCOMPARE(settings->recentDestinations(workspaceDir), (QStringList{docsId}));

        actions->fileEntries({entry3, QStringLiteral("unknown")}, reviewId);
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, entryItem3}));
        QVERIFY(model.inboxEntries().empty());
        QCOMPARE(settings->recentDestinations(workspaceDir), (QStringList{reviewId, docsId}));
        QVERIFY(undoTexts.isEmpty());
    }

    void filingToAnUnknownTabGroupKeepsTheEntries()
    {
        actions->fileEntries({entry1}, loginId);
        QVERIFY(model.inboxEntry(entry1));
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
    }

    void fileEntriesThroughThePicker()
    {
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(specId);
            return true;
        });
        actions->fileEntriesTo({entry3});
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE, entryItem3}));
        QVERIFY(!model.inboxEntry(entry3));

        // A new tab group, offered the entries' suggested name.
        QString offered;
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(loginId, true);
            return true;
        });
        expect<TabGroupDialog>([&offered](TabGroupDialog &dialog) {
            offered = dialog.value().name;
            return true;
        });
        actions->fileEntriesTo({entry1, entry2});
        QCOMPARE(offered, QStringLiteral("Research"));
        const Task *login = model.task(loginId);
        QCOMPARE(login->tabGroups.size(), std::size_t(3));
        QCOMPARE(itemIds(&login->tabGroups.back()), (QStringList{entryItem1, entryItem2}));
        QVERIFY(model.inboxEntries().empty());

        // Cancelled: nothing filed.
        model.reset(modelData());
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(specId);
            return false;
        });
        actions->fileEntriesTo({entry1});
        QVERIFY(model.inboxEntry(entry1));
    }

    void newTabGroupFromEntries()
    {
        QStringList shown;
        QString suggested;
        expect<DestinationPicker>([&shown](DestinationPicker &picker) {
            shown = picker.shownIds();
            picker.choose(apiId);
            return true;
        });
        expect<TabGroupDialog>([&suggested](TabGroupDialog &dialog) {
            suggested = dialog.value().name;
            dialog.setColour(QStringLiteral("purple"));
            return true;
        });
        const QString id = actions->newTabGroupFromEntries({entry1, entry2});
        QCOMPARE(shown, (QStringList{loginId, apiId, buttonId}));   // Task mode: tasks only
        QCOMPARE(suggested, QStringLiteral("Research"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{specId, id}));
        const TabGroup *created = model.tabGroup(id);
        QCOMPARE(created->name, QStringLiteral("Research"));
        QCOMPARE(created->colour, QStringLiteral("purple"));
        QCOMPARE(itemIds(created), (QStringList{entryItem1, entryItem2}));
        QVERIFY(!model.inboxEntry(entry1));
        QVERIFY(!model.inboxEntry(entry2));
        QCOMPARE(settings->recentDestinations(workspaceDir), (QStringList{id}));
        QCOMPARE(createdRows.size(), std::size_t(1));
        QCOMPARE(createdRows.front().first, SidebarModel::Kind::TabGroup);

        // Entries from different Chrome tab groups: no name suggested.
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(loginId);
            return true;
        });
        expect<TabGroupDialog>([&suggested](TabGroupDialog &dialog) {
            suggested = dialog.value().name;
            return false;
        });
        model.reset(modelData());
        QVERIFY(actions->newTabGroupFromEntries({entry1, entry3}).isEmpty());
        QVERIFY(suggested.isEmpty());
        QVERIFY(model.inboxEntry(entry1));
        QCOMPARE(model.task(loginId)->tabGroups.size(), std::size_t(2));
    }

    void removeEntriesOffersUndo()
    {
        actions->removeEntries({entry1, entry3});
        QVERIFY(questions.isEmpty());
        QCOMPARE(model.inboxEntries().size(), std::size_t(1));
        QCOMPARE(undoTexts, (QStringList{QStringLiteral("Removed 2 entries.")}));
        actions->undo();
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));
        QCOMPARE(model.inboxEntry(entry1)->suggestedName, QStringLiteral("Research"));

        actions->removeEntries({entry2});
        QCOMPARE(undoTexts.last(), QStringLiteral("Removed 'Y'."));
        // A later removal replaces it.
        modifiers = Qt::ShiftModifier;
        actions->removeItem(itemA);
        actions->undo();
        QVERIFY(model.item(itemA));
        QVERIFY(!model.inboxEntry(entry2));
    }

    // Edits over the entity as it is after the dialog.

    void editGroupKeepsAReloadDuringTheDialog()
    {
        expect<GroupDialog>([this](GroupDialog &dialog) {
            dialog.setName(QStringLiteral("Office"));
            // A reload while the dialog is open.
            Group reloaded = *model.group(workId);
            reloaded.colour = QStringLiteral("#112233");
            reloaded.order = 5;
            model.setGroup(reloaded);
            return true;
        });
        actions->editGroup(workId);
        const Group *edited = model.group(workId);
        QCOMPARE(edited->name, QStringLiteral("Office"));
        QCOMPARE(edited->colour, QStringLiteral("#112233"));
        QCOMPARE(edited->order, 5);

        // A colour chosen in the dialog wins; a name the reload changed stays.
        expect<GroupDialog>([this](GroupDialog &dialog) {
            dialog.setColour(QStringLiteral("#445566"));
            Group reloaded = *model.group(homeId);
            reloaded.name = QStringLiteral("House");
            model.setGroup(reloaded);
            return true;
        });
        actions->editGroup(homeId);
        QCOMPARE(model.group(homeId)->name, QStringLiteral("House"));
        QCOMPARE(model.group(homeId)->colour, QStringLiteral("#445566"));

        // Gone meanwhile: nothing comes back.
        expect<GroupDialog>([this](GroupDialog &dialog) {
            dialog.setName(QStringLiteral("Back"));
            model.removeGroup(homeId);
            return true;
        });
        actions->editGroup(homeId);
        QVERIFY(!model.group(homeId));
    }

    void editItemKeepsAReloadDuringTheDialog()
    {
        const QString url = QStringLiteral("url");
        expect<ItemDialog>([this, url](ItemDialog &dialog) {
            dialog.setTitle(QStringLiteral("Bee"));
            Item reloaded = *model.item(itemB);
            reloaded.config.insert(url, QStringLiteral("https://example.org/reloaded"));
            reloaded.addedAt = QStringLiteral("2026-12-02T10:00:00Z");
            model.setItem(docsId, reloaded);
            return true;
        });
        actions->editItem(itemB);
        QCOMPARE(model.item(itemB)->title, QStringLiteral("Bee"));
        QCOMPARE(model.item(itemB)->config.value(url).toString(), QStringLiteral("https://example.org/reloaded"));
        QCOMPARE(model.item(itemB)->addedAt, QStringLiteral("2026-12-02T10:00:00Z"));

        // An address typed in the dialog wins; a title the reload changed
        // stays, and so does a move to another tab group.
        expect<ItemDialog>([this](ItemDialog &dialog) {
            dialog.setAddress(QStringLiteral("https://example.org/typed"));
            Item reloaded = *model.item(itemC);
            reloaded.title = QStringLiteral("Sea");
            model.setItem(docsId, reloaded);
            model.moveItem(itemC, reviewId, -1);
            return true;
        });
        actions->editItem(itemC);
        QCOMPARE(model.item(itemC)->title, QStringLiteral("Sea"));
        QCOMPARE(model.item(itemC)->config.value(url).toString(), QStringLiteral("https://example.org/typed"));
        QCOMPARE(model.tabGroupOfItem(itemC)->id, reviewId);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB}));
    }

    // The item dialog's host icon goes to the workspace as it is after the
    // dialog; the item keeps no icon of its own.
    void editItemSetsAHostIcon()
    {
        ItemIcons icons(model, kinds, nullptr);
        actions->setItemIcons(&icons);
        expect<ItemDialog>([this](ItemDialog &dialog) {
            dialog.setIconForHost(true);
            dialog.setChooseLogo([](const QString &) { return QStringLiteral("jira"); });
            dialog.chooseLogo();
            WorkspaceInfo renamed = model.workspace();
            renamed.name = QStringLiteral("Renamed meanwhile");
            model.setWorkspace(renamed);
            return true;
        });
        actions->editItem(itemB);
        QCOMPARE(model.workspace().name, QStringLiteral("Renamed meanwhile"));
        QCOMPARE(model.workspace().hostIcon(QStringLiteral("example.com")), QStringLiteral("logo:jira"));
        QVERIFY(model.item(itemB)->icon.isEmpty());

        // Its own icon, with the box off, removes the host's.
        expect<ItemDialog>([](ItemDialog &dialog) {
            dialog.setIconForHost(false);
            return true;
        });
        actions->editItem(itemB);
        QVERIFY(model.workspace().hostIcons.isEmpty());
        QCOMPARE(model.item(itemB)->icon, QStringLiteral("logo:jira"));
    }

    // When the workspace file cannot be changed, the chosen icon stays on
    // the item, and the user is told.
    void refusedWorkspaceFileKeepsTheIconOnTheItem()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        ItemIcons icons(model, kinds, nullptr);
        actions->setItemIcons(&icons);
        const QString workspaceFile = store::workspaceFileName();
        QVERIFY(writeFile(folder.filePath(workspaceFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","name":"Newer"})")
                              .arg(model.workspace().id)
                              .toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, workspaceFile), kTimeout);

        expect<ItemDialog>([](ItemDialog &dialog) {
            dialog.setIconForHost(true);
            dialog.setChooseLogo([](const QString &) { return QStringLiteral("gitlab"); });
            dialog.chooseLogo();
            return true;
        });
        actions->editItem(itemB);
        QCOMPARE(model.item(itemB)->icon, QStringLiteral("logo:gitlab"));
        QVERIFY(model.workspace().hostIcons.isEmpty());
        QCOMPARE(informs, (QStringList{QStringLiteral(
                              "The workspace file cannot be changed now, so the icon was kept for this item only.")}));
        actions->setStore(nullptr);
    }

    // Destinations checked again after the picker.

    void moveItemToADestinationGoneMeanwhile()
    {
        // The task closed while the picker was open.
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(reviewId);
            Task login = *model.task(loginId);
            login.state = TaskState::Done;
            model.setTask(login);
            return true;
        });
        actions->moveItemTo(itemE);
        QCOMPARE(model.tabGroupOfItem(itemE)->id, specId);
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());

        // A new tab group in a task gone to the trash: no tab group dialog.
        model.reset(modelData());
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(loginId, true);
            Task login = *model.task(loginId);
            login.trashedAt = trashedAt;
            model.setTask(login);
            return true;
        });
        actions->moveItemTo(itemE);
        QCOMPARE(dialogCount, 2);
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(model.tabGroupOfItem(itemE)->id, specId);

        // The project went to the trash.
        model.reset(modelData());
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(specId);
            Project backend = *model.project(backendId);
            backend.trashedAt = trashedAt;
            model.setProject(backend);
            return true;
        });
        actions->moveItemTo(itemB);
        QCOMPARE(model.tabGroupOfItem(itemB)->id, docsId);

        // The tab group was removed.
        model.reset(modelData());
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(reviewId);
            model.removeTabGroup(reviewId);
            return true;
        });
        actions->moveItemTo(itemE);
        QCOMPARE(model.tabGroupOfItem(itemE)->id, specId);
        QCOMPARE(dialogCount, 4);
        QVERIFY(informs.isEmpty());
    }

    void fileEntriesToADestinationGoneMeanwhile()
    {
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(specId);
            Task api = *model.task(apiId);
            api.state = TaskState::Archived;
            model.setTask(api);
            return true;
        });
        actions->fileEntriesTo({entry1});
        QVERIFY(model.inboxEntry(entry1));
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE}));

        model.reset(modelData());
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(loginId, true);
            Task login = *model.task(loginId);
            login.trashedAt = trashedAt;
            model.setTask(login);
            return true;
        });
        actions->fileEntriesTo({entry1, entry2});
        QCOMPARE(dialogCount, 2);   // no tab group dialog
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));

        model.reset(modelData());
        expect<DestinationPicker>([this](DestinationPicker &picker) {
            picker.choose(specId);
            model.removeTask(apiId);
            return true;
        });
        actions->fileEntriesTo({entry1});
        QVERIFY(model.inboxEntry(entry1));
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());
        QVERIFY(informs.isEmpty());
    }

    // The store: a command that changes two files changes neither when one
    // cannot be changed.

    void refusedTaskFileStopsMovesAndFiling()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        // Login's file, as written by a newer version: the model keeps Login.
        const QString loginFile = store::taskPath(loginId);
        QVERIFY(writeFile(folder.filePath(loginFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","projectId":"%2","title":"Login"})")
                              .arg(loginId, backendId)
                              .toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, loginFile), kTimeout);
        QVERIFY(model.task(loginId));

        const QString refused =
            QStringLiteral("Task Login cannot be changed: its file could not be read or was written by a newer version.");
        // A sidebar drop of a tab group, out of Login and into it.
        actions->moveRow(SidebarModel::Kind::TabGroup, reviewId, apiId, QString());
        actions->moveRow(SidebarModel::Kind::TabGroup, specId, loginId, QString());
        // Items, by a drop and by Move to….
        actions->moveRow(SidebarModel::Kind::Item, itemE, docsId, QString());
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(specId);
            return true;
        });
        actions->moveItemTo(itemA);
        // Move to Task….
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(loginId);
            return true;
        });
        actions->moveTabGroupTo(specId);
        // Filing Inbox entries: by a drop, by Move to… into a new tab group,
        // and as a new tab group.
        actions->fileEntries({entry1}, docsId);
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(loginId, true);
            return true;
        });
        actions->fileEntriesTo({entry1, entry2});
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(loginId);
            return true;
        });
        QVERIFY(actions->newTabGroupFromEntries({entry1}).isEmpty());

        QCOMPARE(dialogCount, 4);   // the pickers; no tab group dialog
        QCOMPARE(informs, QStringList(8, refused));
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{specId}));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE}));
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));
        QVERIFY(settings->recentDestinations(workspaceDir).isEmpty());

        // Tasks whose files can be changed still take moves.
        actions->moveTabGroup(specId, buttonId, QString());
        QCOMPARE(tabGroupIds(model.task(buttonId)), (QStringList{specId}));
        QCOMPARE(informs.size(), qsizetype(8));
        actions->setStore(nullptr);
    }

    void refusedInboxFileStopsFiling()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        // The first entry's file can no longer be read: the model keeps it.
        const QString entryFile = store::inboxPath(entry1);
        QVERIFY(writeFile(folder.filePath(entryFile), "{ not json"));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, entryFile), kTimeout);
        QVERIFY(model.inboxEntry(entry1));

        actions->fileEntries({entry2, entry1}, specId);
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(apiId);
            return true;
        });
        QVERIFY(actions->newTabGroupFromEntries({entry1}).isEmpty());
        const QString refused = QStringLiteral(
            "The Inbox entry X cannot be changed: its file could not be read or was written by a newer version.");
        QCOMPARE(informs, QStringList(2, refused));
        QCOMPARE(dialogCount, 1);
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE}));
        QCOMPARE(tabGroupIds(model.task(apiId)), (QStringList{specId}));
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));

        // The other entries still file.
        actions->fileEntries({entry2}, specId);
        QCOMPARE(itemIds(model.tabGroup(specId)), (QStringList{itemE, entryItem2}));
        QVERIFY(!model.inboxEntry(entry2));
        QCOMPARE(informs.size(), qsizetype(2));
        actions->setStore(nullptr);
    }

    // The sample opens read-only: commands change the model, and nothing is
    // written.
    void readOnlySampleTakesCommands()
    {
        const QString sampleWork = QStringLiteral("a0000000-0000-4000-8000-000000000001");
        const QString sampleReview = QStringLiteral("d0000000-0000-4000-8000-000000000001");
        const QString sampleReviewTask = QStringLiteral("c0000000-0000-4000-8000-000000000001");
        const QString sampleMockups = QStringLiteral("d0000000-0000-4000-8000-000000000005");
        const QString sampleRedesign = QStringLiteral("c0000000-0000-4000-8000-000000000004");
        const QString samplePipeline = QStringLiteral("e0000000-0000-4000-8000-000000000002");
        const QString sampleVector = QStringLiteral("f0000000-0000-4000-8000-000000000001");
        const QString resources = QStringLiteral(":/sample");
        const QString sourceTree = QStringLiteral(MP_SAMPLE_DIR);
        const std::map<QString, QByteArray> resourceFiles = filesOf(resources);
        const std::map<QString, QByteArray> sourceFiles = filesOf(sourceTree);
        QVERIFY(!resourceFiles.empty());

        Model sample;
        Store store(sample);
        QVERIFY(store.open(resources).opened);
        QVERIFY(store.isReadOnly());
        EntityActions sampleActions(sample, *settings, kinds, nullptr);
        sampleActions.setStore(&store);
        sampleActions.setInform([this](const QString &text) { informs << text; });
        sampleActions.setConfirm([](const QString &) { return true; });
        sampleActions.setModifiers([] { return Qt::KeyboardModifiers(Qt::ShiftModifier); });
        sampleActions.setExec([](QDialog &dialog) {
            if (auto *group = qobject_cast<GroupDialog *>(&dialog)) {
                group->setName(QStringLiteral("Office"));
                return true;
            }
            return false;
        });

        sampleActions.editGroup(sampleWork);
        QCOMPARE(sample.group(sampleWork)->name, QStringLiteral("Office"));
        sampleActions.moveTabGroup(sampleReview, sampleRedesign, QString());
        QCOMPARE(sample.taskOfTabGroup(sampleReview)->id, sampleRedesign);
        sampleActions.fileEntries({sampleVector}, sampleMockups);
        QVERIFY(!sample.inboxEntry(sampleVector));
        QCOMPARE(sample.tabGroup(sampleMockups)->items.back().config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://blog.example.com/vector-search-in-postgres"));
        sampleActions.removeItem(samplePipeline);
        QVERIFY(!sample.item(samplePipeline));
        sampleActions.trashTask(sampleReviewTask);
        QVERIFY(sample.taskInTrash(sampleReviewTask));

        QVERIFY(informs.isEmpty());
        QVERIFY(store.isReadOnly());
        QVERIFY(store.problems().empty());
        QVERIFY(!store.hasUnsavedChanges());
        store.flush();
        QVERIFY(filesOf(resources) == resourceFiles);
        QVERIFY(filesOf(sourceTree) == sourceFiles);
    }

    // Menus.

    void rowMenus()
    {
        QMenu inbox;
        actions->fillMenu(&inbox, SidebarModel::Kind::Inbox, kInboxId);
        QCOMPARE(texts(inbox), (QStringList{QStringLiteral("Open")}));

        // The Trash: Open, then Empty Trash…, enabled while it holds
        // something, as the fixture's does.
        QVERIFY(actions->trashedProjectCount() + actions->trashedTaskCount() > 0);
        QMenu trash;
        actions->fillMenu(&trash, SidebarModel::Kind::Trash, kTrashId);
        QCOMPARE(texts(trash), (QStringList{QStringLiteral("Open"), QStringLiteral("-"), QStringLiteral("Empty Trash…")}));
        QVERIFY(trash.actions().constLast()->isEnabled());
        QSignalSpy opened(actions.get(), &EntityActions::openTrashRequested);
        trash.actions().constFirst()->trigger();
        QCOMPARE(opened.size(), 1);

        QMenu group;
        actions->fillMenu(&group, SidebarModel::Kind::Group, workId);
        QCOMPARE(texts(group), (QStringList{QStringLiteral("New Project…"), QStringLiteral("-"),
                                            QStringLiteral("Expand All Children"),
                                            QStringLiteral("Collapse All Children"), QStringLiteral("-"),
                                            QStringLiteral("Edit Group…"), QStringLiteral("-"),
                                            QStringLiteral("Delete Group…")}));

        QMenu project;
        actions->fillMenu(&project, SidebarModel::Kind::Project, backendId);
        QCOMPARE(texts(project),
                 (QStringList{QStringLiteral("New Task…"), QStringLiteral("-"), QStringLiteral("Expand All Children"),
                              QStringLiteral("Collapse All Children"), QStringLiteral("-"),
                              QStringLiteral("Edit Project…"), QStringLiteral("Move to Group ▸"), QStringLiteral("-"),
                              QStringLiteral("Delete Project…")}));
        QMenu *groups = submenuNamed(project, QStringLiteral("Move to Group"));
        QVERIFY(groups);
        QCOMPARE(texts(*groups), (QStringList{QStringLiteral("Home")}));

        QMenu task;
        actions->fillMenu(&task, SidebarModel::Kind::Task, deployId);
        QCOMPARE(texts(task), (QStringList{QStringLiteral("New Tab Group…"), QStringLiteral("-"),
                                           QStringLiteral("Collapse Other Tasks"),
                                           QStringLiteral("Expand Tab Groups"),
                                           QStringLiteral("Collapse Tab Groups"), QStringLiteral("-"),
                                           QStringLiteral("Edit Task…"), QStringLiteral("State ▸"),
                                           QStringLiteral("-"), QStringLiteral("Delete Task…")}));
        QMenu *states = submenuNamed(task, QStringLiteral("State"));
        QVERIFY(states);
        QCOMPARE(texts(*states),
                 (QStringList{QStringLiteral("Active"), QStringLiteral("Done"), QStringLiteral("Archived")}));
        for (const QAction *action : states->actions()) {
            QVERIFY(action->isCheckable());
            QCOMPARE(action->isChecked(), action->text() == QStringLiteral("Done"));
        }

        QMenu tabGroup;
        actions->fillMenu(&tabGroup, SidebarModel::Kind::TabGroup, docsId);
        // Without an opener, no Open in Browser.
        QCOMPARE(texts(tabGroup),
                 (QStringList{QStringLiteral("Open"), QStringLiteral("Copy All Addresses"), QStringLiteral("-"),
                              QStringLiteral("New Web Page…"), QStringLiteral("New Markdown Note"),
                              QStringLiteral("-"), QStringLiteral("Edit Tab Group…"),
                              QStringLiteral("Move to Task…"), QStringLiteral("-"),
                              QStringLiteral("Remove Tab Group…")}));
        BrowserOpener opener;
        actions->setBrowserOpener(&opener);
        QMenu withOpener;
        actions->fillMenu(&withOpener, SidebarModel::Kind::TabGroup, docsId);
        QCOMPARE(texts(withOpener).mid(0, 3),
                 (QStringList{QStringLiteral("Open"), opener.actionText(), QStringLiteral("Copy All Addresses")}));
        actions->setBrowserOpener(nullptr);

        QMenu item;
        actions->fillMenu(&item, SidebarModel::Kind::Item, itemB);
        // Without page views, no Reload or Back to Saved; without an opener,
        // no Open in Browser.
        QCOMPARE(texts(item), (QStringList{QStringLiteral("Open"), QStringLiteral("-"), QStringLiteral("Copy Address"),
                                           QStringLiteral("Add to Focus ▸"), QStringLiteral("Add to Favorites"), QStringLiteral("-"),
                                           QStringLiteral("Edit Item…"),
                                           QStringLiteral("Move to…"), QStringLiteral("-"),
                                           QStringLiteral("Remove Item…")}));

        // Unknown ids get nothing.
        QMenu none;
        actions->fillMenu(&none, SidebarModel::Kind::Task, QStringLiteral("unknown"));
        actions->fillMenu(&none, SidebarModel::Kind::Item, docsId);
        QVERIFY(none.isEmpty());
        actions->fillMenu(nullptr, SidebarModel::Kind::Group, workId);
    }

    void menuCommandsRun()
    {
        bool inboxOpened = false;
        std::vector<std::pair<QString, QString>> opened;
        connect(actions.get(), &EntityActions::openInboxRequested, this, [&inboxOpened] { inboxOpened = true; });
        connect(actions.get(), &EntityActions::openTabGroupRequested, this,
                [&opened](const QString &tabGroupId, const QString &itemId) { opened.emplace_back(tabGroupId, itemId); });

        QMenu inbox;
        actions->fillMenu(&inbox, SidebarModel::Kind::Inbox, kInboxId);
        actionNamed(inbox, QStringLiteral("Open"))->trigger();
        QVERIFY(inboxOpened);

        QMenu tabGroup;
        actions->fillMenu(&tabGroup, SidebarModel::Kind::TabGroup, docsId);
        actionNamed(tabGroup, QStringLiteral("Open"))->trigger();
        actionNamed(tabGroup, QStringLiteral("New Markdown Note"))->trigger();
        QCOMPARE(model.tabGroup(docsId)->items.size(), std::size_t(4));
        QCOMPARE(model.tabGroup(docsId)->items.back().kind, QStringLiteral("markdown"));

        QMenu item;
        actions->fillMenu(&item, SidebarModel::Kind::Item, itemB);
        actionNamed(item, QStringLiteral("Open"))->trigger();
        QCOMPARE(opened.size(), std::size_t(2));
        QCOMPARE(opened[0], std::make_pair(docsId, QString()));
        QCOMPARE(opened[1], std::make_pair(docsId, itemB));

        QMenu task;
        actions->fillMenu(&task, SidebarModel::Kind::Task, loginId);
        QSignalSpy collapseOthers(actions.get(), &EntityActions::collapseOtherTasksRequested);
        actionNamed(task, QStringLiteral("Collapse Other Tasks"))->trigger();
        QCOMPARE(collapseOthers.size(), 1);
        QCOMPARE(collapseOthers.first().first().toString(), loginId);
        QSignalSpy expansion(actions.get(), &EntityActions::tabGroupsExpansionRequested);
        actionNamed(task, QStringLiteral("Expand Tab Groups"))->trigger();
        actionNamed(task, QStringLiteral("Collapse Tab Groups"))->trigger();
        QCOMPARE(expansion.size(), 2);
        QCOMPARE(expansion.at(0).at(0).toString(), loginId);
        QCOMPARE(expansion.at(0).at(1).toBool(), true);
        QCOMPARE(expansion.at(1).at(0).toString(), loginId);
        QCOMPARE(expansion.at(1).at(1).toBool(), false);

        // Expand and Collapse All Children name their row, and are disabled
        // for a row without children.
        QSignalSpy children(actions.get(), &EntityActions::childrenExpansionRequested);
        QMenu group;
        actions->fillMenu(&group, SidebarModel::Kind::Group, workId);
        actionNamed(group, QStringLiteral("Expand All Children"))->trigger();
        actionNamed(group, QStringLiteral("Collapse All Children"))->trigger();
        QCOMPARE(children.size(), 2);
        QCOMPARE(children.at(0).at(0).toString(), workId);
        QCOMPARE(children.at(0).at(1).toBool(), true);
        QCOMPARE(children.at(1).at(0).toString(), workId);
        QCOMPARE(children.at(1).at(1).toBool(), false);
        Group empty;
        empty.id = QStringLiteral("g-empty");
        empty.name = QStringLiteral("Empty");
        model.setGroup(empty);
        QMenu emptyGroup;
        actions->fillMenu(&emptyGroup, SidebarModel::Kind::Group, empty.id);
        QVERIFY(!actionNamed(emptyGroup, QStringLiteral("Expand All Children"))->isEnabled());
        QVERIFY(!actionNamed(emptyGroup, QStringLiteral("Collapse All Children"))->isEnabled());

        actionNamed(*submenuNamed(task, QStringLiteral("State")), QStringLiteral("Archived"))->trigger();
        QCOMPARE(model.task(loginId)->state, TaskState::Archived);
        actionNamed(task, QStringLiteral("Delete Task…"))->trigger();
        QVERIFY(model.task(loginId)->isTrashed());

        QMenu project;
        actions->fillMenu(&project, SidebarModel::Kind::Project, frontendId);
        actionNamed(*submenuNamed(project, QStringLiteral("Move to Group")), QStringLiteral("Home"))->trigger();
        QCOMPARE(model.project(frontendId)->groupId, homeId);
        QCOMPARE(model.project(frontendId)->order, 1);
        modifiers = Qt::ShiftModifier;
        actionNamed(project, QStringLiteral("Delete Project…"))->trigger();
        QVERIFY(!model.project(frontendId));
        QCOMPARE(questions.size(), 1);
    }

    // The menu of several rows holds the commands they share.
    void rowsMenus()
    {
        QMenu groups;
        actions->fillRowsMenu(&groups, SidebarModel::Kind::Group, {workId, homeId});
        QCOMPARE(texts(groups), QStringList{QStringLiteral("Delete 2 Groups…")});

        QMenu projects;
        actions->fillRowsMenu(&projects, SidebarModel::Kind::Project, {backendId, frontendId});
        QCOMPARE(texts(projects), (QStringList{QStringLiteral("Move to Group ▸"), QStringLiteral("-"),
                                               QStringLiteral("Delete 2 Projects…")}));
        QCOMPARE(texts(*submenuNamed(projects, QStringLiteral("Move to Group"))), QStringList{QStringLiteral("Home")});
        // Projects of two groups can go to either.
        QMenu twoGroups;
        actions->fillRowsMenu(&twoGroups, SidebarModel::Kind::Project, {frontendId, gardenId});
        QCOMPARE(texts(*submenuNamed(twoGroups, QStringLiteral("Move to Group"))),
                 (QStringList{QStringLiteral("Work"), QStringLiteral("Home")}));

        // A state is checked only when every task is in it.
        QMenu tasks;
        actions->fillRowsMenu(&tasks, SidebarModel::Kind::Task, {loginId, deployId});
        QCOMPARE(texts(tasks),
                 (QStringList{QStringLiteral("State ▸"), QStringLiteral("-"), QStringLiteral("Delete 2 Tasks…")}));
        for (const QAction *action : submenuNamed(tasks, QStringLiteral("State"))->actions())
            QVERIFY(!action->isChecked());
        QMenu active;
        actions->fillRowsMenu(&active, SidebarModel::Kind::Task, {loginId, apiId});
        for (const QAction *action : submenuNamed(active, QStringLiteral("State"))->actions())
            QCOMPARE(action->isChecked(), action->text() == QStringLiteral("Active"));

        QMenu tabGroups;
        actions->fillRowsMenu(&tabGroups, SidebarModel::Kind::TabGroup, {docsId, specId});
        QCOMPARE(texts(tabGroups),
                 (QStringList{QStringLiteral("Copy All Addresses"), QStringLiteral("-"), QStringLiteral("Move to Task…"),
                              QStringLiteral("-"), QStringLiteral("Remove 2 Tab Groups…")}));

        QMenu items;
        actions->fillRowsMenu(&items, SidebarModel::Kind::Item, {itemA, itemE});
        QCOMPARE(texts(items),
                 (QStringList{QStringLiteral("Copy Addresses"), QStringLiteral("Add to Focus ▸"), QStringLiteral("Add to Favorites"), QStringLiteral("-"),
                              QStringLiteral("Move to…"), QStringLiteral("-"), QStringLiteral("Remove 2 Items…")}));

        BrowserOpener opener;
        actions->setBrowserOpener(&opener);
        QMenu tabGroupsWithOpener;
        actions->fillRowsMenu(&tabGroupsWithOpener, SidebarModel::Kind::TabGroup, {docsId, specId});
        QCOMPARE(texts(tabGroupsWithOpener).first(), opener.actionText());
        QMenu itemsWithOpener;
        actions->fillRowsMenu(&itemsWithOpener, SidebarModel::Kind::Item, {itemA, itemE});
        QCOMPARE(texts(itemsWithOpener).mid(0, 2), (QStringList{QStringLiteral("Copy Addresses"), opener.actionText()}));
        actions->setBrowserOpener(nullptr);

        // One row: its own menu.
        QMenu one;
        QMenu own;
        actions->fillRowsMenu(&one, SidebarModel::Kind::Task, {loginId});
        actions->fillMenu(&own, SidebarModel::Kind::Task, loginId);
        QCOMPARE(texts(one), texts(own));

        QMenu none;
        actions->fillRowsMenu(&none, SidebarModel::Kind::Task, {});
        actions->fillRowsMenu(&none, SidebarModel::Kind::Inbox, {kInboxId, kTrashId});
        QVERIFY(none.isEmpty());
        actions->fillRowsMenu(nullptr, SidebarModel::Kind::Task, {loginId, apiId});
    }

    void rowsMenuCommandsRun()
    {
        QMenu tasks;
        actions->fillRowsMenu(&tasks, SidebarModel::Kind::Task, {loginId, apiId});
        actionNamed(*submenuNamed(tasks, QStringLiteral("State")), QStringLiteral("Done"))->trigger();
        QCOMPARE(model.task(loginId)->state, TaskState::Done);
        QCOMPARE(model.task(apiId)->state, TaskState::Done);
        actionNamed(tasks, QStringLiteral("Delete 2 Tasks…"))->trigger();
        QVERIFY(model.task(loginId)->isTrashed());
        QVERIFY(model.task(apiId)->isTrashed());
        model.reset(modelData());

        QMenu projects;
        actions->fillRowsMenu(&projects, SidebarModel::Kind::Project, {backendId, frontendId});
        actionNamed(*submenuNamed(projects, QStringLiteral("Move to Group")), QStringLiteral("Home"))->trigger();
        QCOMPARE(model.project(backendId)->groupId, homeId);
        QCOMPARE(model.project(frontendId)->groupId, homeId);

        QMenu tabGroups;
        actions->fillRowsMenu(&tabGroups, SidebarModel::Kind::TabGroup, {docsId, specId});
        actionNamed(tabGroups, QStringLiteral("Copy All Addresses"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(),
                 QStringLiteral("https://example.com/A\nhttps://example.com/B\nhttps://example.com/C\n"
                                "https://example.com/E"));

        QMenu items;
        actions->fillRowsMenu(&items, SidebarModel::Kind::Item, {itemA, itemE});
        actionNamed(items, QStringLiteral("Copy Addresses"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("https://example.com/A\nhttps://example.com/E"));

        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        actions->setBrowserOpener(&opener);
        QMenu withOpener;
        actions->fillRowsMenu(&withOpener, SidebarModel::Kind::Item, {itemA, itemE});
        actionNamed(withOpener, opener.actionText())->trigger();
        QCOMPARE(opened, (QList<QUrl>{QUrl(QStringLiteral("https://example.com/A")),
                                      QUrl(QStringLiteral("https://example.com/E"))}));
        actions->setBrowserOpener(nullptr);

        actionNamed(items, QStringLiteral("Remove 2 Items…"))->trigger();
        QCOMPARE(questions, (QStringList{QStringLiteral("Remove 2 items?")}));
        QVERIFY(!model.item(itemA));
        QVERIFY(!model.item(itemE));
    }

    // Reload and Back to Saved reach the page views of open tab groups, as
    // in the tab's menu.
    void itemPageCommandsReachOpenViews()
    {
        FakeView a;
        FakeView b;
        b.away = true;
        actions->setItemViews([&](const QString &id) -> ItemView * {
            if (id == itemA)
                return &a;
            return id == itemB ? &b : nullptr;
        });

        // No view: neither command.
        QMenu closed;
        actions->fillMenu(&closed, SidebarModel::Kind::Item, itemC);
        QVERIFY(!actionNamed(closed, QStringLiteral("Reload")));
        QVERIFY(!actionNamed(closed, QStringLiteral("Back to Saved")));

        QMenu one;
        actions->fillMenu(&one, SidebarModel::Kind::Item, itemA);
        QCOMPARE(texts(one), (QStringList{QStringLiteral("Open"), QStringLiteral("-"), QStringLiteral("Reload"),
                                          QStringLiteral("Back to Saved"), QStringLiteral("Rename to Page Title"),
                                          QStringLiteral("-"), QStringLiteral("Copy Address"),
                                          QStringLiteral("Add to Focus ▸"), QStringLiteral("Add to Favorites"), QStringLiteral("-"),
                                          QStringLiteral("Edit Item…"), QStringLiteral("Move to…"),
                                          QStringLiteral("-"), QStringLiteral("Remove Item…")}));
        // At its saved address: nothing to go back to. No page title.
        QVERIFY(!actionNamed(one, QStringLiteral("Back to Saved"))->isEnabled());
        QVERIFY(!actionNamed(one, QStringLiteral("Rename to Page Title"))->isEnabled());

        QMenu several;
        actions->fillRowsMenu(&several, SidebarModel::Kind::Item, {itemA, itemB, itemC});
        QVERIFY(actionNamed(several, QStringLiteral("Back to Saved"))->isEnabled());
        actionNamed(several, QStringLiteral("Reload"))->trigger();
        actionNamed(several, QStringLiteral("Back to Saved"))->trigger();
        QCOMPARE(a.reloads, 1);
        QCOMPARE(b.reloads, 1);
        QCOMPARE(a.backs, 1);
        QCOMPARE(b.backs, 1);

        // Rename to Page Titles renames the items whose page shows another
        // title, and keeps titleFromPage.
        a.title = model.item(itemA)->title;
        b.title = QStringLiteral("Page B");
        const bool fromPage = model.item(itemB)->titleFromPage;
        QMenu titled;
        actions->fillRowsMenu(&titled, SidebarModel::Kind::Item, {itemA, itemB});
        QAction *rename = actionNamed(titled, QStringLiteral("Rename to Page Titles"));
        QVERIFY(rename->isEnabled());
        const QString titleA = model.item(itemA)->title;
        rename->trigger();
        QCOMPARE(model.item(itemA)->title, titleA);
        QCOMPARE(model.item(itemB)->title, QStringLiteral("Page B"));
        QCOMPARE(model.item(itemB)->titleFromPage, fromPage);
        QMenu renamed;
        actions->fillMenu(&renamed, SidebarModel::Kind::Item, itemB);
        QVERIFY(!actionNamed(renamed, QStringLiteral("Rename to Page Title"))->isEnabled());

        // Light views, such as notes, have neither.
        a.heavy = false;
        b.heavy = false;
        QMenu light;
        actions->fillRowsMenu(&light, SidebarModel::Kind::Item, {itemA, itemB});
        QVERIFY(!actionNamed(light, QStringLiteral("Reload")));
        actions->setItemViews({});
    }

    void trashMenus()
    {
        QMenu project;
        actions->fillTrashMenu(&project, SidebarModel::Kind::Project, oldId);
        QCOMPARE(texts(project),
                 (QStringList{QStringLiteral("Restore"), QStringLiteral("-"), QStringLiteral("Delete Permanently…"),
                              QStringLiteral("-"), QStringLiteral("Empty Trash…")}));
        QMenu task;
        actions->fillTrashMenu(&task, SidebarModel::Kind::Task, cacheId);
        QCOMPARE(texts(task), texts(project));

        actionNamed(task, QStringLiteral("Restore"))->trigger();
        QVERIFY(!model.task(cacheId)->isTrashed());
        actionNamed(project, QStringLiteral("Delete Permanently…"))->trigger();
        QCOMPARE(questions.last(), QStringLiteral("Delete project Old and its 1 task?"));
        QVERIFY(!model.project(oldId));

        // Nothing chosen, or nothing known: Empty Trash… alone.
        QMenu none;
        actions->fillTrashMenu(&none, SidebarModel::Kind::Group, workId);
        QCOMPARE(texts(none), QStringList{QStringLiteral("Empty Trash…")});
        QMenu unknown;
        actions->fillTrashMenu(&unknown, SidebarModel::Kind::Task, QStringLiteral("unknown"));
        QCOMPARE(texts(unknown), QStringList{QStringLiteral("Empty Trash…")});
    }

    void addMenu()
    {
        const auto enabled = [this](SidebarModel::Kind kind, const QString &id) {
            QMenu menu;
            actions->fillAddMenu(&menu, kind, id);
            QStringList result;
            for (const QAction *action : menu.actions()) {
                if (action->isSeparator())
                    result << QStringLiteral("-");
                else
                    result << (action->isEnabled() ? action->text() : QStringLiteral("(%1)").arg(action->text()));
            }
            return result;
        };
        const QStringList all{QStringLiteral("New Group…"), QStringLiteral("New Project…"),
                              QStringLiteral("New Task…"),  QStringLiteral("New Tab Group…"),
                              QStringLiteral("-"),          QStringLiteral("New Focus Tab Group…")};
        QCOMPARE(enabled(SidebarModel::Kind::Item, itemA), all);
        QCOMPARE(enabled(SidebarModel::Kind::TabGroup, docsId), all);
        QCOMPARE(enabled(SidebarModel::Kind::Task, loginId), all);
        QCOMPARE(enabled(SidebarModel::Kind::Project, backendId),
                 (QStringList{QStringLiteral("New Group…"), QStringLiteral("New Project…"),
                              QStringLiteral("New Task…"), QStringLiteral("(New Tab Group…)"), QStringLiteral("-"),
                              QStringLiteral("New Focus Tab Group…")}));
        QCOMPARE(enabled(SidebarModel::Kind::Group, workId),
                 (QStringList{QStringLiteral("New Group…"), QStringLiteral("New Project…"),
                              QStringLiteral("(New Task…)"), QStringLiteral("(New Tab Group…)"), QStringLiteral("-"),
                              QStringLiteral("New Focus Tab Group…")}));
        const QStringList groupOnly{QStringLiteral("New Group…"),      QStringLiteral("(New Project…)"),
                                    QStringLiteral("(New Task…)"),     QStringLiteral("(New Tab Group…)"),
                                    QStringLiteral("-"),               QStringLiteral("New Focus Tab Group…")};
        QCOMPARE(enabled(SidebarModel::Kind::Inbox, kInboxId), groupOnly);
        QCOMPARE(enabled(SidebarModel::Kind::Trash, kTrashId), groupOnly);
        QCOMPARE(enabled(SidebarModel::Kind::Focus, kFocusId), groupOnly);
        QCOMPARE(enabled(SidebarModel::Kind::Task, QStringLiteral("unknown")), groupOnly);

        // Each runs for the selected row's parent.
        QMenu menu;
        actions->fillAddMenu(&menu, SidebarModel::Kind::Item, itemA);
        expect<TabGroupDialog>([](TabGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Added"));
            return true;
        });
        expect<ProjectDialog>([](ProjectDialog &dialog) {
            dialog.setName(QStringLiteral("Added"));
            return true;
        });
        actionNamed(menu, QStringLiteral("New Tab Group…"))->trigger();
        actionNamed(menu, QStringLiteral("New Project…"))->trigger();
        QCOMPARE(model.task(loginId)->tabGroups.size(), std::size_t(3));
        QCOMPARE(model.projectsOfGroup(workId).size(), std::size_t(4));
    }

    // The tabs of an open tab group.

    void addItemAsGiven()
    {
        Item added = item(QStringLiteral("e0000000-0000-4000-8000-000000000010"), QStringLiteral("X"));
        added.addedAt.clear();
        QCOMPARE(actions->addItem(docsId, added, itemB), added.id);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, added.id, itemB, itemC}));
        const Item *stored = model.item(added.id);
        QCOMPARE(stored->title, QStringLiteral("X"));
        QVERIFY(!stored->addedAt.isEmpty());
        QVERIFY(createdRows.empty());

        // A given addedAt stays; an unknown beforeId is the end; an empty id
        // gets a new one.
        Item second = item(QString(), QStringLiteral("Y"));
        const QString id = actions->addItem(docsId, second, QStringLiteral("unknown"));
        QVERIFY(!id.isEmpty());
        QCOMPARE(itemIds(model.tabGroup(docsId)).last(), id);
        QCOMPARE(model.item(id)->addedAt, QStringLiteral("2026-12-01T10:00:00Z"));

        // An id in use, or an unknown tab group: nothing.
        QVERIFY(actions->addItem(docsId, item(itemD, QStringLiteral("D again")), QString()).isEmpty());
        QVERIFY(actions->addItem(QStringLiteral("unknown"), item(QString(), QStringLiteral("Z")), QString()).isEmpty());
        QCOMPARE(model.tabGroup(docsId)->items.size(), std::size_t(5));
        QCOMPARE(model.item(itemD)->title, QStringLiteral("D"));
    }

    void addPageFromAnAddress()
    {
        const QString id = actions->addPage(docsId, QUrl(QStringLiteral("https://www.example.org/page")));
        QVERIFY(!id.isEmpty());
        const Item *page = model.item(id);
        QCOMPARE(page->kind, QStringLiteral("web"));
        QCOMPARE(page->config.value(QStringLiteral("url")).toString(), QStringLiteral("https://www.example.org/page"));
        QCOMPARE(page->title, QStringLiteral("example.org"));
        QVERIFY(page->titleFromPage);
        QCOMPARE(itemIds(model.tabGroup(docsId)).last(), id);
        QVERIFY(createdRows.empty());

        // With a title, a place and an id, as Keep passes them.
        const QString kept = QStringLiteral("e0000000-0000-4000-8000-000000000011");
        QCOMPARE(actions->addPage(docsId, QUrl(QStringLiteral("https://example.org/kept")), QStringLiteral("Kept"),
                                  itemB, kept),
                 kept);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, kept, itemB, itemC, id}));
        QCOMPARE(model.item(kept)->title, QStringLiteral("Kept"));
        QVERIFY(model.item(kept)->titleFromPage);

        // An address no kind takes.
        QVERIFY(actions->addPage(docsId, QUrl(QStringLiteral("ftp://files.example.org/x"))).isEmpty());
        QVERIFY(actions->addPage(docsId, QUrl()).isEmpty());
        QCOMPARE(model.tabGroup(docsId)->items.size(), std::size_t(5));
    }

    void addPagesThroughThePicker()
    {
        QString title;
        QString offered;
        expect<DestinationPicker>([&title, &offered](DestinationPicker &picker) {
            title = picker.windowTitle();
            offered = picker.chosenId();
            picker.choose(reviewId);
            return true;
        });
        const QStringList added = actions->addPagesTo({QUrl(QStringLiteral("https://example.org/one")),
                                                       QUrl(QStringLiteral("ftp://files.example.org/x")),
                                                       QUrl(QStringLiteral("http://example.com/two"))});
        QCOMPARE(title, QStringLiteral("Add to"));
        // The picker starts at the Inbox.
        QCOMPARE(offered, kInboxId);
        // The address no kind takes is left out; the others keep their order.
        QCOMPARE(added.size(), 2);
        QCOMPARE(itemIds(model.tabGroup(reviewId)), (QStringList{itemD, added.at(0), added.at(1)}));
        QCOMPARE(model.item(added.at(0))->config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://example.org/one"));
        QCOMPARE(model.item(added.at(1))->config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("http://example.com/two"));
        QVERIFY(model.item(added.at(0))->titleFromPage);
        QCOMPARE(settings->recentDestinations(workspaceDir).first(), reviewId);

        // "New tab group in this task…": the tab group dialog, then the pages.
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(apiId, true);
            return true;
        });
        expect<TabGroupDialog>([](TabGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Links"));
            return true;
        });
        const QStringList more = actions->addPagesTo({QUrl(QStringLiteral("https://example.org/three"))});
        QCOMPARE(more.size(), 1);
        const TabGroup *links = model.tabGroupOfItem(more.first());
        QVERIFY(links);
        QCOMPARE(links->name, QStringLiteral("Links"));
        QCOMPARE(model.taskOfTabGroup(links->id)->id, apiId);
        QCOMPARE(settings->recentDestinations(workspaceDir).first(), links->id);

        // A click on the note on saved pages: nothing added, and the first
        // place that holds the page opens, with the page shown.
        {
            const std::size_t held = model.tabGroup(reviewId)->items.size();
            QSignalSpy opened(actions.get(), &EntityActions::openTabGroupRequested);
            QSignalSpy revealed(actions.get(), &EntityActions::revealRequested);
            expect<DestinationPicker>([](DestinationPicker &picker) {
                picker.showSaved();
                return false;
            });
            QVERIFY(actions->addPagesTo({QUrl(QStringLiteral("https://example.org/one"))}).isEmpty());
            QCOMPARE(model.tabGroup(reviewId)->items.size(), held);
            QCOMPARE(opened.size(), 1);
            QCOMPARE(opened.first().at(0).toString(), reviewId);
            QCOMPARE(opened.first().at(1).toString(), added.at(0));
            QCOMPARE(revealed.size(), 1);
            QCOMPARE(revealed.first().at(0).toString(), added.at(0));
        }

        // Cancelled: nothing added.
        const std::size_t before = model.tabGroup(reviewId)->items.size();
        expect<DestinationPicker>([](DestinationPicker &picker) {
            picker.choose(reviewId);
            return false;
        });
        QVERIFY(actions->addPagesTo({QUrl(QStringLiteral("https://example.org/four"))}).isEmpty());
        QCOMPARE(model.tabGroup(reviewId)->items.size(), before);

        // The Inbox: one entry per address, and no recent destination.
        const std::size_t entries = model.inboxEntries().size();
        const QString recent = settings->recentDestinations(workspaceDir).first();
        expect<DestinationPicker>([](DestinationPicker &picker) { return !picker.chosenId().isEmpty(); });
        const QStringList inboxed = actions->addPagesTo({QUrl(QStringLiteral("https://example.org/five")),
                                                         QUrl(QStringLiteral("https://example.org/six"))});
        QCOMPARE(inboxed.size(), 2);
        QCOMPARE(model.inboxEntries().size(), entries + 2);
        for (const QString &id : inboxed) {
            QVERIFY(!model.tabGroupOfItem(id));
            QVERIFY(model.anyItem(id));
            QVERIFY(model.anyItem(id)->titleFromPage);
        }
        QCOMPARE(model.anyItem(inboxed.at(1))->config.value(QStringLiteral("url")).toString(),
                 QStringLiteral("https://example.org/six"));
        QCOMPARE(settings->recentDestinations(workspaceDir).first(), recent);

        // A click on the note on a page saved in the Inbox: its entry is shown.
        {
            QString entryId;
            for (const InboxEntry *entry : model.inboxEntries()) {
                if (entry->item.id == inboxed.at(0))
                    entryId = entry->id;
            }
            QSignalSpy shown(actions.get(), &EntityActions::openInboxEntryRequested);
            expect<DestinationPicker>([](DestinationPicker &picker) {
                picker.showSaved();
                return false;
            });
            QVERIFY(actions->addPagesTo({QUrl(QStringLiteral("https://example.org/five"))}).isEmpty());
            QCOMPARE(model.inboxEntries().size(), entries + 2);
            QCOMPARE(shown.size(), 1);
            QCOMPARE(shown.first().at(0).toString(), entryId);
        }

        // No address a kind takes: no picker.
        QVERIFY(actions->addPagesTo({QUrl(QStringLiteral("ftp://files.example.org/x"))}).isEmpty());
        QVERIFY(actions->addPagesTo({}).isEmpty());
        QCOMPARE(dialogCount, 7);
    }

    void addBlankPage()
    {
        const QString id = actions->addBlankPage(docsId, itemC);
        QVERIFY(!id.isEmpty());
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, id, itemC}));
        const Item *page = model.item(id);
        QCOMPARE(page->kind, QStringLiteral("web"));
        QCOMPARE(page->title, QStringLiteral("New Page"));
        QVERIFY(page->titleFromPage);
        QVERIFY(page->config.isEmpty());
        QVERIFY(!page->addedAt.isEmpty());
        QVERIFY(actions->addBlankPage(QStringLiteral("unknown")).isEmpty());
    }

    void duplicateItem()
    {
        Item withProfile = *model.item(itemA);
        withProfile.profile = QStringLiteral("work");
        model.setItem(docsId, withProfile);
        const QString copy = actions->duplicateItem(itemA);
        QVERIFY(!copy.isEmpty());
        QVERIFY(copy != itemA);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, copy, itemB, itemC}));
        const Item *duplicate = model.item(copy);
        QCOMPARE(duplicate->title, QStringLiteral("A"));
        QCOMPARE(duplicate->config, model.item(itemA)->config);
        QCOMPARE(duplicate->profile, QStringLiteral("work"));
        QVERIFY(duplicate->addedAt != model.item(itemA)->addedAt);

        // The last item: at the end.
        const QString last = actions->duplicateItem(itemC);
        QCOMPARE(itemIds(model.tabGroup(docsId)).last(), last);
        QVERIFY(actions->duplicateItem(QStringLiteral("unknown")).isEmpty());
    }

    void setItemConfig()
    {
        QSignalSpy changed(&model, &Model::taskChanged);
        const QJsonObject config{{QStringLiteral("url"), QStringLiteral("https://example.com/A")},
                                 {QStringLiteral("zoom"), 1.5}};
        actions->setItemConfig(itemA, config);
        QCOMPARE(model.item(itemA)->config, config);
        QCOMPARE(changed.count(), 1);
        // Equal: nothing.
        actions->setItemConfig(itemA, config);
        QCOMPARE(changed.count(), 1);
        actions->setItemConfig(QStringLiteral("unknown"), config);
        QCOMPARE(changed.count(), 1);
        // The other fields stay.
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A"));
    }

    void setTitleFromPage()
    {
        QSignalSpy changed(&model, &Model::taskChanged);
        // Not while titleFromPage is clear.
        actions->setTitleFromPage(itemA, QStringLiteral("Page title"));
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A"));
        QCOMPARE(changed.count(), 0);

        Item following = *model.item(itemA);
        following.titleFromPage = true;
        model.setItem(docsId, following);
        actions->setTitleFromPage(itemA, QStringLiteral("Page title"));
        QCOMPARE(model.item(itemA)->title, QStringLiteral("Page title"));
        QVERIFY(model.item(itemA)->titleFromPage);
        QCOMPARE(changed.count(), 2);
        // Equal or empty: nothing.
        actions->setTitleFromPage(itemA, QStringLiteral("Page title"));
        actions->setTitleFromPage(itemA, QString());
        QCOMPARE(changed.count(), 2);
        QCOMPARE(model.item(itemA)->title, QStringLiteral("Page title"));
    }

    void copyAllAddresses()
    {
        Item note;
        note.id = QStringLiteral("e0000000-0000-4000-8000-000000000012");
        note.kind = QStringLiteral("markdown");
        note.title = QStringLiteral("Notes");
        model.setItem(docsId, note);
        QApplication::clipboard()->setText(QStringLiteral("before"));
        actions->copyAllAddresses(docsId);
        QCOMPARE(QApplication::clipboard()->text(),
                 QStringLiteral("https://example.com/A\nhttps://example.com/B\nhttps://example.com/C"));

        // No addresses, or no tab group: the clipboard stays.
        TabGroup empty = *model.tabGroup(reviewId);
        empty.items.clear();
        model.setTabGroup(loginId, empty);
        QApplication::clipboard()->setText(QStringLiteral("before"));
        actions->copyAllAddresses(reviewId);
        actions->copyAllAddresses(QStringLiteral("unknown"));
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("before"));

        // From the menu.
        QMenu menu;
        actions->fillMenu(&menu, SidebarModel::Kind::TabGroup, specId);
        actionNamed(menu, QStringLiteral("Copy All Addresses"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("https://example.com/E"));
    }

    void openInBrowser()
    {
        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        // Without an opener: nothing.
        actions->openInBrowser(docsId);
        QVERIFY(opened.isEmpty());
        actions->setBrowserOpener(&opener);
        actions->openInBrowser(docsId);
        QCOMPARE(opened, (QList<QUrl>{QUrl(QStringLiteral("https://example.com/A")),
                                      QUrl(QStringLiteral("https://example.com/B")),
                                      QUrl(QStringLiteral("https://example.com/C"))}));
        QMenu menu;
        actions->fillMenu(&menu, SidebarModel::Kind::TabGroup, specId);
        actionNamed(menu, opener.actionText())->trigger();
        QCOMPARE(opened.last(), QUrl(QStringLiteral("https://example.com/E")));
        actions->setBrowserOpener(nullptr);
    }

    // Open in Browser keeps to the default browser while the extension is
    // connected, and Open in Chrome, shown only then, sends the tab group
    // to the extension with its name.
    void openInChrome()
    {
        struct Link : ExtensionLink {
            bool extensionConnected() const override { return connected; }
            void openTabs(const QList<QUrl> &urls, const QString &groupName, const QString &) override
            {
                sent << urls;
                names << groupName;
            }
            bool connected = false;
            QList<QUrl> sent;
            QStringList names;
        } link;
        BrowserOpener opener;
        opener.setExtension(&link);
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        actions->setBrowserOpener(&opener);

        QMenu disconnected;
        actions->fillMenu(&disconnected, SidebarModel::Kind::TabGroup, specId);
        QVERIFY(!actionNamed(disconnected, opener.chromeActionText()));

        link.connected = true;
        QMenu menu;
        actions->fillMenu(&menu, SidebarModel::Kind::TabGroup, specId);
        actionNamed(menu, opener.actionText())->trigger();
        QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral("https://example.com/E"))});
        QVERIFY(link.sent.isEmpty());
        QAction *chrome = actionNamed(menu, opener.chromeActionText());
        QVERIFY(chrome);
        chrome->trigger();
        QCOMPARE(link.sent, QList<QUrl>{QUrl(QStringLiteral("https://example.com/E"))});
        QCOMPARE(link.names.size(), qsizetype(1));
        QVERIFY(!link.names.first().isEmpty());
        QCOMPARE(opened.size(), qsizetype(1));
        actions->setBrowserOpener(nullptr);
    }

    // A task file that cannot be changed takes none of the tab commands.
    void refusedTaskFileStopsTabCommands()
    {
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString loginFile = store::taskPath(loginId);
        QVERIFY(writeFile(folder.filePath(loginFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","projectId":"%2","title":"Login"})")
                              .arg(loginId, backendId)
                              .toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, loginFile), kTimeout);

        QVERIFY(actions->addItem(docsId, item(QString(), QStringLiteral("X")), QString()).isEmpty());
        QVERIFY(actions->addPage(docsId, QUrl(QStringLiteral("https://example.org/"))).isEmpty());
        QVERIFY(actions->addBlankPage(docsId).isEmpty());
        QVERIFY(actions->duplicateItem(itemA).isEmpty());
        actions->setItemConfig(itemA, {{QStringLiteral("url"), QStringLiteral("https://example.org/")}});
        const QString refused =
            QStringLiteral("Task Login cannot be changed: its file could not be read or was written by a newer version.");
        QCOMPARE(informs, QStringList(5, refused));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QCOMPARE(model.item(itemA)->config.value(QStringLiteral("url")).toString(), QStringLiteral("https://example.com/A"));

        // Another task still takes them.
        QVERIFY(!actions->addBlankPage(specId).isEmpty());
        QCOMPARE(informs.size(), qsizetype(5));
        actions->setStore(nullptr);
    }

    // Pages report titles on their own: a task file that cannot be changed
    // keeps its title without telling the user.
    void refusedTaskFileKeepsPageTitlesQuietly()
    {
        Item following = *model.item(itemA);
        following.titleFromPage = true;
        model.setItem(docsId, following);
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString loginFile = store::taskPath(loginId);
        QVERIFY(writeFile(folder.filePath(loginFile), "{ not json"));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, loginFile), kTimeout);

        actions->setTitleFromPage(itemA, QStringLiteral("Page title"));
        QCOMPARE(model.item(itemA)->title, QStringLiteral("A"));
        QVERIFY(informs.isEmpty());
        actions->setStore(nullptr);
    }

    // A focus tab group shows Inbox items, whose pages save their config
    // and titles into their entries.
    void setItemConfigAndTitleOfAnInboxItem()
    {
        QSignalSpy tasks(&model, &Model::taskChanged);
        QSignalSpy entries(&model, &Model::inboxEntryChanged);
        const QJsonObject config{{QStringLiteral("url"), QStringLiteral("https://example.com/X")},
                                 {QStringLiteral("zoom"), 1.25}};
        actions->setItemConfig(entryItem1, config);
        QCOMPARE(model.anyItem(entryItem1)->config, config);
        QCOMPARE(model.inboxEntry(entry1)->item.config, config);
        QCOMPARE(entries.count(), 1);
        QCOMPARE(entries.at(0).at(0).toString(), entry1);
        actions->setItemConfig(entryItem1, config);
        QCOMPARE(entries.count(), 1);

        // Not while titleFromPage is clear.
        actions->setTitleFromPage(entryItem1, QStringLiteral("Page title"));
        QCOMPARE(model.anyItem(entryItem1)->title, QStringLiteral("X"));
        InboxEntry following = *model.inboxEntry(entry1);
        following.item.titleFromPage = true;
        model.setInboxEntry(following);
        actions->setTitleFromPage(entryItem1, QStringLiteral("Page title"));
        QCOMPARE(model.anyItem(entryItem1)->title, QStringLiteral("Page title"));
        QVERIFY(model.anyItem(entryItem1)->titleFromPage);
        QCOMPARE(model.anyItem(entryItem1)->config, config);
        QCOMPARE(model.inboxEntry(entry1)->suggestedName, QStringLiteral("Research"));
        QCOMPARE(entries.count(), 3);
        QCOMPARE(tasks.count(), 0);
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));
    }

    // A blank page made by + in a focus tab group saves its first address,
    // and then follows the page's title.
    void blankPageInFocusSavesItsFirstAddress()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        const QString page = actions->addNewToFocus(focus1, QStringLiteral("web"));
        QVERIFY(!page.isEmpty());
        const QJsonObject config{{QStringLiteral("url"), QStringLiteral("https://first.example.com/")}};
        actions->setItemConfig(page, config);
        QCOMPARE(model.anyItem(page)->config, config);
        actions->setTitleFromPage(page, QStringLiteral("First"));
        QCOMPARE(model.anyItem(page)->title, QStringLiteral("First"));
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, page}));
        QVERIFY(informs.isEmpty());
    }

    // An Inbox file that cannot be changed keeps the item: a saved config
    // tells the user, a page's title does not.
    void refusedInboxFileKeepsItsItem()
    {
        InboxEntry following = *model.inboxEntry(entry1);
        following.item.titleFromPage = true;
        model.setInboxEntry(following);
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString entryFile = store::inboxPath(entry1);
        QVERIFY(writeFile(folder.filePath(entryFile), "{ not json"));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, entryFile), kTimeout);

        actions->setTitleFromPage(entryItem1, QStringLiteral("Page title"));
        QCOMPARE(model.anyItem(entryItem1)->title, QStringLiteral("X"));
        QVERIFY(informs.isEmpty());
        const QJsonObject before = model.anyItem(entryItem1)->config;
        actions->setItemConfig(entryItem1, {{QStringLiteral("url"), QStringLiteral("https://example.com/new")}});
        QCOMPARE(model.anyItem(entryItem1)->config, before);
        QCOMPARE(informs.size(), qsizetype(1));
        QVERIFY(informs.first().startsWith(QStringLiteral("The Inbox entry X cannot be changed")));
        actions->setStore(nullptr);
    }

    // Focus tab groups.

    // Pasted, dropped and kept addresses in a focus tab group: a web page
    // item in a new Inbox entry, made as addPage() makes it, and referenced
    // before an id or at the end.
    void addPageToFocus()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB}));
        const QString id = actions->addPageToFocus(focus1, QUrl(QStringLiteral("https://www.example.org/page")));
        QVERIFY(!id.isEmpty());
        QVERIFY(!model.item(id));
        const Item *page = model.anyItem(id);
        QVERIFY(page);
        QCOMPARE(page->kind, QStringLiteral("web"));
        QCOMPARE(page->config.value(QStringLiteral("url")).toString(), QStringLiteral("https://www.example.org/page"));
        QCOMPARE(page->title, QStringLiteral("example.org"));
        QVERIFY(page->titleFromPage);
        QVERIFY(!page->addedAt.isEmpty());
        QCOMPARE(model.inboxEntries().size(), std::size_t(4));
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemB, id}));
        QCOMPARE(model.focusGroupOfItem(id)->id, focus1);
        QVERIFY(createdRows.empty());

        // With a title, a place and an id, as Keep passes them.
        const QString kept = QStringLiteral("e0000000-0000-4000-8000-000000000011");
        QCOMPARE(actions->addPageToFocus(focus1, QUrl(QStringLiteral("https://example.org/kept")),
                                         QStringLiteral("Kept"), itemB, kept),
                 kept);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, kept, itemB, id}));
        QCOMPARE(model.anyItem(kept)->title, QStringLiteral("Kept"));
        QVERIFY(model.anyItem(kept)->titleFromPage);

        // An address no kind takes, an unknown focus tab group, an id in use.
        QVERIFY(actions->addPageToFocus(focus1, QUrl(QStringLiteral("ftp://files.example.org/x"))).isEmpty());
        QVERIFY(actions->addPageToFocus(focus1, QUrl()).isEmpty());
        QVERIFY(actions->addPageToFocus(QStringLiteral("unknown"), QUrl(QStringLiteral("https://a.example.org/")))
                    .isEmpty());
        QVERIFY(actions->addPageToFocus(focus1, QUrl(QStringLiteral("https://a.example.org/")), QString(), QString(),
                                        itemC)
                    .isEmpty());
        QCOMPARE(model.inboxEntries().size(), std::size_t(5));
        QCOMPARE(focusIds(model, focus1).size(), qsizetype(4));
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        // An item with its own profile, as Keep makes from a page in another
        // profile.
        Item item;
        item.kind = QStringLiteral("web");
        item.title = QStringLiteral("Work page");
        item.profile = QStringLiteral("work");
        const QString own = actions->addItemToFocus(focus1, item);
        QCOMPARE(focusIds(model, focus1).last(), own);
        QCOMPARE(model.anyItem(own)->profile, QStringLiteral("work"));
        QVERIFY(!model.anyItem(own)->addedAt.isEmpty());
    }

    void newEditAndMoveFocusGroups()
    {
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Today"));
            dialog.setColour(QStringLiteral("red"));
            return true;
        });
        const QString first = actions->newFocusGroup();
        QVERIFY(model.focusGroup(first));
        QCOMPARE(model.focusGroup(first)->name, QStringLiteral("Today"));
        QCOMPARE(model.focusGroup(first)->colour, QStringLiteral("red"));
        QCOMPARE(createdRows.back(), std::make_pair(SidebarModel::Kind::FocusGroup, first));
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Later"));
            return true;
        });
        const QString second = actions->newFocusGroup();
        QVERIFY(model.focusGroup(second));
        QCOMPARE(model.focusGroup(second)->order, model.focusGroup(first)->order + 1);
        // Cancelled: nothing.
        expect<FocusGroupDialog>([](FocusGroupDialog &) { return false; });
        QVERIFY(actions->newFocusGroup().isEmpty());
        QCOMPARE(model.focusGroups().size(), std::size_t(2));

        // F2 edits the name and colour over the references as they are after
        // the dialog.
        expect<FocusGroupDialog>([this, first](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Now"));
            actions->addToFocus(first, {itemA});
            return true;
        });
        actions->editRow(SidebarModel::Kind::FocusGroup, first);
        QCOMPARE(model.focusGroup(first)->name, QStringLiteral("Now"));
        QCOMPARE(model.focusGroup(first)->colour, QStringLiteral("red"));
        QCOMPARE(focusIds(model, first), QStringList{itemA});

        // A drop before the first, then at the end.
        actions->moveRow(SidebarModel::Kind::FocusGroup, second, QString(), first);
        QCOMPARE(model.focusGroups().front()->id, second);
        actions->moveFocusGroup(second, QString());
        QCOMPARE(model.focusGroups().front()->id, first);
        QCOMPARE(dialogCount, 4);
    }

    // The dialog chooses the group of a focus tab group. A new one starts in
    // the filter's group. See docs/ui.md#group-filter.
    void focusGroupGroupChoice()
    {
        GroupFilter filter(model);
        filter.setGroupId(workId);
        actions->setGroupFilter(&filter);
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            if (dialog.value().group != workId)
                return false;
            dialog.setName(QStringLiteral("Today"));
            return true;
        });
        const QString id = actions->newFocusGroup();
        QVERIFY(model.focusGroup(id));
        QCOMPARE(model.focusGroup(id)->group, workId);

        // Another group, then no group.
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setGroup(homeId);
            return true;
        });
        actions->editFocusGroup(id);
        QCOMPARE(model.focusGroup(id)->group, homeId);
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setGroup(QString());
            return true;
        });
        actions->editFocusGroup(id);
        QCOMPARE(model.focusGroup(id)->group, QString());
        actions->setGroupFilter(nullptr);
    }

    void addToFocusAtTheEndAndBeforeAnId()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        // A temporary tab's id and repeats are left out; an Inbox entry's
        // item can be added.
        actions->addToFocus(focus1, {itemC, QStringLiteral("temporary"), itemC, entryItem1});
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemC, entryItem1}));
        actions->addToFocus(focus1, {itemE, itemB}, itemC);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemE, itemB, itemC, entryItem1}));
        // An item already there moves to the place.
        actions->addToFocus(focus1, {entryItem1}, itemA);
        QCOMPARE(focusIds(model, focus1), (QStringList{entryItem1, itemA, itemE, itemB, itemC}));
        QCOMPARE(model.focusGroupOfItem(itemE)->id, focus1);
        // Unknown focus tab groups and ids: nothing.
        actions->addToFocus(QStringLiteral("unknown"), {itemD});
        actions->addToFocus(focus1, {QStringLiteral("nope")});
        QCOMPARE(focusIds(model, focus1).size(), qsizetype(5));
        QVERIFY(informs.isEmpty());
        QVERIFY(undoTexts.isEmpty());
    }

    void addToFocusMovesFromAnotherFocusGroup()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemC}));
        actions->addToFocus(focus2, {itemB, itemD}, itemC);
        QCOMPARE(focusIds(model, focus1), QStringList{itemA});
        QCOMPARE(focusIds(model, focus2), (QStringList{itemB, itemD, itemC}));
        QCOMPARE(model.focusGroupOfItem(itemB)->id, focus2);
        // A drop of a FocusItem row reorders.
        actions->moveRow(SidebarModel::Kind::FocusItem, itemC, focus2, itemB);
        QCOMPARE(focusIds(model, focus2), (QStringList{itemC, itemB, itemD}));
        // And moves to another.
        actions->moveRow(SidebarModel::Kind::FocusItem, itemD, focus1, QString());
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemD}));
        QCOMPARE(focusIds(model, focus2), (QStringList{itemC, itemB}));
    }

    void removeFromFocus()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB, itemC}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemD, itemE}));
        actions->removeFromFocus(focus1, {itemC, itemA, QStringLiteral("nope")});
        QCOMPARE(focusIds(model, focus1), QStringList{itemB});
        // No question, no Undo, and the items stay in their homes.
        QVERIFY(questions.isEmpty());
        QVERIFY(undoTexts.isEmpty());
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));

        // Delete on FocusItem rows, with and without the row's focus tab group.
        actions->removeRow(SidebarModel::Kind::FocusItem, itemB, focus1);
        QVERIFY(focusIds(model, focus1).isEmpty());
        QVERIFY(model.focusGroup(focus1));
        actions->addToFocus(focus1, {itemB});
        actions->removeRows(SidebarModel::Kind::FocusItem, {itemD, itemB, itemE});
        QVERIFY(focusIds(model, focus1).isEmpty());
        QVERIFY(focusIds(model, focus2).isEmpty());
        QVERIFY(model.item(itemD));
        QVERIFY(questions.isEmpty());
    }

    // Two focus tab groups name the same item, as after changes on two
    // computers: closing its tab leaves both, so it does not reappear in the
    // second. Ids the first does not name stay where they are.
    void removeFromFocusLeavesEveryFocusGroupThatNamesTheItem()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemB, itemC}));
        QCOMPARE(model.focusGroupOfItem(itemB)->id, focus1);
        actions->removeFromFocus(focus1, {itemB, itemC});
        QCOMPARE(focusIds(model, focus1), QStringList{itemA});
        QCOMPARE(focusIds(model, focus2), QStringList{itemC});
        QVERIFY(!model.focusGroupOfItem(itemB));
        QCOMPARE(model.focusGroupOfItem(itemC)->id, focus2);
        QVERIFY(informs.isEmpty());
    }

    // A second focus file that cannot be changed stops the close: neither
    // file changes.
    void removeFromFocusChecksEveryFileFirst()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemB}));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString laterFile = store::focusPath(focus2);
        QVERIFY(writeFile(folder.filePath(laterFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","name":"Later"})").arg(focus2).toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, laterFile), kTimeout);

        actions->removeFromFocus(focus1, {itemB});
        QCOMPARE(informs, QStringList{QStringLiteral(
                              "The focus tab group Later cannot be changed: its file could not be read or was written "
                              "by a newer version.")});
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemB}));
        QCOMPARE(focusIds(model, focus2), QStringList{itemB});

        // An item only the changeable file names still leaves it.
        actions->removeFromFocus(focus1, {itemA});
        QCOMPARE(focusIds(model, focus1), QStringList{itemB});
        QCOMPARE(informs.size(), qsizetype(1));
        actions->setStore(nullptr);
    }

    // Removing items drops their references in the same command, and Undo
    // brings back the items and the references, in the files too.
    void removingItemsDropsReferencesAndUndoRestoresBoth()
    {
        // B shows in Today; Later names it too, hidden.
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB, itemE}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemB, itemD}));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const FocusGroup today = *model.focusGroup(focus1);
        const FocusGroup later = *model.focusGroup(focus2);

        modifiers = Qt::ShiftModifier;
        actions->removeItems({itemB, itemE});
        QVERIFY(!model.item(itemB));
        QVERIFY(!model.item(itemE));
        QCOMPARE(focusIds(model, focus1), QStringList{itemA});
        QCOMPARE(focusIds(model, focus2), QStringList{itemD});
        store.flush();
        QCOMPARE(focusFileIds(folder.path(), focus1), QStringList{itemA});
        QCOMPARE(focusFileIds(folder.path(), focus2), QStringList{itemD});
        QCOMPARE(undoTexts, QStringList{QStringLiteral("Removed 2 items.")});

        actions->undo();
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QCOMPARE(itemIds(model.tabGroup(specId)), QStringList{itemE});
        QCOMPARE(*model.focusGroup(focus1), today);
        QCOMPARE(*model.focusGroup(focus2), later);
        QCOMPARE(model.focusGroupOfItem(itemB)->id, focus1);
        store.flush();
        QCOMPARE(focusFileIds(folder.path(), focus1), (QStringList{itemA, itemB, itemE}));
        QCOMPARE(focusFileIds(folder.path(), focus2), (QStringList{itemB, itemD}));
        QFile loginFile(QDir(folder.path()).filePath(store::taskPath(loginId)));
        QVERIFY(loginFile.open(QIODevice::ReadOnly));
        QVERIFY(loginFile.readAll().contains(itemB.toUtf8()));
        QVERIFY(informs.isEmpty());
        actions->setStore(nullptr);
    }

    // A focus tab group changed after the removal gets the dropped ids back
    // among its references as they are; one deleted stays deleted.
    void undoPutsReferencesBackIntoAChangedFocusGroup()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemB, itemC}));
        modifiers = Qt::ShiftModifier;
        actions->removeItem(itemB);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemC}));
        actions->addToFocus(focus1, {itemD});
        actions->removeFromFocus(focus1, {itemA});
        actions->undo();
        QVERIFY(model.item(itemB));
        QCOMPARE(focusIds(model, focus1), (QStringList{itemB, itemC, itemD}));

        actions->removeItem(itemC);
        model.removeFocusGroup(focus1);
        actions->undo();
        QVERIFY(model.item(itemC));
        QVERIFY(!model.focusGroup(focus1));
    }

    void removingEntriesDropsReferencesAndUndoRestoresBoth()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {entryItem1, itemA, entryItem3}));
        const FocusGroup today = *model.focusGroup(focus1);
        actions->removeEntries({entry1, entry3});
        QVERIFY(!model.inboxEntry(entry1));
        QCOMPARE(focusIds(model, focus1), QStringList{itemA});
        actions->undo();
        QVERIFY(model.inboxEntry(entry1));
        QVERIFY(model.inboxEntry(entry3));
        QCOMPARE(*model.focusGroup(focus1), today);

        // Filing an entry keeps its item's id, so the reference stays.
        actions->fileEntries({entry1}, specId);
        QVERIFY(model.item(entryItem1));
        QCOMPARE(focusIds(model, focus1), today.items);
        QCOMPARE(model.focusGroupOfItem(entryItem1)->id, focus1);
    }

    void removingTabGroupsDropsReferencesAndUndoRestoresBoth()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemE, itemB, itemD}));
        const FocusGroup today = *model.focusGroup(focus1);
        actions->removeTabGroups({docsId, reviewId});
        QCOMPARE(questions, QStringList{QStringLiteral("Remove 2 tab groups and their 4 items?")});
        QVERIFY(!model.item(itemB));
        QCOMPARE(focusIds(model, focus1), QStringList{itemE});
        actions->undo();
        QCOMPARE(tabGroupIds(model.task(loginId)), (QStringList{docsId, reviewId}));
        QCOMPARE(*model.focusGroup(focus1), today);

        modifiers = Qt::ShiftModifier;
        actions->removeRow(SidebarModel::Kind::TabGroup, specId);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemB, itemD}));
        actions->undo();
        QCOMPARE(*model.focusGroup(focus1), today);
    }

    // Trashing keeps references, which show no tab; deleting for good drops
    // them, without Undo.
    void deletingForGoodDropsReferences()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemE, itemD, entryItem1}));
        actions->trashTask(apiId);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemE, itemD, entryItem1}));
        QVERIFY(!model.focusGroupOfItem(itemE));
        actions->restoreTask(apiId);
        QCOMPARE(model.focusGroupOfItem(itemE)->id, focus1);
        actions->trashTask(apiId);
        actions->emptyTrash();
        QVERIFY(!model.task(apiId));
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemD, entryItem1}));

        actions->removeTask(loginId);
        QCOMPARE(focusIds(model, focus1), QStringList{entryItem1});
        QVERIFY(undoTexts.isEmpty());

        model.reset(modelData());
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemE, entryItem1}));
        actions->removeProject(frontendId);
        QCOMPARE(focusIds(model, focus1).size(), qsizetype(3));
        actions->removeProjects({backendId, frontendId});
        QVERIFY(!model.project(backendId));
        QCOMPARE(focusIds(model, focus1), QStringList{entryItem1});

        model.reset(modelData());
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, entryItem1}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemE}));
        actions->removeGroups({workId, homeId});
        QCOMPARE(focusIds(model, focus1), QStringList{entryItem1});
        QVERIFY(focusIds(model, focus2).isEmpty());
        QVERIFY(model.focusGroup(focus2));

        model.reset(modelData());
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, itemE}));
        actions->removeTasks({loginId, buttonId});
        QCOMPARE(focusIds(model, focus1), QStringList{itemE});
        actions->removeGroup(workId);
        QVERIFY(focusIds(model, focus1).isEmpty());
        QVERIFY(undoTexts.isEmpty());
    }

    void deleteFocusGroupAsksAndUndoes()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemB}));
        const FocusGroup today = *model.focusGroup(focus1);
        answer = false;
        actions->deleteFocusGroup(focus1);
        QVERIFY(model.focusGroup(focus1));
        answer = true;
        actions->removeRow(SidebarModel::Kind::FocusGroup, focus1);
        QCOMPARE(questions,
                 QStringList(2, QStringLiteral("Delete focus tab group Today? Its items stay in their tab groups.")));
        QVERIFY(!model.focusGroup(focus1));
        QVERIFY(model.item(itemA));
        QCOMPARE(undoTexts, QStringList{QStringLiteral("Deleted 'Today'.")});
        actions->undo();
        QVERIFY(model.focusGroup(focus1));
        QCOMPARE(*model.focusGroup(focus1), today);

        // Shift: no question. Several: one Undo for all of them.
        modifiers = Qt::ShiftModifier;
        actions->removeRows(SidebarModel::Kind::FocusGroup, {focus1, focus2});
        QCOMPARE(questions.size(), qsizetype(2));
        QVERIFY(model.focusGroups().empty());
        QCOMPARE(undoTexts.last(), QStringLiteral("Deleted 2 focus tab groups."));
        actions->undo();
        QCOMPARE(model.focusGroups().size(), std::size_t(2));
        QCOMPARE(focusIds(model, focus2), QStringList{itemB});

        modifiers = Qt::NoModifier;
        actions->removeRows(SidebarModel::Kind::FocusGroup, {focus1, focus2});
        QCOMPARE(questions.last(), QStringLiteral("Delete 2 focus tab groups? Their items stay in their tab groups."));
    }

    void addNewToFocusMakesAnInboxEntry()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        const QString page = actions->addNewToFocus(focus1, QStringLiteral("web"));
        QVERIFY(!page.isEmpty());
        const Item *added = model.anyItem(page);
        QVERIFY(added);
        QVERIFY(!model.item(page));   // in the Inbox, not in a tab group
        QCOMPARE(added->kind, QStringLiteral("web"));
        QCOMPARE(added->title, QStringLiteral("New Page"));
        QVERIFY(added->titleFromPage);
        QCOMPARE(model.inboxEntries().size(), std::size_t(4));
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, page}));
        QCOMPARE(model.focusGroupOfItem(page)->id, focus1);

        const QString note = actions->addNewToFocus(focus1, QStringLiteral("markdown"), itemA);
        QVERIFY(model.anyItem(note));
        QCOMPARE(model.anyItem(note)->kind, QStringLiteral("markdown"));
        QCOMPARE(focusIds(model, focus1), (QStringList{note, itemA, page}));
        QVERIFY(createdRows.empty());

        QVERIFY(actions->addNewToFocus(QStringLiteral("unknown"), QStringLiteral("web")).isEmpty());
        QVERIFY(actions->addNewToFocus(focus1, QStringLiteral("nope")).isEmpty());
        QCOMPARE(model.inboxEntries().size(), std::size_t(5));
    }

    void openAndCopyFocusGroupAddresses()
    {
        // A trashed task's item shows no tab, so it is left out.
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemE, entryItem1, itemA}));
        actions->trashTask(apiId);
        actions->copyFocusGroupAddresses(focus1);
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("https://example.com/X\nhttps://example.com/A"));

        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        actions->setBrowserOpener(&opener);
        actions->openFocusGroupInBrowser(focus1);
        actions->openFocusGroupInBrowser(QStringLiteral("unknown"));
        QCOMPARE(opened, (QList<QUrl>{QUrl(QStringLiteral("https://example.com/X")),
                                      QUrl(QStringLiteral("https://example.com/A"))}));
        actions->setBrowserOpener(nullptr);
    }

    // A focus file that cannot be changed stops every command that would
    // change it, and the command changes no other file either.
    void refusedFocusFileChangesNothing()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, entryItem1}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemD}));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString focusFile = store::focusPath(focus1);
        QVERIFY(writeFile(folder.filePath(focusFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","name":"Today"})").arg(focus1).toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, focusFile), kTimeout);
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, entryItem1}));

        modifiers = Qt::ShiftModifier;
        actions->addToFocus(focus1, {itemB});
        actions->addToFocus(focus2, {itemA});   // it would leave Today
        actions->removeFromFocus(focus1, {itemA});
        actions->removeRows(SidebarModel::Kind::FocusItem, {itemA, itemD});
        QVERIFY(actions->addNewToFocus(focus1, QStringLiteral("web")).isEmpty());
        actions->deleteFocusGroup(focus1);
        actions->removeItem(itemA);
        actions->removeTabGroup(docsId);
        actions->removeEntries({entry1});
        actions->removeTask(loginId);
        const QString refused = QStringLiteral(
            "The focus tab group Today cannot be changed: its file could not be read or was written by a newer "
            "version.");
        QCOMPARE(informs, QStringList(10, refused));
        QVERIFY(questions.isEmpty());
        QVERIFY(undoTexts.isEmpty());
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, entryItem1}));
        QCOMPARE(focusIds(model, focus2), QStringList{itemD});
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, itemB, itemC}));
        QVERIFY(model.task(loginId));
        QCOMPARE(model.inboxEntries().size(), std::size_t(3));

        // Asked before a command that changes another file first.
        QVERIFY(!actions->canChangeFocusGroup(focus1));
        QCOMPARE(informs, QStringList(11, refused));
        QVERIFY(actions->canChangeFocusGroup(focus2));
        QVERIFY(!actions->canChangeFocusGroup(QStringLiteral("unknown")));

        // Other focus tab groups, and items no refused file names, still
        // take commands.
        actions->addToFocus(focus2, {itemB});
        actions->removeItem(itemC);
        QCOMPARE(focusIds(model, focus2), (QStringList{itemD, itemB}));
        QVERIFY(!model.item(itemC));
        QCOMPARE(informs.size(), qsizetype(11));
        actions->setStore(nullptr);
    }

    // A task file that cannot be changed stops a removal that would also
    // change a focus file.
    void refusedTaskFileStopsDroppingReferences()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        const QString loginFile = store::taskPath(loginId);
        QVERIFY(writeFile(folder.filePath(loginFile), "{ not json"));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, loginFile), kTimeout);

        modifiers = Qt::ShiftModifier;
        actions->removeItem(itemA);
        QCOMPARE(informs, QStringList{QStringLiteral(
                              "Task Login cannot be changed: its file could not be read or was written by a newer "
                              "version.")});
        QVERIFY(model.item(itemA));
        QCOMPARE(focusIds(model, focus1), QStringList{itemA});
        actions->setStore(nullptr);
    }

    void focusMenus()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, entryItem1}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemD}));

        QMenu heading;
        actions->fillMenu(&heading, SidebarModel::Kind::Focus, kFocusId);
        QCOMPARE(texts(heading), (QStringList{QStringLiteral("New Focus Tab Group…"), QStringLiteral("-"),
                                              QStringLiteral("Expand All Children"),
                                              QStringLiteral("Collapse All Children")}));

        QMenu group;
        actions->fillMenu(&group, SidebarModel::Kind::FocusGroup, focus1);
        QCOMPARE(texts(group), (QStringList{QStringLiteral("Open"), QStringLiteral("Copy All Addresses"),
                                            QStringLiteral("-"), QStringLiteral("Edit Focus Tab Group…"),
                                            QStringLiteral("-"), QStringLiteral("Delete Focus Tab Group…")}));
        BrowserOpener opener;
        actions->setBrowserOpener(&opener);
        QMenu withOpener;
        actions->fillMenu(&withOpener, SidebarModel::Kind::FocusGroup, focus1);
        QCOMPARE(texts(withOpener).mid(0, 3),
                 (QStringList{QStringLiteral("Open"), opener.actionText(), QStringLiteral("Copy All Addresses")}));
        actions->setBrowserOpener(nullptr);

        QMenu item;
        actions->fillMenu(&item, SidebarModel::Kind::FocusItem, itemA, focus1);
        QCOMPARE(texts(item), (QStringList{QStringLiteral("Open"), QStringLiteral("-"), QStringLiteral("Copy Address"),
                                           QStringLiteral("Show in Sidebar"), QStringLiteral("Add to Favorites"),
                                           QStringLiteral("-"), QStringLiteral("Edit Item…"), QStringLiteral("-"),
                                           QStringLiteral("Move to Focus ▸"), QStringLiteral("Remove from Focus")}));
        QVERIFY(actionNamed(item, QStringLiteral("Show in Sidebar"))->isEnabled());
        // An Inbox entry's item has no row of its own in the sidebar.
        QMenu inboxItem;
        actions->fillMenu(&inboxItem, SidebarModel::Kind::FocusItem, entryItem1, focus1);
        QVERIFY(!actionNamed(inboxItem, QStringLiteral("Show in Sidebar"))->isEnabled());
        // Without the focus tab group, the one that shows the item.
        QMenu found;
        actions->fillMenu(&found, SidebarModel::Kind::FocusItem, itemD);
        QCOMPARE(texts(found), texts(item));

        QMenu rows;
        actions->fillRowsMenu(&rows, SidebarModel::Kind::FocusItem, {itemA, itemD});
        QCOMPARE(texts(rows), (QStringList{QStringLiteral("Copy Addresses"), QStringLiteral("Add to Favorites"),
                                           QStringLiteral("-"), QStringLiteral("Move to Focus ▸"),
                                           QStringLiteral("Remove 2 from Focus")}));
        QMenu oneRow;
        actions->fillRowsMenu(&oneRow, SidebarModel::Kind::FocusItem, {itemA}, focus1);
        QCOMPARE(texts(oneRow), texts(item));

        // Unknown focus tab groups and items in none get nothing.
        QMenu none;
        actions->fillMenu(&none, SidebarModel::Kind::FocusGroup, QStringLiteral("unknown"));
        actions->fillMenu(&none, SidebarModel::Kind::FocusItem, itemB);
        actions->fillMenu(&none, SidebarModel::Kind::FocusItem, itemA, QStringLiteral("unknown"));
        actions->fillRowsMenu(&none, SidebarModel::Kind::FocusGroup, {focus1, focus2});
        QVERIFY(none.isEmpty());
    }

    void focusMenuCommandsRun()
    {
        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA, entryItem1}));
        model.setFocusGroup(focusGroup(focus2, QStringLiteral("Later"), 1, {itemD}));
        QSignalSpy opened(actions.get(), &EntityActions::openFocusGroupRequested);
        QSignalSpy revealed(actions.get(), &EntityActions::revealRequested);

        QMenu group;
        actions->fillMenu(&group, SidebarModel::Kind::FocusGroup, focus1);
        actionNamed(group, QStringLiteral("Open"))->trigger();
        actionNamed(group, QStringLiteral("Copy All Addresses"))->trigger();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("https://example.com/A\nhttps://example.com/X"));

        QMenu item;
        actions->fillMenu(&item, SidebarModel::Kind::FocusItem, itemA, focus1);
        actionNamed(item, QStringLiteral("Open"))->trigger();
        actionNamed(item, QStringLiteral("Show in Sidebar"))->trigger();
        QCOMPARE(opened.size(), 2);
        QCOMPARE(opened.at(0).at(0).toString(), focus1);
        QCOMPARE(opened.at(0).at(1).toString(), QString());
        QCOMPARE(opened.at(1).at(0).toString(), focus1);
        QCOMPARE(opened.at(1).at(1).toString(), itemA);
        QCOMPARE(revealed.size(), 1);
        QCOMPARE(revealed.first().first().toString(), itemA);
        actionNamed(item, QStringLiteral("Remove from Focus"))->trigger();
        QCOMPARE(focusIds(model, focus1), QStringList{entryItem1});
        QVERIFY(model.item(itemA));

        // Edit Item… on an Inbox entry's item changes the entry.
        expect<ItemDialog>([](ItemDialog &dialog) {
            dialog.setTitle(QStringLiteral("Renamed"));
            return true;
        });
        QMenu inboxItem;
        actions->fillMenu(&inboxItem, SidebarModel::Kind::FocusItem, entryItem1, focus1);
        actionNamed(inboxItem, QStringLiteral("Edit Item…"))->trigger();
        QCOMPARE(model.inboxEntry(entry1)->item.title, QStringLiteral("Renamed"));

        QMenu rows;
        actions->fillRowsMenu(&rows, SidebarModel::Kind::FocusItem, {entryItem1, itemD});
        actionNamed(rows, QStringLiteral("Remove 2 from Focus"))->trigger();
        QVERIFY(focusIds(model, focus1).isEmpty());
        QVERIFY(focusIds(model, focus2).isEmpty());

        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Soon"));
            return true;
        });
        QMenu heading;
        actions->fillMenu(&heading, SidebarModel::Kind::Focus, kFocusId);
        actionNamed(heading, QStringLiteral("New Focus Tab Group…"))->trigger();
        QCOMPARE(model.focusGroups().size(), std::size_t(3));
        QCOMPARE(model.focusGroups().back()->name, QStringLiteral("Soon"));

        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Now"));
            return true;
        });
        actionNamed(group, QStringLiteral("Edit Focus Tab Group…"))->trigger();
        QCOMPARE(model.focusGroup(focus1)->name, QStringLiteral("Now"));
        actionNamed(group, QStringLiteral("Delete Focus Tab Group…"))->trigger();
        QVERIFY(!model.focusGroup(focus1));
        QCOMPARE(dialogCount, 3);
    }

    void addToFocusMenu()
    {
        // Without focus tab groups, only New Focus Tab Group….
        QMenu first;
        actions->addFocusMenu(&first, {itemA});
        QCOMPARE(texts(first), QStringList{QStringLiteral("Add to Focus ▸")});
        QCOMPARE(texts(*submenuNamed(first, QStringLiteral("Add to Focus"))),
                 QStringList{QStringLiteral("New Focus Tab Group…")});

        model.setFocusGroup(focusGroup(focus1, QStringLiteral("Today"), 0, {itemA}));
        model.setFocusGroup(focusGroup(focus2, QString(), 1, {}));
        // One item in focus and one not: both entries.
        QMenu menu;
        actions->addFocusMenu(&menu, {itemA, itemB});
        QCOMPARE(texts(menu), (QStringList{QStringLiteral("Add to Focus ▸"), QStringLiteral("Remove from Focus")}));
        QMenu *sub = submenuNamed(menu, QStringLiteral("Add to Focus"));
        QVERIFY(sub);
        QCOMPARE(texts(*sub), (QStringList{QStringLiteral("Today"), QStringLiteral("Untitled focus tab group"),
                                           QStringLiteral("-"), QStringLiteral("New Focus Tab Group…")}));
        // Every item in focus already: Move to Focus, where the focus tab
        // group that holds them all is disabled, and Remove from Focus.
        QMenu shown;
        actions->addFocusMenu(&shown, {itemA});
        QCOMPARE(texts(shown), (QStringList{QStringLiteral("Move to Focus ▸"), QStringLiteral("Remove from Focus")}));
        QMenu *move = submenuNamed(shown, QStringLiteral("Move to Focus"));
        QVERIFY(move);
        QVERIFY(!actionNamed(*move, QStringLiteral("Today"))->isEnabled());
        QVERIFY(actionNamed(*move, QStringLiteral("Untitled focus tab group"))->isEnabled());

        // At the end; A stays where it is.
        actions->addToFocus(focus1, {itemC});
        actionNamed(*sub, QStringLiteral("Today"))->trigger();
        QCOMPARE(focusIds(model, focus1), (QStringList{itemA, itemC, itemB}));
        // To another, with an item not in focus yet: they move there.
        QMenu again;
        actions->addFocusMenu(&again, {itemB, itemA, itemE});
        actionNamed(*submenuNamed(again, QStringLiteral("Add to Focus")), QStringLiteral("Untitled focus tab group"))
            ->trigger();
        QCOMPARE(focusIds(model, focus1), QStringList{itemC});
        QCOMPARE(focusIds(model, focus2), (QStringList{itemB, itemA, itemE}));

        // Remove from Focus takes the items in focus out of theirs.
        QMenu remove;
        actions->addFocusMenu(&remove, {itemA, itemC});
        actionNamed(remove, QStringLiteral("Remove from Focus"))->trigger();
        QCOMPARE(focusIds(model, focus1), QStringList{});
        QCOMPARE(focusIds(model, focus2), (QStringList{itemB, itemE}));
        QVERIFY(model.anyItem(itemA));

        // New Focus Tab Group… adds the items to the new one.
        expect<FocusGroupDialog>([](FocusGroupDialog &dialog) {
            dialog.setName(QStringLiteral("Soon"));
            return true;
        });
        QMenu fresh;
        actions->addFocusMenu(&fresh, {itemD, QStringLiteral("temporary")});
        actionNamed(*submenuNamed(fresh, QStringLiteral("Add to Focus")), QStringLiteral("New Focus Tab Group…"))
            ->trigger();
        const FocusGroup *soon = model.focusGroups().back();
        QCOMPARE(soon->name, QStringLiteral("Soon"));
        QCOMPARE(soon->items, QStringList{itemD});
        QCOMPARE(model.focusGroups().size(), std::size_t(3));

        // Move to Focus moves items from their focus tab groups to another.
        QMenu moving;
        actions->addMoveToFocusMenu(&moving, {itemB, itemD, QStringLiteral("temporary")});
        QCOMPARE(texts(moving), QStringList{QStringLiteral("Move to Focus ▸")});
        actionNamed(*submenuNamed(moving, QStringLiteral("Move to Focus")), QStringLiteral("Today"))->trigger();
        QCOMPARE(focusIds(model, focus1), (QStringList{itemB, itemD}));
        QCOMPARE(focusIds(model, focus2), QStringList{itemE});
        QCOMPARE(model.focusGroups().back()->items, QStringList{});

        // No items: nothing.
        QMenu none;
        actions->addMoveToFocusMenu(&none, {});
        actions->addMoveToFocusMenu(&none, {QStringLiteral("temporary")});
        actions->addMoveToFocusMenu(nullptr, {itemA});
        actions->addFocusMenu(&none, {});
        actions->addFocusMenu(&none, {QStringLiteral("temporary")});
        QVERIFY(none.isEmpty());
        actions->addFocusMenu(nullptr, {itemA});
    }

    // Choices of the + menus, and the workspace's plugin list.

    void addChoiceMakesEachKindsItem()
    {
        const QString web = actions->addChoice(docsId, NewItemChoice{QStringLiteral("web"), QStringLiteral("Web page"),
                                                                     QIcon(), {}, QString()},
                                               itemB);
        QVERIFY(!web.isEmpty());
        QCOMPARE(model.item(web)->title, QStringLiteral("New Page"));
        QVERIFY(model.item(web)->titleFromPage);
        QCOMPARE(itemIds(model.tabGroup(docsId)), (QStringList{itemA, web, itemB, itemC}));

        const QString note = actions->addChoice(docsId, NewItemChoice{QStringLiteral("markdown"),
                                                                      QStringLiteral("Markdown"), QIcon(), {},
                                                                      QStringLiteral("Notes")});
        QCOMPARE(model.item(note)->kind, QStringLiteral("markdown"));
        QCOMPARE(model.item(note)->title, QStringLiteral("Notes"));
        QVERIFY(!model.item(note)->titleFromPage);

        const QString plugin = actions->addChoice(docsId, helloChoice());
        QCOMPARE(model.item(plugin)->kind, QStringLiteral("plugin"));
        QCOMPARE(model.item(plugin)->title, QStringLiteral("Hello"));
        QCOMPARE(model.item(plugin)->config, (QJsonObject{{QStringLiteral("plugin"), QStringLiteral("hello")}}));
        QVERIFY(model.item(plugin)->titleFromPage);
        QCOMPARE(itemIds(model.tabGroup(docsId)).last(), plugin);
        // No library: no list.
        QVERIFY(model.workspace().plugins.empty());

        QVERIFY(actions->addChoice(docsId, NewItemChoice{QStringLiteral("unknown"), {}, QIcon(), {}, {}}).isEmpty());
        QVERIFY(actions->addChoice(QStringLiteral("unknown"), helloChoice()).isEmpty());
    }

    // A new plugin item adds the entry once; a newer running version raises
    // it with its name and updateUrl, an older one does not; Remove asks,
    // naming the items, and drops it; a new item adds it again.
    void workspacePluginList()
    {
        PluginFixture plugins;
        QVERIFY(plugins.valid());
        QTemporaryDir folder;
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        actions->setPluginLibrary(&plugins.library);

        const QString first = actions->addChoice(docsId, helloChoice());
        QVERIFY(!first.isEmpty());
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));
        const WorkspacePlugin &entry = model.workspace().plugins.front();
        QCOMPARE(entry.id, QStringLiteral("hello"));
        QCOMPARE(entry.name, QStringLiteral("Hello"));
        QCOMPARE(entry.version, QStringLiteral("1.0.0"));
        QCOMPARE(entry.updateUrl, QStringLiteral("https://example.com/hello/"));
        actions->addChoice(reviewId, helloChoice());
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));

        actions->raiseWorkspacePlugin(QStringLiteral("hello"), helloSnapshot(QStringLiteral("0.9.0")));
        QCOMPARE(model.workspace().plugins.front().version, QStringLiteral("1.0.0"));
        actions->raiseWorkspacePlugin(QStringLiteral("hello"), helloSnapshot(QStringLiteral("1.0.0")));
        QCOMPARE(model.workspace().plugins.front().name, QStringLiteral("Hello"));
        actions->raiseWorkspacePlugin(QStringLiteral("hello"), helloSnapshot(QStringLiteral("1.2.0")));
        QCOMPARE(model.workspace().plugins.front().version, QStringLiteral("1.2.0"));
        QCOMPARE(model.workspace().plugins.front().name, QStringLiteral("Hello 1.2.0"));
        QCOMPARE(model.workspace().plugins.front().updateUrl, QStringLiteral("https://example.com/hello/1.2.0/"));
        // An id the list does not have is not added by a raise.
        actions->raiseWorkspacePlugin(QStringLiteral("other"), helloSnapshot(QStringLiteral("2.0.0")));
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));

        QCOMPARE(actions->pluginItemCount(QStringLiteral("hello")), 2);
        answer = false;
        QVERIFY(!actions->removeWorkspacePlugin(QStringLiteral("hello")));
        QCOMPARE(questions, QStringList{QStringLiteral("Remove Hello 1.2.0 from this workspace's plugin list? 2 "
                                                       "item(s) still use it.")});
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));
        answer = true;
        QVERIFY(actions->removeWorkspacePlugin(QStringLiteral("hello")));
        QVERIFY(model.workspace().plugins.empty());
        QVERIFY(!actions->removeWorkspacePlugin(QStringLiteral("hello")));
        // The items keep their config.
        QCOMPARE(model.item(first)->config.value(QStringLiteral("plugin")).toString(), QStringLiteral("hello"));

        actions->addChoice(docsId, helloChoice());
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));
        QCOMPARE(model.workspace().plugins.front().version, QStringLiteral("1.0.0"));
        QVERIFY(informs.isEmpty());
        actions->setStore(nullptr);
    }

    // Nothing is written while plugins are off, without a store, or with
    // the read-only sample; the item is made all the same.
    void workspacePluginListNotWritten()
    {
        PluginFixture plugins;
        QVERIFY(plugins.valid());
        actions->setPluginLibrary(&plugins.library);
        // No store.
        QVERIFY(!actions->addChoice(docsId, helloChoice()).isEmpty());
        QVERIFY(model.workspace().plugins.empty());

        QTemporaryDir folder;
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        plugins.library.setEnabled(false);
        QVERIFY(!actions->addChoice(docsId, helloChoice()).isEmpty());
        QVERIFY(model.workspace().plugins.empty());
        QVERIFY(!actions->removeWorkspacePlugin(QStringLiteral("hello")));
        actions->setStore(nullptr);

        plugins.library.setEnabled(true);
        QTRY_VERIFY(!plugins.library.isReading());
        const QString sampleReview = QStringLiteral("d0000000-0000-4000-8000-000000000001");
        Model sample;
        Store sampleStore(sample);
        QVERIFY(sampleStore.open(QStringLiteral(":/sample")).opened);
        EntityActions sampleActions(sample, *settings, kinds, nullptr);
        sampleActions.setStore(&sampleStore);
        sampleActions.setPluginLibrary(&plugins.library);
        QVERIFY(!sampleActions.addChoice(sampleReview, helloChoice()).isEmpty());
        QVERIFY(sample.workspace().plugins.empty());
    }

    // A workspace file that cannot be changed keeps its list, quietly when
    // adding, and Remove says so.
    void workspacePluginListRefusedFile()
    {
        PluginFixture plugins;
        QVERIFY(plugins.valid());
        ModelData data = modelData();
        data.workspace.plugins = {WorkspacePlugin{QStringLiteral("clock"), QStringLiteral("Clock"),
                                                  QStringLiteral("1.0.0"), QString(), {}}};
        model.reset(data);
        QTemporaryDir folder;
        QVERIFY(writeWorkspace(folder.path(), model));
        Store store(model);
        store.setWriteDelay(0);
        store.setReloadDelay(0);
        QVERIFY(store.open(folder.path()).opened);
        actions->setStore(&store);
        actions->setPluginLibrary(&plugins.library);
        const QString workspaceFile = store::workspaceFileName();
        QVERIFY(writeFile(folder.filePath(workspaceFile),
                          QStringLiteral(R"({"schemaVersion":99,"id":"%1","name":"Newer"})")
                              .arg(model.workspace().id)
                              .toUtf8()));
        QTRY_VERIFY_WITH_TIMEOUT(hasProblem(store, workspaceFile), kTimeout);

        QVERIFY(!actions->addChoice(docsId, helloChoice()).isEmpty());
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));
        QVERIFY(informs.isEmpty());
        QVERIFY(!actions->removeWorkspacePlugin(QStringLiteral("clock")));
        QCOMPARE(model.workspace().plugins.size(), std::size_t(1));
        QVERIFY(questions.isEmpty());
        QCOMPARE(informs, QStringList{QStringLiteral(
                              "The workspace file cannot be changed now, so Clock stays in its plugin list.")});
        actions->setStore(nullptr);
    }

private:
    // A library that is on, with the hello plugin from a debugging folder.
    struct PluginFixture {
        QTemporaryDir dir;
        DeviceSettings settings{dir.filePath(QStringLiteral("settings.ini"))};
        PluginLibrary library{dir.filePath(QStringLiteral("plugins.d")), settings,
                              *PluginVersion::parse(QStringLiteral("1.0.0"))};
        bool ok = false;

        PluginFixture()
        {
            library.setDeveloperMode(true);
            library.setEnabled(true);
            ok = dir.isValid() && library.addDebugFolder(QStringLiteral(MP_TEST_DATA_DIR "/plugins/hello")).isEmpty()
                 && library.find(QStringLiteral("hello")).has_value();
        }
        bool valid() const { return ok; }
    };

    static NewItemChoice helloChoice()
    {
        return NewItemChoice{QStringLiteral("plugin"), QStringLiteral("Hello"), QIcon(),
                             QJsonObject{{QStringLiteral("plugin"), QStringLiteral("hello")}}, QStringLiteral("Hello")};
    }

    // A running hello at version, named "Hello <version>" past 1.0.0.
    static PluginSnapshotPtr helloSnapshot(const QString &version)
    {
        auto snapshot = std::make_shared<PluginSnapshot>();
        snapshot->source = PluginSnapshot::Source::Installed;
        snapshot->manifest.id = QStringLiteral("hello");
        snapshot->manifest.version = *PluginVersion::parse(version);
        const bool newer = snapshot->manifest.version > *PluginVersion::parse(QStringLiteral("1.0.0"));
        snapshot->manifest.name = newer ? QStringLiteral("Hello ") + version : QStringLiteral("Hello");
        snapshot->manifest.updateUrl = QUrl(newer ? QStringLiteral("https://example.com/hello/%1/").arg(version)
                                                  : QStringLiteral("https://example.com/hello/"));
        return snapshot;
    }
};

QTEST_MAIN(TestEntityActions)
#include "tst_entity_actions.moc"
