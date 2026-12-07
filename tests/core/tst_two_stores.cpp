// Tests two Model and Store pairs on one workspace folder, as two app
// instances or two computers with a sync tool would have: each sees the
// other's creates, edits, moves and removals, and neither writes back what
// it reloaded.
#include "core/FileWriter.h"
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

constexpr int kTimeout = 10000;

QString uid(char prefix, int n)
{
    return QLatin1Char(prefix) + QStringLiteral("0000000-0000-4000-8000-%1").arg(n, 12, 10, QLatin1Char('0'));
}

Item makeItem(const QString &id)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = QStringLiteral("Page ") + id;
    item.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/") + id}};
    item.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
    return item;
}

TabGroup makeTabGroup(const QString &id, const QString &itemId)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = QStringLiteral("Tab group ") + id;
    tabGroup.items.push_back(makeItem(itemId));
    return tabGroup;
}

// One app instance: a model, its store, and a spy on what its writer wrote.
struct Instance {
    Model model;
    Store store{model};
    std::unique_ptr<QSignalSpy> written;

    bool open(const QString &dir)
    {
        store.setWriteDelay(20);
        store.setReloadDelay(50);
        if (!store.open(dir).opened)
            return false;
        auto *writer = store.findChild<FileWriter *>();
        if (!writer)
            return false;
        written = std::make_unique<QSignalSpy>(writer, &FileWriter::written);
        return true;
    }

    // The tab groups of a task, by id; empty for an unknown task.
    QStringList tabGroupsOf(const QString &taskId) const
    {
        QStringList ids;
        if (const Task *task = model.task(taskId)) {
            for (const TabGroup &tabGroup : task->tabGroups)
                ids << tabGroup.id;
        }
        return ids;
    }
};

} // namespace

class TestTwoStores : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void createsEditsMovesAndRemovals();
    void bothEditDifferentFiles();
    void ownContentWrittenAgainElsewhereIsReloaded();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Instance> m_a;
    std::unique_ptr<Instance> m_b;
};

void TestTwoStores::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    QFile file(m_dir->filePath(store::workspaceFileName()));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Shared" })").arg(uid('9', 1)).toUtf8());
    file.close();

    m_a = std::make_unique<Instance>();
    m_b = std::make_unique<Instance>();
    QVERIFY(m_a->open(m_dir->path()));
    QVERIFY(m_b->open(m_dir->path()));
}

void TestTwoStores::cleanup()
{
    m_a.reset();
    m_b.reset();
    m_dir.reset();
}

void TestTwoStores::createsEditsMovesAndRemovals()
{
    Model &a = m_a->model;
    Model &b = m_b->model;
    const QString group = uid('a', 1);
    const QString project = uid('b', 1);
    const QString first = uid('c', 1);
    const QString second = uid('c', 2);
    const QString tabGroup = uid('d', 1);
    const QString entry = uid('f', 1);

    // Creates in A.
    Group newGroup;
    newGroup.id = group;
    newGroup.name = QStringLiteral("Work");
    a.setGroup(newGroup);
    Project newProject;
    newProject.id = project;
    newProject.groupId = group;
    newProject.name = QStringLiteral("Backend");
    a.setProject(newProject);
    Task firstTask;
    firstTask.id = first;
    firstTask.projectId = project;
    firstTask.title = QStringLiteral("Review");
    firstTask.tabGroups.push_back(makeTabGroup(tabGroup, uid('e', 1)));
    a.setTask(firstTask);
    Task secondTask;
    secondTask.id = second;
    secondTask.projectId = project;
    secondTask.title = QStringLiteral("Release");
    a.setTask(secondTask);
    InboxEntry newEntry;
    newEntry.id = entry;
    newEntry.item = makeItem(uid('e', 2));
    a.setInboxEntry(newEntry);

    QTRY_VERIFY_WITH_TIMEOUT(b.task(first) && b.task(second) && b.inboxEntry(entry), kTimeout);
    QCOMPARE(*b.group(group), *a.group(group));
    QCOMPARE(*b.project(project), *a.project(project));
    QCOMPARE(*b.task(first), *a.task(first));
    QCOMPARE(*b.inboxEntry(entry), *a.inboxEntry(entry));

    // Edits in B.
    Task renamed = *b.task(first);
    renamed.title = QStringLiteral("Review MR 13500");
    renamed.tabGroups.front().name = QStringLiteral("Review");
    b.setTask(renamed);
    WorkspaceInfo workspace = b.workspace();
    workspace.name = QStringLiteral("Shared, renamed");
    b.setWorkspace(workspace);
    QTRY_COMPARE_WITH_TIMEOUT(a.task(first)->title, QStringLiteral("Review MR 13500"), kTimeout);
    QTRY_COMPARE_WITH_TIMEOUT(a.workspace().name, QStringLiteral("Shared, renamed"), kTimeout);
    QCOMPARE(a.tabGroup(tabGroup)->name, QStringLiteral("Review"));

    // A move of a tab group in A, as Model::moveTabGroup signals it: the
    // destination first, then the source.
    Task to = *a.task(second);
    to.tabGroups.push_back(*a.tabGroup(tabGroup));
    a.setTask(to);
    Task from = *a.task(first);
    from.tabGroups.clear();
    a.setTask(from);
    QTRY_VERIFY_WITH_TIMEOUT(m_b->tabGroupsOf(first).isEmpty() && m_b->tabGroupsOf(second) == QStringList{tabGroup},
                             kTimeout);
    QVERIFY(b.taskOfTabGroup(tabGroup));
    QCOMPARE(b.taskOfTabGroup(tabGroup)->id, second);

    // Removals in B: the entry, then the group with everything in it.
    b.removeInboxEntry(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!a.inboxEntry(entry), kTimeout);
    b.removeGroup(group);
    QTRY_VERIFY_WITH_TIMEOUT(!a.group(group), kTimeout);
    QVERIFY(!a.project(project));
    QVERIFY(!a.task(first));
    QVERIFY(!a.task(second));

    // Settled: the folder holds only the workspace file, and neither side
    // has a problem.
    QTest::qWait(300);
    m_a->store.flush();
    m_b->store.flush();
    for (const QString &folder : {QStringLiteral("groups"), QStringLiteral("projects"), QStringLiteral("tasks"),
                                  QStringLiteral("inbox")})
        QVERIFY2(QDir(m_dir->filePath(folder)).entryList(QDir::Files).isEmpty(), qPrintable(folder));
    QVERIFY(m_a->store.problems().empty());
    QVERIFY(m_b->store.problems().empty());
    QVERIFY(a.groups().empty());
    QVERIFY(b.groups().empty());
}

// Each writes its own files at the same time; neither writes back what it
// reloaded, so nothing goes back and forth.
void TestTwoStores::bothEditDifferentFiles()
{
    Model &a = m_a->model;
    Model &b = m_b->model;
    Group fromA;
    fromA.id = uid('a', 1);
    fromA.name = QStringLiteral("From A");
    a.setGroup(fromA);
    Group fromB;
    fromB.id = uid('a', 2);
    fromB.name = QStringLiteral("From B");
    b.setGroup(fromB);

    QTRY_VERIFY_WITH_TIMEOUT(a.group(uid('a', 2)) && b.group(uid('a', 1)), kTimeout);
    QTest::qWait(400);
    QCOMPARE(m_a->written->count(), 1);
    QCOMPARE(m_b->written->count(), 1);
    QCOMPARE(m_a->written->at(0).at(0).toString(), QStringLiteral("groups/%1.json").arg(uid('a', 1)));
    QCOMPARE(m_b->written->at(0).at(0).toString(), QStringLiteral("groups/%1.json").arg(uid('a', 2)));
}

// A writes a task as done. B sets it active, which A reloads, then sets it
// done again: B's file is now byte for byte what A wrote first. A must still
// reload it, since that content is no longer A's own last write.
void TestTwoStores::ownContentWrittenAgainElsewhereIsReloaded()
{
    Model &a = m_a->model;
    Model &b = m_b->model;
    const QString taskId = uid('c', 1);

    Group group;
    group.id = uid('a', 1);
    group.name = QStringLiteral("Work");
    a.setGroup(group);
    Project project;
    project.id = uid('b', 1);
    project.groupId = group.id;
    project.name = QStringLiteral("Backend");
    a.setProject(project);
    Task task;
    task.id = taskId;
    task.projectId = project.id;
    task.title = QStringLiteral("Review");
    task.state = TaskState::Done;
    a.setTask(task);
    QTRY_VERIFY_WITH_TIMEOUT(b.task(taskId), kTimeout);
    QCOMPARE(b.task(taskId)->state, TaskState::Done);

    Task active = *b.task(taskId);
    active.state = TaskState::Active;
    b.setTask(active);
    QTRY_COMPARE_WITH_TIMEOUT(a.task(taskId)->state, TaskState::Active, kTimeout);

    Task done = *b.task(taskId);
    done.state = TaskState::Done;
    b.setTask(done);
    QTRY_COMPARE_WITH_TIMEOUT(a.task(taskId)->state, TaskState::Done, kTimeout);
    QCOMPARE(*a.task(taskId), *b.task(taskId));
}

QTEST_GUILESS_MAIN(TestTwoStores)
#include "tst_two_stores.moc"
