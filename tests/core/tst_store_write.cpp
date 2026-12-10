// Adapted from mirante-core tests/core/tst_store_write.cpp.
//
// Tests that the Store writes the model's changes: each change writes its
// file after the delay, flush and close write at once, removals delete files,
// writes keep the order of the model's signals, the sample is read-only,
// files that cannot be read or that a newer version wrote are never written
// over, failed writes are problems that are tried again, and focus tab
// groups are written to focus/.
#include "core/FileWriter.h"
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

QString groupPath(const QString &id) { return QStringLiteral("groups/%1.json").arg(id); }
QString projectPath(const QString &id) { return QStringLiteral("projects/%1.json").arg(id); }
QString taskPath(const QString &id) { return QStringLiteral("tasks/%1.json").arg(id); }
QString inboxPath(const QString &id) { return QStringLiteral("inbox/%1.json").arg(id); }
QString focusPath(const QString &id) { return QStringLiteral("focus/%1.json").arg(id); }

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void writeFile(const QString &path, const QByteArray &content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).path()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(content), qint64(content.size()));
}

Group makeGroup(const QString &id, const QString &name)
{
    Group group;
    group.id = id;
    group.name = name;
    return group;
}

Project makeProject(const QString &id, const QString &groupId)
{
    Project project;
    project.id = id;
    project.groupId = groupId;
    project.name = QStringLiteral("Project ") + id;
    return project;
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

Task makeTask(const QString &id, const QString &projectId)
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = QStringLiteral("Task ") + id;
    return task;
}

InboxEntry makeEntry(const QString &id, const QString &itemId)
{
    InboxEntry entry;
    entry.id = id;
    entry.item = makeItem(itemId);
    return entry;
}

FocusGroup makeFocusGroup(const QString &id, const QStringList &items)
{
    FocusGroup group;
    group.id = id;
    group.name = QStringLiteral("Focus ") + id;
    group.items = items;
    return group;
}

QStringList pathsOf(const QSignalSpy &spy)
{
    QStringList paths;
    for (const QList<QVariant> &arguments : spy)
        paths << arguments.at(0).toString();
    return paths;
}

QStringList problemFiles(const Store &store)
{
    QStringList files;
    for (const LoadProblem &problem : store.problems())
        files << problem.file;
    return files;
}

QString problemOf(const Store &store, const QString &file)
{
    for (const LoadProblem &problem : store.problems()) {
        if (problem.file == file)
            return problem.message;
    }
    return {};
}

} // namespace

class TestStoreWrite : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void writesEachKindAfterTheDelay();
    void flushWritesAtOnce();
    void closeAndDestructionFlush();
    void writesUnknownFieldsBack();
    void reloadIsNotWrittenBack();
    void removalsDeleteFiles();
    void removingAGroupDeletesItsChildren();
    void movingATabGroupWritesTheNewTaskFirst();
    void filingWritesTheTaskBeforeDeletingTheEntry();
    void sampleIsReadOnly();
    void newerFileIsNeverWrittenOver();
    void unreadableFileIsNeverWrittenOver();
    void workspaceIsNeverDeleted();
    void failedWriteIsAProblemAndRetried();
    void failedMoveWriteHoldsBackTheSource();
    void failedFilingWriteKeepsTheEntry();
    void fileForAndSerialise();
    void focusGroupsWritten();
    void removingAnItemWritesItsTaskBeforeTheFocusGroup();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString path(const QString &relPath) const { return m_dir->filePath(relPath); }
    QJsonObject json(const QString &relPath) const
    {
        return QJsonDocument::fromJson(readFile(path(relPath))).object();
    }
    // A workspace with one group, project and task.
    void makeWorkspace();
    // Opens the workspace with a store that writes at once on flush and
    // after a short delay.
    void open(Store &store);
};

void TestStoreWrite::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    makeWorkspace();
}

void TestStoreWrite::cleanup()
{
    m_dir.reset();
}

void TestStoreWrite::makeWorkspace()
{
    writeFile(path(QStringLiteral("workspace.mirantepages")),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Test",
                  "profiles": [ { "id": "default", "name": "Default" } ], "defaultProfile": "default" })")
                  .arg(uid('9', 1)).toUtf8());
    writeFile(path(groupPath(uid('a', 1))),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Work" })").arg(uid('a', 1)).toUtf8());
    writeFile(path(projectPath(uid('b', 1))),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "groupId": "%2", "name": "Backend" })")
                  .arg(uid('b', 1), uid('a', 1)).toUtf8());
    writeFile(path(taskPath(uid('c', 1))),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "projectId": "%2", "title": "Review" })")
                  .arg(uid('c', 1), uid('b', 1)).toUtf8());
}

void TestStoreWrite::open(Store &store)
{
    store.setWriteDelay(50);
    store.setReloadDelay(50);
    const LoadResult result = store.open(m_dir->path());
    QVERIFY(result.opened);
    QVERIFY(result.problems.empty());
    QVERIFY(!store.isReadOnly());
    QCOMPARE(store.dir(), m_dir->path());
}

void TestStoreWrite::writesEachKindAfterTheDelay()
{
    Model model;
    Store store(model);
    store.setWriteDelay(300);
    QVERIFY(store.open(m_dir->path()).opened);
    QVERIFY(!store.isReadOnly());

    const QString group = uid('a', 2);
    const QString project = uid('b', 2);
    const QString task = uid('c', 2);
    const QString entry = uid('f', 1);
    model.setGroup(makeGroup(group, QStringLiteral("Home")));
    model.setProject(makeProject(project, group));
    Task newTask = makeTask(task, project);
    newTask.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 1)));
    model.setTask(newTask);
    model.setInboxEntry(makeEntry(entry, uid('e', 2)));
    WorkspaceInfo workspace = model.workspace();
    workspace.name = QStringLiteral("Renamed");
    model.setWorkspace(workspace);

    // Nothing before the delay.
    QTest::qWait(100);
    QVERIFY(!QFile::exists(path(groupPath(group))));
    QVERIFY(!QFile::exists(path(inboxPath(entry))));

    // The workspace changed last, so its file is written last: a write never
    // lands before an earlier one. Waiting for an earlier file instead is not
    // enough on Windows, where a virus scanner can make the last write fail
    // for a moment, to be tried again five seconds later.
    QTRY_COMPARE_WITH_TIMEOUT(json(QStringLiteral("workspace.mirantepages")).value(QStringLiteral("name")).toString(),
                              QStringLiteral("Renamed"), kTimeout);
    QCOMPARE(json(groupPath(group)).value(QStringLiteral("name")).toString(), QStringLiteral("Home"));
    QCOMPARE(json(projectPath(project)).value(QStringLiteral("groupId")).toString(), group);
    const QJsonObject taskJson = json(taskPath(task));
    QCOMPARE(taskJson.value(QStringLiteral("tabGroups")).toArray().size(), 1);
    QCOMPARE(taskJson.value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(json(inboxPath(entry)).value(QStringLiteral("item")).toObject().value(QStringLiteral("id")).toString(),
             uid('e', 2));
    // The inbox/ folder is made for the first entry.
    QVERIFY(QFileInfo(path(QStringLiteral("inbox"))).isDir());
    QCOMPARE(json(QStringLiteral("workspace.mirantepages")).value(QStringLiteral("id")).toString(), uid('9', 1));

    // Each file is exactly what fileFor() gives.
    for (const QString &file : {groupPath(group), projectPath(project), taskPath(task), inboxPath(entry),
                                QStringLiteral("workspace.mirantepages")})
        QCOMPARE(readFile(path(file)), store::toBytes(*store::fileFor(model, file)));

    // A change to an existing entity.
    Task changed = *model.task(uid('c', 1));
    changed.title = QStringLiteral("Review again");
    model.setTask(changed);
    QTRY_COMPARE_WITH_TIMEOUT(json(taskPath(uid('c', 1))).value(QStringLiteral("title")).toString(),
                              QStringLiteral("Review again"), kTimeout);
    QVERIFY(store.problems().empty());
}

void TestStoreWrite::flushWritesAtOnce()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);

    model.setGroup(makeGroup(uid('a', 2), QStringLiteral("Home")));
    QVERIFY(!QFile::exists(path(groupPath(uid('a', 2)))));
    store.flush();
    QCOMPARE(json(groupPath(uid('a', 2))).value(QStringLiteral("name")).toString(), QStringLiteral("Home"));
}

void TestStoreWrite::closeAndDestructionFlush()
{
    {
        Model model;
        Store store(model);
        store.setWriteDelay(60000);
        QVERIFY(store.open(m_dir->path()).opened);
        model.setGroup(makeGroup(uid('a', 2), QStringLiteral("Closed")));
        store.close();
        QCOMPARE(json(groupPath(uid('a', 2))).value(QStringLiteral("name")).toString(), QStringLiteral("Closed"));
        QVERIFY(store.isReadOnly());
        QVERIFY(model.groups().empty());

        // Opening another folder flushes the previous one too.
        QVERIFY(store.open(m_dir->path()).opened);
        model.setGroup(makeGroup(uid('a', 3), QStringLiteral("Reopened")));
        QTemporaryDir other;
        QVERIFY(other.isValid());
        writeFile(other.filePath(QStringLiteral("workspace.mirantepages")),
                  QStringLiteral(R"({ "schemaVersion": 1, "id": "%1" })").arg(uid('9', 2)).toUtf8());
        QVERIFY(store.open(other.path()).opened);
        QCOMPARE(json(groupPath(uid('a', 3))).value(QStringLiteral("name")).toString(),
                 QStringLiteral("Reopened"));
        QVERIFY(!QFile::exists(other.filePath(groupPath(uid('a', 3)))));
        store.close();
    }
    {
        Model model;
        auto store = std::make_unique<Store>(model);
        store->setWriteDelay(60000);
        QVERIFY(store->open(m_dir->path()).opened);
        model.setGroup(makeGroup(uid('a', 4), QStringLiteral("Destroyed")));
        store.reset();
        QCOMPARE(json(groupPath(uid('a', 4))).value(QStringLiteral("name")).toString(),
                 QStringLiteral("Destroyed"));
    }
}

void TestStoreWrite::writesUnknownFieldsBack()
{
    writeFile(path(groupPath(uid('a', 1))),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Work", "future": { "keep": [1, 2] } })")
                  .arg(uid('a', 1)).toUtf8());
    Model model;
    Store store(model);
    open(store);

    Group group = *model.group(uid('a', 1));
    group.name = QStringLiteral("Office");
    model.setGroup(group);
    store.flush();
    const QJsonObject written = json(groupPath(uid('a', 1)));
    QCOMPARE(written.value(QStringLiteral("name")).toString(), QStringLiteral("Office"));
    QCOMPARE(written.value(QStringLiteral("future")).toObject(),
             (QJsonObject{{QStringLiteral("keep"), QJsonArray{1, 2}}}));
}

void TestStoreWrite::reloadIsNotWrittenBack()
{
    Model model;
    Store store(model);
    open(store);
    auto *writer = store.findChild<FileWriter *>();
    QVERIFY(writer);
    QSignalSpy written(writer, &FileWriter::written);

    // Compact JSON, which a write would make indented.
    const QByteArray external = QStringLiteral(R"({"schemaVersion":1,"id":"%1","name":"Changed"})")
                                    .arg(uid('a', 1)).toUtf8();
    writeFile(path(groupPath(uid('a', 1))), external);
    QTRY_COMPARE_WITH_TIMEOUT(model.group(uid('a', 1))->name, QStringLiteral("Changed"), kTimeout);
    QTest::qWait(300);
    store.flush();
    QCOMPARE(written.count(), 0);
    QCOMPARE(readFile(path(groupPath(uid('a', 1)))), external);
}

void TestStoreWrite::removalsDeleteFiles()
{
    Model model;
    Store store(model);
    open(store);
    model.setInboxEntry(makeEntry(uid('f', 1), uid('e', 1)));
    store.flush();
    QVERIFY(QFile::exists(path(inboxPath(uid('f', 1)))));

    model.removeInboxEntry(uid('f', 1));
    model.removeTask(uid('c', 1));
    store.flush();
    QVERIFY(!QFile::exists(path(inboxPath(uid('f', 1)))));
    QVERIFY(!QFile::exists(path(taskPath(uid('c', 1)))));
    QVERIFY(QFile::exists(path(projectPath(uid('b', 1)))));
    QVERIFY(store.problems().empty());
}

void TestStoreWrite::removingAGroupDeletesItsChildren()
{
    Model model;
    Store store(model);
    open(store);
    model.setTask(makeTask(uid('c', 2), uid('b', 1)));
    store.flush();
    QVERIFY(QFile::exists(path(taskPath(uid('c', 2)))));
    auto *writer = store.findChild<FileWriter *>();
    QVERIFY(writer);
    QSignalSpy written(writer, &FileWriter::written);

    model.removeGroup(uid('a', 1));
    store.flush();
    for (const QString &file : {groupPath(uid('a', 1)), projectPath(uid('b', 1)), taskPath(uid('c', 1)),
                                taskPath(uid('c', 2))})
        QVERIFY2(!QFile::exists(path(file)), qPrintable(file));
    // Children go first, so a crash in between leaves no child without its parent.
    const QStringList order = pathsOf(written);
    QCOMPARE(order.size(), 4);
    QCOMPARE(order.last(), groupPath(uid('a', 1)));
    QCOMPARE(order.at(2), projectPath(uid('b', 1)));
}

// Model::moveTabGroup emits taskChanged(to), then taskChanged(from). This
// drives the same signals with setTask(), destination first, while the
// source's file is already pending.
void TestStoreWrite::movingATabGroupWritesTheNewTaskFirst()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);
    Task from = *model.task(uid('c', 1));
    from.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 1)));
    model.setTask(from);
    model.setTask(makeTask(uid('c', 2), uid('b', 1)));
    store.flush();

    auto *writer = store.findChild<FileWriter *>();
    QVERIFY(writer);
    QSignalSpy written(writer, &FileWriter::written);

    // A change to the source is already pending.
    from.title = QStringLiteral("Review, moving");
    model.setTask(from);
    // The move: the destination gets the tab group, then the source loses it.
    Task to = *model.task(uid('c', 2));
    to.tabGroups.push_back(from.tabGroups.front());
    model.setTask(to);
    from.tabGroups.clear();
    model.setTask(from);
    store.flush();

    QCOMPARE(pathsOf(written), (QStringList{taskPath(uid('c', 2)), taskPath(uid('c', 1))}));
    QCOMPARE(json(taskPath(uid('c', 2))).value(QStringLiteral("tabGroups")).toArray().size(), 1);
    QCOMPARE(json(taskPath(uid('c', 1))).value(QStringLiteral("tabGroups")).toArray().size(), 0);
    QCOMPARE(json(taskPath(uid('c', 1))).value(QStringLiteral("title")).toString(),
             QStringLiteral("Review, moving"));
}

void TestStoreWrite::filingWritesTheTaskBeforeDeletingTheEntry()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);
    const InboxEntry entry = makeEntry(uid('f', 1), uid('e', 1));
    model.setInboxEntry(entry);
    Task task = *model.task(uid('c', 1));
    task.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 9)));
    model.setTask(task);
    store.flush();

    auto *writer = store.findChild<FileWriter *>();
    QVERIFY(writer);
    QSignalSpy written(writer, &FileWriter::written);

    // The entry was changed, so its file is pending, before it is filed.
    InboxEntry renamed = entry;
    renamed.suggestedName = QStringLiteral("Research");
    model.setInboxEntry(renamed);
    // Filing: the item goes into the task, then the entry is removed.
    task.tabGroups.front().items.push_back(entry.item);
    model.setTask(task);
    model.removeInboxEntry(entry.id);
    store.flush();

    QCOMPARE(pathsOf(written), (QStringList{taskPath(uid('c', 1)), inboxPath(uid('f', 1))}));
    QVERIFY(!QFile::exists(path(inboxPath(uid('f', 1)))));
}

void TestStoreWrite::sampleIsReadOnly()
{
    Model model;
    Store store(model);
    QVERIFY(store.open(QStringLiteral(":/sample")).opened);
    QVERIFY(store.isReadOnly());
    QVERIFY(!store.findChild<FileWriter *>());
    QSignalSpy problems(&store, &Store::problemsChanged);

    // Edits change the model only.
    const Group *first = model.groups().front();
    Group group = *first;
    group.name = QStringLiteral("Edited");
    model.setGroup(group);
    QString taskId;
    for (const Group *each : model.groups()) {
        for (const Project *project : model.projectsOfGroup(each->id)) {
            for (const Task *task : model.tasksOfProject(project->id))
                taskId = task->id;
        }
    }
    QVERIFY(!taskId.isEmpty());
    model.removeTask(taskId);
    store.flush();
    QVERIFY(!model.task(taskId));
    QCOMPARE(model.group(group.id)->name, QStringLiteral("Edited"));
    QVERIFY(store.problems().empty());
    QCOMPARE(problems.count(), 0);
    QVERIFY(store.conflicts().empty());
    // Read-only: nothing is refused, since nothing is written at all.
    QVERIFY(store.canChange(taskPath(taskId)));
    QVERIFY(store.canChange(QStringLiteral("workspace.mirantepages")));
    QVERIFY(!store.hasUnsavedChanges());
}

void TestStoreWrite::newerFileIsNeverWrittenOver()
{
    Model model;
    Store store(model);
    open(store);
    QSignalSpy problems(&store, &Store::problemsChanged);

    // Another device with a newer version rewrites the task.
    const QByteArray newer = QStringLiteral(R"({ "schemaVersion": 2, "id": "%1", "projectId": "%2",
        "title": "From the future" })").arg(uid('c', 1), uid('b', 1)).toUtf8();
    writeFile(path(taskPath(uid('c', 1))), newer);
    QTRY_VERIFY_WITH_TIMEOUT(problemFiles(store).contains(taskPath(uid('c', 1))), kTimeout);
    // The model keeps the task as it was.
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Review"));
    QVERIFY(!store.canChange(taskPath(uid('c', 1))));
    QVERIFY(store.canChange(projectPath(uid('b', 1))));

    // A change here is refused, and the problem says so.
    const int before = int(problems.count());
    Task task = *model.task(uid('c', 1));
    task.title = QStringLiteral("Changed here");
    model.setTask(task);
    store.flush();
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), newer);
    QVERIFY(problems.count() > before);
    QVERIFY2(problemOf(store, taskPath(uid('c', 1))).contains(QStringLiteral("not saved")),
             qPrintable(problemOf(store, taskPath(uid('c', 1)))));
    QCOMPARE(store.problems().size(), std::size_t(1));

    // So is a removal.
    model.removeTask(uid('c', 1));
    store.flush();
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), newer);

    // Once the file is readable again, the problem goes.
    writeFile(path(taskPath(uid('c', 1))),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "projectId": "%2", "title": "Back" })")
                  .arg(uid('c', 1), uid('b', 1)).toUtf8());
    QTRY_VERIFY_WITH_TIMEOUT(store.problems().empty(), kTimeout);
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Back"));
    QVERIFY(store.canChange(taskPath(uid('c', 1))));
}

void TestStoreWrite::unreadableFileIsNeverWrittenOver()
{
    const QByteArray broken("{ not json");
    writeFile(path(taskPath(uid('c', 2))), broken);
    writeFile(path(groupPath(uid('a', 2))), QByteArray(R"({ "schemaVersion": 1, "name": "No id" })"));
    Model model;
    Store store(model);
    store.setWriteDelay(0);
    const LoadResult result = store.open(m_dir->path());
    QVERIFY(result.opened);
    QCOMPARE(result.problems.size(), std::size_t(2));
    QVERIFY(!store.canChange(taskPath(uid('c', 2))));
    QVERIFY(!store.canChange(groupPath(uid('a', 2))));
    QVERIFY(store.canChange(taskPath(uid('c', 1))));
    QVERIFY(store.canChange(inboxPath(uid('f', 1))));

    // An entity with the id of a file left out is not written over it.
    model.setTask(makeTask(uid('c', 2), uid('b', 1)));
    model.setGroup(makeGroup(uid('a', 2), QStringLiteral("Mine")));
    store.flush();
    QCOMPARE(readFile(path(taskPath(uid('c', 2)))), broken);
    QCOMPARE(readFile(path(groupPath(uid('a', 2)))), QByteArray(R"({ "schemaVersion": 1, "name": "No id" })"));
    QVERIFY(problemOf(store, taskPath(uid('c', 2))).contains(QStringLiteral("not saved")));
    QCOMPARE(store.problems().size(), std::size_t(2));
}

void TestStoreWrite::workspaceIsNeverDeleted()
{
    Model model;
    Store store(model);
    open(store);
    // A workspace without an id names no file content: nothing is written.
    model.setWorkspace(WorkspaceInfo());
    store.flush();
    QVERIFY(QFile::exists(path(QStringLiteral("workspace.mirantepages"))));
    QCOMPARE(json(QStringLiteral("workspace.mirantepages")).value(QStringLiteral("name")).toString(),
             QStringLiteral("Test"));
}

void TestStoreWrite::failedWriteIsAProblemAndRetried()
{
    Model model;
    Store store(model);
    open(store);
    QSignalSpy problems(&store, &Store::problemsChanged);

    // inbox/ is a file, so the entry cannot be written.
    writeFile(path(QStringLiteral("inbox")), "not a folder");
    model.setInboxEntry(makeEntry(uid('f', 1), uid('e', 1)));
    store.flush();
    QCOMPARE(problemFiles(store), QStringList{inboxPath(uid('f', 1))});
    QVERIFY(problemOf(store, inboxPath(uid('f', 1))).contains(QStringLiteral("could not be saved")));
    QVERIFY(problems.count() > 0);
    QVERIFY(store.hasUnsavedChanges());

    // Fixed: the write is tried again within 5 seconds, and at the next flush.
    QVERIFY(QFile::remove(path(QStringLiteral("inbox"))));
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(path(inboxPath(uid('f', 1)))), kTimeout);
    QVERIFY(store.problems().empty());
    QVERIFY(!store.hasUnsavedChanges());

    QVERIFY(QDir(path(QStringLiteral("inbox"))).removeRecursively());
    writeFile(path(QStringLiteral("inbox")), "not a folder");
    model.setInboxEntry(makeEntry(uid('f', 2), uid('e', 2)));
    store.flush();
    QCOMPARE(problemFiles(store), QStringList{inboxPath(uid('f', 2))});
    QVERIFY(QFile::remove(path(QStringLiteral("inbox"))));
    store.flush();
    QVERIFY(QFile::exists(path(inboxPath(uid('f', 2)))));
    QVERIFY(store.problems().empty());
}

// A move of a tab group from task 1 to task 2 whose new file, task 2's,
// cannot be written: task 1's file must keep the tab group until task 2's
// is written, so the tab group is never in no file.
void TestStoreWrite::failedMoveWriteHoldsBackTheSource()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    // No reload during the test: the folder below replaces a file.
    store.setReloadDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);
    Task from = *model.task(uid('c', 1));
    from.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 1)));
    model.setTask(from);
    model.setTask(makeTask(uid('c', 2), uid('b', 1)));
    store.flush();
    QVERIFY(!store.hasUnsavedChanges());

    // Task 2's path becomes a folder, so writing it fails.
    QVERIFY(QFile::remove(path(taskPath(uid('c', 2)))));
    QVERIFY(QDir().mkpath(path(taskPath(uid('c', 2)))));

    Task to = *model.task(uid('c', 2));
    to.tabGroups.push_back(from.tabGroups.front());
    model.setTask(to);
    from.tabGroups.clear();
    model.setTask(from);
    store.flush();

    QCOMPARE(json(taskPath(uid('c', 1))).value(QStringLiteral("tabGroups")).toArray().size(), 1);
    QCOMPARE(problemFiles(store), QStringList{taskPath(uid('c', 2))});
    QVERIFY(store.hasUnsavedChanges());

    // Fixed: the next flush writes both, the new file first.
    QVERIFY(QDir(path(taskPath(uid('c', 2)))).removeRecursively());
    store.flush();
    QCOMPARE(json(taskPath(uid('c', 2))).value(QStringLiteral("tabGroups")).toArray().size(), 1);
    QCOMPARE(json(taskPath(uid('c', 1))).value(QStringLiteral("tabGroups")).toArray().size(), 0);
    QVERIFY(store.problems().empty());
    QVERIFY(!store.hasUnsavedChanges());
}

// Filing an Inbox entry into a task whose file cannot be written: the
// entry's file must stay until the task's is written.
void TestStoreWrite::failedFilingWriteKeepsTheEntry()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    store.setReloadDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);
    const InboxEntry entry = makeEntry(uid('f', 1), uid('e', 1));
    model.setInboxEntry(entry);
    store.flush();
    QVERIFY(QFile::exists(path(inboxPath(uid('f', 1)))));

    QVERIFY(QFile::remove(path(taskPath(uid('c', 1)))));
    QVERIFY(QDir().mkpath(path(taskPath(uid('c', 1)))));

    Task task = *model.task(uid('c', 1));
    task.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 9)));
    task.tabGroups.front().items.push_back(entry.item);
    model.setTask(task);
    model.removeInboxEntry(entry.id);
    store.flush();

    QVERIFY(QFile::exists(path(inboxPath(uid('f', 1)))));
    QCOMPARE(problemFiles(store), QStringList{taskPath(uid('c', 1))});
    QVERIFY(store.hasUnsavedChanges());

    QVERIFY(QDir(path(taskPath(uid('c', 1)))).removeRecursively());
    store.flush();
    QCOMPARE(json(taskPath(uid('c', 1))).value(QStringLiteral("tabGroups")).toArray().size(), 1);
    QVERIFY(!QFile::exists(path(inboxPath(uid('f', 1)))));
    QVERIFY(!store.hasUnsavedChanges());
}

void TestStoreWrite::fileForAndSerialise()
{
    Model model;
    Store store(model);
    open(store);
    model.setInboxEntry(makeEntry(uid('f', 1), uid('e', 1)));
    model.setFocusGroup(makeFocusGroup(uid('7', 1), {uid('e', 1)}));

    QVERIFY(!store::fileFor(model, taskPath(uid('c', 9))));
    QVERIFY(!store::fileFor(model, focusPath(uid('7', 9))));
    QVERIFY(!store::fileFor(model, QStringLiteral("other/x.json")));
    QVERIFY(!store::fileFor(model, QStringLiteral("tasks/")));
    QVERIFY(!store::fileFor(model, QStringLiteral("workspace (copy).mirantepages")));
    QCOMPARE(store::fileFor(model, taskPath(uid('c', 1)))->value(QStringLiteral("schemaVersion")).toInt(), 1);

    const std::map<QString, QJsonObject> files = store::serialise(model);
    QStringList paths;
    for (const auto &[file, content] : files) {
        paths << file;
        QCOMPARE(content, *store::fileFor(model, file));
    }
    QCOMPARE(paths, (QStringList{focusPath(uid('7', 1)), groupPath(uid('a', 1)), inboxPath(uid('f', 1)),
                                 projectPath(uid('b', 1)), taskPath(uid('c', 1)),
                                 QStringLiteral("workspace.mirantepages")}));
}

// A focus tab group is written to focus/<id>.json, with schemaVersion 1,
// changed and deleted like the other files. Its folder is made for the first.
void TestStoreWrite::focusGroupsWritten()
{
    Model model;
    Store store(model);
    open(store);
    const QString id = uid('7', 1);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("focus"))));

    model.setFocusGroup(makeFocusGroup(id, {uid('e', 1), uid('e', 2)}));
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(path(focusPath(id))), kTimeout);
    store.flush();
    const QJsonObject written = json(focusPath(id));
    QCOMPARE(written.value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(written.value(QStringLiteral("name")).toString(), QStringLiteral("Focus ") + id);
    QCOMPARE(written.value(QStringLiteral("items")).toArray(), (QJsonArray{uid('e', 1), uid('e', 2)}));
    QCOMPARE(readFile(path(focusPath(id))), store::toBytes(*store::fileFor(model, focusPath(id))));

    FocusGroup changed = *model.focusGroup(id);
    changed.items.removeFirst();
    changed.colour = QStringLiteral("blue");
    model.setFocusGroup(changed);
    store.flush();
    QCOMPARE(json(focusPath(id)).value(QStringLiteral("items")).toArray(), QJsonArray{uid('e', 2)});
    QCOMPARE(json(focusPath(id)).value(QStringLiteral("colour")).toString(), QStringLiteral("blue"));

    model.removeFocusGroup(id);
    store.flush();
    QVERIFY(!QFile::exists(path(focusPath(id))));
    QVERIFY(store.problems().empty());
}

// Removing an item drops its id from the focus tab groups in the same
// command, after the item: the task file is written first.
void TestStoreWrite::removingAnItemWritesItsTaskBeforeTheFocusGroup()
{
    Model model;
    Store store(model);
    store.setWriteDelay(60000);
    QVERIFY(store.open(m_dir->path()).opened);
    Task task = *model.task(uid('c', 1));
    task.tabGroups.push_back(makeTabGroup(uid('d', 1), uid('e', 1)));
    model.setTask(task);
    model.setFocusGroup(makeFocusGroup(uid('7', 1), {uid('e', 1)}));
    store.flush();

    auto *writer = store.findChild<FileWriter *>();
    QVERIFY(writer);
    QSignalSpy written(writer, &FileWriter::written);

    // The focus tab group was changed, so its file is pending.
    FocusGroup renamed = *model.focusGroup(uid('7', 1));
    renamed.name = QStringLiteral("Renamed");
    model.setFocusGroup(renamed);
    model.removeItem(uid('e', 1));
    renamed.items.clear();
    model.setFocusGroup(renamed);
    store.flush();

    QCOMPARE(pathsOf(written), (QStringList{taskPath(uid('c', 1)), focusPath(uid('7', 1))}));
    QVERIFY(json(focusPath(uid('7', 1))).value(QStringLiteral("items")).toArray().isEmpty());
}

QTEST_GUILESS_MAIN(TestStoreWrite)
#include "tst_store_write.moc"
