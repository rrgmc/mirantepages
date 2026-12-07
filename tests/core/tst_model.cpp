// Adapted from mirante-core tests/core/tst_model.cpp.
//
// Tests Model: the default profile, reset, lookups, children, the tab group
// and item indexes, the trash, the setters and removers and their signals,
// and the order of the Inbox.
#include "core/Model.h"

#include <QSignalSpy>
#include <QTest>

#include <cstddef>
#include <utility>

using namespace mirantepages;

namespace {

Group makeGroup(const QString &id, const QString &name = QString())
{
    Group group;
    group.id = id;
    group.name = name.isEmpty() ? id : name;
    return group;
}

Project makeProject(const QString &id, const QString &groupId)
{
    Project project;
    project.id = id;
    project.groupId = groupId;
    project.name = id;
    return project;
}

Item makeItem(const QString &id, const QString &addedAt = QString())
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = id;
    item.addedAt = addedAt;
    return item;
}

TabGroup makeTabGroup(const QString &id, std::vector<QString> items)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = id;
    for (const QString &item : items)
        tabGroup.items.push_back(makeItem(item));
    return tabGroup;
}

Task makeTask(const QString &id, const QString &projectId, std::vector<TabGroup> tabGroups = {})
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = id;
    task.tabGroups = std::move(tabGroups);
    return task;
}

InboxEntry makeEntry(const QString &id, const QString &addedAt)
{
    InboxEntry entry;
    entry.id = id;
    entry.item = makeItem(QStringLiteral("item-") + id, addedAt);
    return entry;
}

// g1 holds p1 and p2. p1 holds t1 (tab groups tg1 with i1 and i2, tg2 with
// i3) and t2 (tab group tg3 with i4). g2 holds p3, which holds t3. The Inbox
// holds e1.
ModelData sampleData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("w1");
    data.workspace.name = QStringLiteral("Work");
    data.groups = {makeGroup(QStringLiteral("g1")), makeGroup(QStringLiteral("g2"))};
    data.projects = {makeProject(QStringLiteral("p1"), QStringLiteral("g1")),
                     makeProject(QStringLiteral("p2"), QStringLiteral("g1")),
                     makeProject(QStringLiteral("p3"), QStringLiteral("g2"))};
    data.tasks = {
        makeTask(QStringLiteral("t1"), QStringLiteral("p1"),
                 {makeTabGroup(QStringLiteral("tg1"), {QStringLiteral("i1"), QStringLiteral("i2")}),
                  makeTabGroup(QStringLiteral("tg2"), {QStringLiteral("i3")})}),
        makeTask(QStringLiteral("t2"), QStringLiteral("p1"),
                 {makeTabGroup(QStringLiteral("tg3"), {QStringLiteral("i4")})}),
        makeTask(QStringLiteral("t3"), QStringLiteral("p3")),
    };
    data.inbox = {makeEntry(QStringLiteral("e1"), QStringLiteral("2026-01-01T00:00:00Z"))};
    return data;
}

void fill(Model &model)
{
    model.reset(sampleData());
}

QStringList ids(const std::vector<const InboxEntry *> &entries)
{
    QStringList result;
    for (const InboxEntry *entry : entries)
        result.append(entry->id);
    return result;
}

// The ids that a spy's signals carried, in order.
QStringList spied(const QSignalSpy &spy)
{
    QStringList result;
    for (const QList<QVariant> &arguments : spy)
        result.append(arguments.at(0).toString());
    return result;
}

} // namespace

class TestModel : public QObject {
    Q_OBJECT

private slots:
    void emptyModelHasOneProfile();
    void profilesOfTheWorkspace();
    void resetEmitsOnceAfterEverythingIsSet();
    void lookups();
    void children();
    void tabGroupAndItemIndexes();
    void duplicateIdsFirstWins();
    void duplicateItemMovesToTheNextHolder();
    void taskInTrash();
    void setWorkspace();
    void setGroupEmitsAddedChangedOrNothing();
    void setProjectEmitsAddedChangedOrNothing();
    void setTaskEmitsAddedChangedOrNothing();
    void setTaskUpdatesIndexes();
    void setTabGroup();
    void setItem();
    void setInboxEntry();
    void removeGroupRemovesChildrenFirst();
    void removeProjectRemovesTasksFirst();
    void removeTask();
    void removeInboxEntry();
    void inboxOrder();
    void unknownIdsAreIgnored();
    void pointersStayValid();
};

void TestModel::emptyModelHasOneProfile()
{
    Model model;
    QVERIFY(model.groups().empty());
    QVERIFY(model.inboxEntries().empty());
    QCOMPARE(model.task(QStringLiteral("t1")), nullptr);
    QCOMPARE(model.profiles().size(), std::size_t(1));
    QCOMPARE(model.profiles().front().id, QStringLiteral("default"));
    QCOMPARE(model.profiles().front().name, QStringLiteral("Default"));

    // A workspace without profiles has the default one too.
    model.reset(sampleData());
    QCOMPARE(model.profiles().size(), std::size_t(1));
    QCOMPARE(model.profiles().front().id, QStringLiteral("default"));
}

void TestModel::profilesOfTheWorkspace()
{
    ModelData data = sampleData();
    Profile work;
    work.id = QStringLiteral("work");
    work.name = QStringLiteral("Work");
    Profile home;
    home.id = QStringLiteral("home");
    home.name = QStringLiteral("Home");
    data.workspace.profiles = {work, home};
    Model model;
    model.reset(std::move(data));
    QCOMPARE(model.profiles().size(), std::size_t(2));
    QCOMPARE(model.profiles().at(0).id, QStringLiteral("work"));
    QCOMPARE(model.profiles().at(1).id, QStringLiteral("home"));
}

void TestModel::resetEmitsOnceAfterEverythingIsSet()
{
    ModelData data = sampleData();
    Profile work;
    work.id = QStringLiteral("work");
    work.name = QStringLiteral("Work");
    data.workspace.profiles = {work};

    Model model;
    QSignalSpy spy(&model, &Model::modelReset);
    QSignalSpy workspaceSpy(&model, &Model::workspaceChanged);
    QSignalSpy addedSpy(&model, &Model::taskAdded);
    // What a receiver of modelReset() sees.
    QString name;
    QString profile;
    bool hasItem = false;
    connect(&model, &Model::modelReset, this, [&] {
        name = model.workspace().name;
        profile = model.profiles().front().id;
        hasItem = model.item(QStringLiteral("i4")) != nullptr;
    });
    model.reset(std::move(data));

    QCOMPARE(spy.count(), 1);
    QCOMPARE(workspaceSpy.count(), 0);
    QCOMPARE(addedSpy.count(), 0);
    QCOMPARE(name, QStringLiteral("Work"));
    QCOMPARE(profile, QStringLiteral("work"));
    QVERIFY(hasItem);

    // A second reset replaces everything.
    model.reset(ModelData{});
    QCOMPARE(spy.count(), 2);
    QVERIFY(model.groups().empty());
    QCOMPARE(model.item(QStringLiteral("i4")), nullptr);
    QVERIFY(model.workspace().name.isEmpty());
    QCOMPARE(model.profiles().front().id, QStringLiteral("default"));
}

void TestModel::lookups()
{
    Model model;
    fill(model);

    QCOMPARE(model.workspace().id, QStringLiteral("w1"));
    QVERIFY(model.group(QStringLiteral("g1")));
    QCOMPARE(model.group(QStringLiteral("g1"))->id, QStringLiteral("g1"));
    QCOMPARE(model.group(QStringLiteral("nope")), nullptr);
    QCOMPARE(model.project(QStringLiteral("p2"))->groupId, QStringLiteral("g1"));
    QCOMPARE(model.project(QStringLiteral("nope")), nullptr);
    QCOMPARE(model.task(QStringLiteral("t2"))->projectId, QStringLiteral("p1"));
    QCOMPARE(model.task(QStringLiteral("nope")), nullptr);
    QCOMPARE(model.inboxEntry(QStringLiteral("e1"))->item.id, QStringLiteral("item-e1"));
    QCOMPARE(model.inboxEntry(QStringLiteral("nope")), nullptr);
}

void TestModel::children()
{
    Model model;
    fill(model);

    QCOMPARE(model.groups().size(), std::size_t(2));
    QCOMPARE(model.projectsOfGroup(QStringLiteral("g1")).size(), std::size_t(2));
    QCOMPARE(model.projectsOfGroup(QStringLiteral("g2")).size(), std::size_t(1));
    QVERIFY(model.projectsOfGroup(QStringLiteral("nope")).empty());
    QCOMPARE(model.tasksOfProject(QStringLiteral("p1")).size(), std::size_t(2));
    QCOMPARE(model.tasksOfProject(QStringLiteral("p3")).size(), std::size_t(1));
    QVERIFY(model.tasksOfProject(QStringLiteral("p2")).empty());
    QCOMPARE(model.inboxEntries().size(), std::size_t(1));
}

void TestModel::tabGroupAndItemIndexes()
{
    Model model;
    fill(model);
    const Task *t1 = model.task(QStringLiteral("t1"));
    const Task *t2 = model.task(QStringLiteral("t2"));

    QCOMPARE(model.tabGroup(QStringLiteral("tg1")), &t1->tabGroups.at(0));
    QCOMPARE(model.tabGroup(QStringLiteral("tg2")), &t1->tabGroups.at(1));
    QCOMPARE(model.tabGroup(QStringLiteral("tg3")), &t2->tabGroups.at(0));
    QCOMPARE(model.tabGroup(QStringLiteral("nope")), nullptr);
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg2")), t1);
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg3")), t2);
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("nope")), nullptr);

    QCOMPARE(model.item(QStringLiteral("i2")), &t1->tabGroups.at(0).items.at(1));
    QCOMPARE(model.item(QStringLiteral("i3")), &t1->tabGroups.at(1).items.at(0));
    QCOMPARE(model.item(QStringLiteral("i4"))->id, QStringLiteral("i4"));
    QCOMPARE(model.item(QStringLiteral("nope")), nullptr);
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i1")), &t1->tabGroups.at(0));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i3")), &t1->tabGroups.at(1));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i4")), &t2->tabGroups.at(0));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("nope")), nullptr);
}

// A broken sync can leave the same id in two places. The first holder wins:
// the first entity given to reset, the first task by id, and within a task
// the first tab group.
void TestModel::duplicateIdsFirstWins()
{
    ModelData data;
    Group first = makeGroup(QStringLiteral("g1"), QStringLiteral("First"));
    Group second = makeGroup(QStringLiteral("g1"), QStringLiteral("Second"));
    data.groups = {first, second};
    data.projects = {makeProject(QStringLiteral("p1"), QStringLiteral("g1"))};
    TabGroup inA = makeTabGroup(QStringLiteral("tg"), {QStringLiteral("i")});
    inA.name = QStringLiteral("in a");
    TabGroup inB = makeTabGroup(QStringLiteral("tg"), {QStringLiteral("i")});
    inB.name = QStringLiteral("in b");
    TabGroup laterInA = makeTabGroup(QStringLiteral("other"), {QStringLiteral("i")});
    // Given in the order b, a: the index follows the order of ids.
    data.tasks = {makeTask(QStringLiteral("b"), QStringLiteral("p1"), {inB}),
                  makeTask(QStringLiteral("a"), QStringLiteral("p1"), {inA, laterInA})};

    Model model;
    model.reset(std::move(data));
    QCOMPARE(model.group(QStringLiteral("g1"))->name, QStringLiteral("First"));
    QCOMPARE(model.groups().size(), std::size_t(1));
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg"))->id, QStringLiteral("a"));
    QCOMPARE(model.tabGroup(QStringLiteral("tg"))->name, QStringLiteral("in a"));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i")), model.tabGroup(QStringLiteral("tg")));
    QCOMPARE(model.item(QStringLiteral("i")), &model.tabGroup(QStringLiteral("tg"))->items.at(0));
}

// When the holder of a shared id goes, the next holder takes it.
void TestModel::duplicateItemMovesToTheNextHolder()
{
    ModelData data;
    data.tasks = {makeTask(QStringLiteral("a"), QStringLiteral("p"),
                           {makeTabGroup(QStringLiteral("tg"), {QStringLiteral("i")})}),
                  makeTask(QStringLiteral("b"), QStringLiteral("p"),
                           {makeTabGroup(QStringLiteral("tg"), {QStringLiteral("i")})})};
    Model model;
    model.reset(std::move(data));
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg"))->id, QStringLiteral("a"));

    model.removeTask(QStringLiteral("a"));
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg"))->id, QStringLiteral("b"));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i")), &model.task(QStringLiteral("b"))->tabGroups.at(0));

    model.removeTask(QStringLiteral("b"));
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg")), nullptr);
    QCOMPARE(model.item(QStringLiteral("i")), nullptr);
}

void TestModel::taskInTrash()
{
    ModelData data = sampleData();
    data.projects.at(2).trashedAt = QStringLiteral("2026-01-01T00:00:00Z");   // p3, with t3
    data.tasks.at(1).trashedAt = QStringLiteral("2026-01-01T00:00:00Z");      // t2
    Model model;
    model.reset(std::move(data));
    QVERIFY(!model.taskInTrash(QStringLiteral("t1")));
    QVERIFY(model.taskInTrash(QStringLiteral("t2")));
    QVERIFY(model.taskInTrash(QStringLiteral("t3")));
    QVERIFY(!model.taskInTrash(QStringLiteral("nope")));
}

// Needs the real operator== of Entities to see a change.
void TestModel::setWorkspace()
{
    Model model;
    fill(model);
    QSignalSpy spy(&model, &Model::workspaceChanged);

    WorkspaceInfo same = model.workspace();
    model.setWorkspace(same);
    QCOMPARE(spy.count(), 0);

    WorkspaceInfo renamed = same;
    renamed.name = QStringLiteral("Home");
    Profile home;
    home.id = QStringLiteral("home");
    home.name = QStringLiteral("Home");
    renamed.profiles = {home};
    model.setWorkspace(renamed);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(model.workspace().name, QStringLiteral("Home"));
    QCOMPARE(model.profiles().front().id, QStringLiteral("home"));

    // Without profiles, the default one comes back.
    renamed.profiles.clear();
    model.setWorkspace(renamed);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(model.profiles().front().id, QStringLiteral("default"));
}

void TestModel::setGroupEmitsAddedChangedOrNothing()
{
    Model model;
    fill(model);
    QSignalSpy added(&model, &Model::groupAdded);
    QSignalSpy changed(&model, &Model::groupChanged);

    model.setGroup(makeGroup(QStringLiteral("g3"), QStringLiteral("New")));
    QCOMPARE(spied(added), QStringList{QStringLiteral("g3")});
    QCOMPARE(model.group(QStringLiteral("g3"))->name, QStringLiteral("New"));

    model.setGroup(*model.group(QStringLiteral("g1")));
    QCOMPARE(changed.count(), 0);

    Group renamed = *model.group(QStringLiteral("g1"));
    renamed.name = QStringLiteral("Renamed");
    model.setGroup(renamed);
    QCOMPARE(spied(changed), QStringList{QStringLiteral("g1")});
    QCOMPARE(model.group(QStringLiteral("g1"))->name, QStringLiteral("Renamed"));

    // An empty id is ignored.
    model.setGroup(makeGroup(QString(), QStringLiteral("Nameless")));
    QCOMPARE(added.count(), 1);
    QCOMPARE(model.groups().size(), std::size_t(3));
}

void TestModel::setProjectEmitsAddedChangedOrNothing()
{
    Model model;
    fill(model);
    QSignalSpy added(&model, &Model::projectAdded);
    QSignalSpy changed(&model, &Model::projectChanged);

    model.setProject(makeProject(QStringLiteral("p4"), QStringLiteral("g2")));
    QCOMPARE(spied(added), QStringList{QStringLiteral("p4")});
    QCOMPARE(model.projectsOfGroup(QStringLiteral("g2")).size(), std::size_t(2));

    model.setProject(*model.project(QStringLiteral("p1")));
    QCOMPARE(changed.count(), 0);

    Project moved = *model.project(QStringLiteral("p1"));
    moved.groupId = QStringLiteral("g2");
    model.setProject(moved);
    QCOMPARE(spied(changed), QStringList{QStringLiteral("p1")});
    QCOMPARE(model.projectsOfGroup(QStringLiteral("g2")).size(), std::size_t(3));
}

void TestModel::setTaskEmitsAddedChangedOrNothing()
{
    Model model;
    fill(model);
    QSignalSpy added(&model, &Model::taskAdded);
    QSignalSpy changed(&model, &Model::taskChanged);

    model.setTask(makeTask(QStringLiteral("t4"), QStringLiteral("p2"),
                           {makeTabGroup(QStringLiteral("tg4"), {QStringLiteral("i5")})}));
    QCOMPARE(spied(added), QStringList{QStringLiteral("t4")});
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg4"))->id, QStringLiteral("t4"));
    QCOMPARE(model.item(QStringLiteral("i5"))->id, QStringLiteral("i5"));

    model.setTask(*model.task(QStringLiteral("t1")));
    QCOMPARE(changed.count(), 0);

    Task done = *model.task(QStringLiteral("t1"));
    done.state = TaskState::Done;
    model.setTask(done);
    QCOMPARE(spied(changed), QStringList{QStringLiteral("t1")});
    QVERIFY(model.task(QStringLiteral("t1"))->isClosed());
}

void TestModel::setTaskUpdatesIndexes()
{
    Model model;
    fill(model);

    // tg2 and its item i3 move from t1 to t2.
    Task t1 = *model.task(QStringLiteral("t1"));
    Task t2 = *model.task(QStringLiteral("t2"));
    t2.tabGroups.push_back(t1.tabGroups.at(1));
    t1.tabGroups.pop_back();
    model.setTask(t2);
    // While both hold it, the first holder keeps it.
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg2"))->id, QStringLiteral("t1"));
    model.setTask(t1);
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg2"))->id, QStringLiteral("t2"));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i3")), &model.task(QStringLiteral("t2"))->tabGroups.at(1));

    // An item removed from its tab group leaves the index.
    Task t2Changed = *model.task(QStringLiteral("t2"));
    t2Changed.tabGroups.at(0).items.clear();
    model.setTask(t2Changed);
    QCOMPARE(model.item(QStringLiteral("i4")), nullptr);
}

void TestModel::setTabGroup()
{
    Model model;
    fill(model);
    QSignalSpy changed(&model, &Model::taskChanged);
    QSignalSpy added(&model, &Model::taskAdded);

    // A new tab group is added at the end of the task.
    model.setTabGroup(QStringLiteral("t3"), makeTabGroup(QStringLiteral("tg9"), {QStringLiteral("i9")}));
    QCOMPARE(spied(changed), QStringList{QStringLiteral("t3")});
    QCOMPARE(added.count(), 0);
    QCOMPARE(model.taskOfTabGroup(QStringLiteral("tg9"))->id, QStringLiteral("t3"));
    QCOMPARE(model.item(QStringLiteral("i9"))->id, QStringLiteral("i9"));

    // An existing one is replaced in place.
    TabGroup renamed = *model.tabGroup(QStringLiteral("tg1"));
    renamed.name = QStringLiteral("Renamed");
    renamed.colour = QStringLiteral("blue");
    model.setTabGroup(QStringLiteral("t1"), renamed);
    QCOMPARE(changed.count(), 2);
    QCOMPARE(changed.at(1).at(0).toString(), QStringLiteral("t1"));
    QCOMPARE(model.task(QStringLiteral("t1"))->tabGroups.size(), std::size_t(2));
    QCOMPARE(model.task(QStringLiteral("t1"))->tabGroups.at(0).name, QStringLiteral("Renamed"));
    QCOMPARE(model.tabGroup(QStringLiteral("tg1"))->colour, QStringLiteral("blue"));

    // An equal tab group changes nothing.
    model.setTabGroup(QStringLiteral("t1"), renamed);
    QCOMPARE(changed.count(), 2);

    // An unknown task is ignored.
    model.setTabGroup(QStringLiteral("nope"), makeTabGroup(QStringLiteral("tg8"), {}));
    QCOMPARE(changed.count(), 2);
    QCOMPARE(model.tabGroup(QStringLiteral("tg8")), nullptr);
}

void TestModel::setItem()
{
    Model model;
    fill(model);
    QSignalSpy changed(&model, &Model::taskChanged);

    // A new item is added at the end of the tab group.
    model.setItem(QStringLiteral("tg3"), makeItem(QStringLiteral("i8")));
    QCOMPARE(spied(changed), QStringList{QStringLiteral("t2")});
    QCOMPARE(model.tabGroup(QStringLiteral("tg3"))->items.size(), std::size_t(2));
    QCOMPARE(model.tabGroup(QStringLiteral("tg3"))->items.at(1).id, QStringLiteral("i8"));
    QCOMPARE(model.tabGroupOfItem(QStringLiteral("i8")), model.tabGroup(QStringLiteral("tg3")));

    // An existing one is replaced in place.
    Item renamed = *model.item(QStringLiteral("i1"));
    renamed.title = QStringLiteral("Renamed");
    model.setItem(QStringLiteral("tg1"), renamed);
    QCOMPARE(changed.count(), 2);
    QCOMPARE(changed.at(1).at(0).toString(), QStringLiteral("t1"));
    QCOMPARE(model.tabGroup(QStringLiteral("tg1"))->items.size(), std::size_t(2));
    QCOMPARE(model.tabGroup(QStringLiteral("tg1"))->items.at(0).title, QStringLiteral("Renamed"));

    // An equal item changes nothing.
    model.setItem(QStringLiteral("tg1"), renamed);
    QCOMPARE(changed.count(), 2);

    // An unknown tab group is ignored.
    model.setItem(QStringLiteral("nope"), makeItem(QStringLiteral("i7")));
    QCOMPARE(changed.count(), 2);
    QCOMPARE(model.item(QStringLiteral("i7")), nullptr);
}

void TestModel::setInboxEntry()
{
    Model model;
    fill(model);
    QSignalSpy added(&model, &Model::inboxEntryAdded);
    QSignalSpy changed(&model, &Model::inboxEntryChanged);

    model.setInboxEntry(makeEntry(QStringLiteral("e2"), QStringLiteral("2026-02-01T00:00:00Z")));
    QCOMPARE(spied(added), QStringList{QStringLiteral("e2")});

    model.setInboxEntry(*model.inboxEntry(QStringLiteral("e1")));
    QCOMPARE(changed.count(), 0);

    InboxEntry named = *model.inboxEntry(QStringLiteral("e1"));
    named.suggestedName = QStringLiteral("Review");
    model.setInboxEntry(named);
    QCOMPARE(spied(changed), QStringList{QStringLiteral("e1")});
    QCOMPARE(model.inboxEntry(QStringLiteral("e1"))->suggestedName, QStringLiteral("Review"));
}

void TestModel::removeGroupRemovesChildrenFirst()
{
    Model model;
    fill(model);
    QStringList removed;
    connect(&model, &Model::taskRemoved, this, [&](const QString &id) {
        // The task is gone, its project not yet.
        QCOMPARE(model.task(id), nullptr);
        QVERIFY(model.project(QStringLiteral("p1")));
        removed.append(QStringLiteral("task ") + id);
    });
    connect(&model, &Model::projectRemoved, this, [&](const QString &id) {
        QVERIFY(model.group(QStringLiteral("g1")));
        removed.append(QStringLiteral("project ") + id);
    });
    connect(&model, &Model::groupRemoved, this, [&](const QString &id) {
        QCOMPARE(model.group(id), nullptr);
        removed.append(QStringLiteral("group ") + id);
    });

    model.removeGroup(QStringLiteral("g1"));
    // One signal per entity: tasks before their project, projects before
    // their group.
    QCOMPARE(removed, (QStringList{QStringLiteral("task t1"), QStringLiteral("task t2"),
                                   QStringLiteral("project p1"), QStringLiteral("project p2"),
                                   QStringLiteral("group g1")}));
    QCOMPARE(model.group(QStringLiteral("g1")), nullptr);
    QCOMPARE(model.project(QStringLiteral("p2")), nullptr);
    QCOMPARE(model.tabGroup(QStringLiteral("tg1")), nullptr);
    QCOMPARE(model.item(QStringLiteral("i4")), nullptr);
    // The other group stays.
    QVERIFY(model.task(QStringLiteral("t3")));
}

void TestModel::removeProjectRemovesTasksFirst()
{
    Model model;
    fill(model);
    QStringList removed;
    connect(&model, &Model::taskRemoved, this, [&](const QString &id) { removed.append(id); });
    connect(&model, &Model::projectRemoved, this, [&](const QString &id) { removed.append(id); });
    QSignalSpy groupSpy(&model, &Model::groupRemoved);

    model.removeProject(QStringLiteral("p1"));
    QCOMPARE(removed, (QStringList{QStringLiteral("t1"), QStringLiteral("t2"), QStringLiteral("p1")}));
    QCOMPARE(groupSpy.count(), 0);
    QVERIFY(model.group(QStringLiteral("g1")));
    QVERIFY(model.project(QStringLiteral("p2")));
}

void TestModel::removeTask()
{
    Model model;
    fill(model);
    QSignalSpy spy(&model, &Model::taskRemoved);
    model.removeTask(QStringLiteral("t1"));
    QCOMPARE(spied(spy), QStringList{QStringLiteral("t1")});
    QCOMPARE(model.task(QStringLiteral("t1")), nullptr);
    QCOMPARE(model.tabGroup(QStringLiteral("tg2")), nullptr);
    QCOMPARE(model.item(QStringLiteral("i1")), nullptr);
    QCOMPARE(model.tasksOfProject(QStringLiteral("p1")).size(), std::size_t(1));
}

void TestModel::removeInboxEntry()
{
    Model model;
    fill(model);
    QSignalSpy spy(&model, &Model::inboxEntryRemoved);
    model.removeInboxEntry(QStringLiteral("e1"));
    QCOMPARE(spied(spy), QStringList{QStringLiteral("e1")});
    QVERIFY(model.inboxEntries().empty());
}

// By the item's addedAt, then by id.
void TestModel::inboxOrder()
{
    ModelData data;
    data.inbox = {makeEntry(QStringLiteral("c"), QStringLiteral("2026-03-01T00:00:00Z")),
                  makeEntry(QStringLiteral("b"), QStringLiteral("2026-01-01T00:00:00Z")),
                  makeEntry(QStringLiteral("d"), QStringLiteral("2026-01-01T00:00:00Z")),
                  makeEntry(QStringLiteral("a"), QStringLiteral("2026-02-01T00:00:00Z"))};
    Model model;
    model.reset(std::move(data));
    QCOMPARE(ids(model.inboxEntries()),
             (QStringList{QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("a"), QStringLiteral("c")}));
}

void TestModel::unknownIdsAreIgnored()
{
    Model model;
    fill(model);
    QSignalSpy groups(&model, &Model::groupRemoved);
    QSignalSpy projects(&model, &Model::projectRemoved);
    QSignalSpy tasks(&model, &Model::taskRemoved);
    QSignalSpy inbox(&model, &Model::inboxEntryRemoved);
    QSignalSpy changed(&model, &Model::taskChanged);

    model.removeGroup(QStringLiteral("nope"));
    model.removeProject(QStringLiteral("nope"));
    model.removeTask(QStringLiteral("nope"));
    model.removeInboxEntry(QStringLiteral("nope"));
    model.setTabGroup(QStringLiteral("nope"), makeTabGroup(QStringLiteral("x"), {}));
    model.setItem(QStringLiteral("nope"), makeItem(QStringLiteral("x")));
    QCOMPARE(groups.count(), 0);
    QCOMPARE(projects.count(), 0);
    QCOMPARE(tasks.count(), 0);
    QCOMPARE(inbox.count(), 0);
    QCOMPARE(changed.count(), 0);
    QCOMPARE(model.groups().size(), std::size_t(2));
}

void TestModel::pointersStayValid()
{
    Model model;
    fill(model);
    const Group *group = model.group(QStringLiteral("g1"));
    const Task *task = model.task(QStringLiteral("t1"));
    const TabGroup *tabGroup = model.tabGroup(QStringLiteral("tg1"));
    const Item *item = model.item(QStringLiteral("i1"));

    for (int i = 0; i < 20; ++i) {
        model.setGroup(makeGroup(QStringLiteral("extra%1").arg(i)));
        model.setTask(makeTask(QStringLiteral("extra%1").arg(i), QStringLiteral("p2")));
    }
    model.removeTask(QStringLiteral("t2"));

    QCOMPARE(model.group(QStringLiteral("g1")), group);
    QCOMPARE(model.task(QStringLiteral("t1")), task);
    QCOMPARE(model.tabGroup(QStringLiteral("tg1")), tabGroup);
    QCOMPARE(model.item(QStringLiteral("i1")), item);
    QCOMPARE(item->id, QStringLiteral("i1"));
}

QTEST_GUILESS_MAIN(TestModel)
#include "tst_model.moc"
