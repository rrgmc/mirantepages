// Adapted from mirante-core tests/core/tst_store_reload.cpp and
// tests/core/tst_store_conflicts.cpp.
//
// Tests that the Store reloads changes made outside the app: adds, changes
// and removals reach the model without being written back; a child that
// arrives before its parent waits for it; a bad file is a problem while the
// model keeps the entity; conflict copies are listed, kept or used; a
// change made elsewhere beats a pending local write; a move made elsewhere
// never leaves a tab group in no task; and focus tab groups reload, after
// the tasks whose items they name, with their conflict copies.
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
const QString kWorkspaceFile = QStringLiteral("workspace.mirantepages");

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

QByteArray workspaceJson(const QString &name)
{
    return QStringLiteral(R"({"schemaVersion":1,"id":"%1","name":"%2","profiles":[{"id":"default","name":"Default"}],"defaultProfile":"default"})")
        .arg(uid('9', 1), name).toUtf8();
}

QByteArray groupJson(const QString &id, const QString &name)
{
    return QStringLiteral(R"({"schemaVersion":1,"id":"%1","name":"%2"})").arg(id, name).toUtf8();
}

QByteArray projectJson(const QString &id, const QString &groupId, const QString &name = QStringLiteral("Backend"))
{
    return QStringLiteral(R"({"schemaVersion":1,"id":"%1","groupId":"%2","name":"%3"})")
        .arg(id, groupId, name).toUtf8();
}

QByteArray taskJson(const QString &id, const QString &projectId, const QString &title)
{
    return QStringLiteral(R"({"schemaVersion":1,"id":"%1","projectId":"%2","title":"%3"})")
        .arg(id, projectId, title).toUtf8();
}

QByteArray entryJson(const QString &id, const QString &itemId)
{
    return QStringLiteral(R"({"schemaVersion":1,"id":"%1","item":{"id":"%2","kind":"web","title":"Page",)"
                          R"("config":{"url":"https:\/\/example.com\/"},"addedAt":"2026-12-01T10:00:00Z"}})")
        .arg(id, itemId).toUtf8();
}

QByteArray focusJson(const QString &id, const QString &name, const QStringList &items)
{
    FocusGroup group;
    group.id = id;
    group.name = name;
    group.items = items;
    QJsonObject json = group.toJson();
    json.insert(QStringLiteral("schemaVersion"), 1);
    return QJsonDocument(json).toJson();
}

// A task file holding one tab group with one item for each id in tabGroupIds.
QByteArray taskWithTabGroups(const QString &id, const QString &projectId, const QStringList &tabGroupIds)
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = QStringLiteral("Task");
    for (const QString &tabGroupId : tabGroupIds) {
        TabGroup tabGroup;
        tabGroup.id = tabGroupId;
        tabGroup.name = QStringLiteral("Tab group");
        Item item;
        // The item's id follows its tab group's, so it moves with it.
        item.id = QLatin1Char('e') + tabGroupId.mid(1);
        item.kind = QStringLiteral("web");
        item.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://example.com/")}};
        item.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
        tabGroup.items.push_back(item);
        task.tabGroups.push_back(tabGroup);
    }
    QJsonObject json = task.toJson();
    json.insert(QStringLiteral("schemaVersion"), 1);
    return QJsonDocument(json).toJson();
}

QString problemOf(const Store &store, const QString &file)
{
    for (const LoadProblem &problem : store.problems()) {
        if (problem.file == file)
            return problem.message;
    }
    return {};
}

QStringList problemFiles(const Store &store)
{
    QStringList files;
    for (const LoadProblem &problem : store.problems())
        files << problem.file;
    return files;
}

QStringList copiesOf(const Store &store)
{
    QStringList copies;
    for (const Store::Conflict &conflict : store.conflicts())
        copies << conflict.copy;
    return copies;
}

} // namespace

class TestStoreReload : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void externalAddChangeAndRemove();
    void workspaceReloads();
    void equalContentChangesNothing();
    void taskBeforeItsProjectWaits();
    void removedGroupLeavesOrphans();
    void badFileIsAProblem();
    void conflictCopiesListed();
    void keepCurrent();
    void useCopy();
    void unusableCopyStays();
    void changeElsewhereBeatsPendingWrite();
    void removalElsewhereBeatsPendingWrite();
    void moveElsewhereKeepsTabGroupInATask();
    void focusGroupReloads();
    void focusConflictCopies();
    void reloadedItemsKeepTheirChangedTimes();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<Model> m_model;
    std::unique_ptr<Store> m_store;
    QSignalSpy *m_written = nullptr;

    QString path(const QString &relPath) const { return m_dir->filePath(relPath); }
    void open();
};

void TestStoreReload::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    writeFile(path(kWorkspaceFile), workspaceJson(QStringLiteral("Test")));
    writeFile(path(groupPath(uid('a', 1))), groupJson(uid('a', 1), QStringLiteral("Work")));
    writeFile(path(projectPath(uid('b', 1))), projectJson(uid('b', 1), uid('a', 1)));
    writeFile(path(taskPath(uid('c', 1))), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Review")));
}

void TestStoreReload::cleanup()
{
    delete m_written;
    m_written = nullptr;
    m_store.reset();
    m_model.reset();
    m_dir.reset();
}

void TestStoreReload::open()
{
    m_model = std::make_unique<Model>();
    m_store = std::make_unique<Store>(*m_model);
    m_store->setWriteDelay(0);
    m_store->setReloadDelay(50);
    QVERIFY(m_store->open(m_dir->path()).opened);
    auto *writer = m_store->findChild<FileWriter *>();
    QVERIFY(writer);
    m_written = new QSignalSpy(writer, &FileWriter::written);
}

void TestStoreReload::externalAddChangeAndRemove()
{
    open();
    Model &model = *m_model;

    // Added: a group with a project and a task, and an Inbox entry in a new
    // inbox/ folder.
    writeFile(path(groupPath(uid('a', 2))), groupJson(uid('a', 2), QStringLiteral("Home")));
    writeFile(path(projectPath(uid('b', 2))), projectJson(uid('b', 2), uid('a', 2)));
    writeFile(path(taskPath(uid('c', 2))), taskJson(uid('c', 2), uid('b', 2), QStringLiteral("Garden")));
    writeFile(path(inboxPath(uid('f', 1))), entryJson(uid('f', 1), uid('e', 1)));
    QTRY_VERIFY_WITH_TIMEOUT(model.task(uid('c', 2)) && model.inboxEntry(uid('f', 1)), kTimeout);
    QCOMPARE(model.group(uid('a', 2))->name, QStringLiteral("Home"));
    QCOMPARE(model.project(uid('b', 2))->groupId, uid('a', 2));
    QCOMPARE(model.task(uid('c', 2))->title, QStringLiteral("Garden"));

    // Changed.
    writeFile(path(taskPath(uid('c', 1))), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Review again")));
    QTRY_COMPARE_WITH_TIMEOUT(model.task(uid('c', 1))->title, QStringLiteral("Review again"), kTimeout);

    // Removed.
    QVERIFY(QFile::remove(path(taskPath(uid('c', 2)))));
    QVERIFY(QFile::remove(path(inboxPath(uid('f', 1)))));
    QTRY_VERIFY_WITH_TIMEOUT(!model.task(uid('c', 2)) && !model.inboxEntry(uid('f', 1)), kTimeout);
    QVERIFY(model.project(uid('b', 2)));

    // Nothing was written back: every file is as written outside.
    QTest::qWait(200);
    m_store->flush();
    QCOMPARE(m_written->count(), 0);
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))),
             taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Review again")));
    QVERIFY(!QFile::exists(path(taskPath(uid('c', 2)))));
    QVERIFY(m_store->problems().empty());

    // A local change after a reload is written as usual.
    Task task = *model.task(uid('c', 1));
    task.title = QStringLiteral("Mine");
    model.setTask(task);
    m_store->flush();
    QCOMPARE(m_written->count(), 1);
    QCOMPARE(QJsonDocument::fromJson(readFile(path(taskPath(uid('c', 1))))).object().value(QStringLiteral("title")),
             QJsonValue(QStringLiteral("Mine")));
}

void TestStoreReload::workspaceReloads()
{
    open();
    QSignalSpy changed(m_model.get(), &Model::workspaceChanged);
    writeFile(path(kWorkspaceFile), workspaceJson(QStringLiteral("Renamed")));
    QTRY_COMPARE_WITH_TIMEOUT(m_model->workspace().name, QStringLiteral("Renamed"), kTimeout);
    QCOMPARE(changed.count(), 1);

    // Removed: a problem, and the model keeps it.
    QVERIFY(QFile::remove(path(kWorkspaceFile)));
    QTRY_VERIFY_WITH_TIMEOUT(problemFiles(*m_store).contains(kWorkspaceFile), kTimeout);
    QCOMPARE(m_model->workspace().name, QStringLiteral("Renamed"));
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::equalContentChangesNothing()
{
    open();
    QSignalSpy changed(m_model.get(), &Model::taskChanged);
    // The same task, written differently.
    writeFile(path(taskPath(uid('c', 1))),
              QStringLiteral(R"({ "title": "Review", "projectId": "%2", "id": "%1", "schemaVersion": 1 })")
                  .arg(uid('c', 1), uid('b', 1)).toUtf8());
    // A second file marks that the scan happened.
    writeFile(path(groupPath(uid('a', 2))), groupJson(uid('a', 2), QStringLiteral("Marker")));
    QTRY_VERIFY_WITH_TIMEOUT(m_model->group(uid('a', 2)), kTimeout);
    QCOMPARE(changed.count(), 0);
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::taskBeforeItsProjectWaits()
{
    open();
    Model &model = *m_model;

    // The task arrives first.
    writeFile(path(taskPath(uid('c', 2))), taskJson(uid('c', 2), uid('b', 2), QStringLiteral("Early")));
    QTRY_VERIFY_WITH_TIMEOUT(problemFiles(*m_store).contains(taskPath(uid('c', 2))), kTimeout);
    QVERIFY(!model.task(uid('c', 2)));
    QVERIFY(problemOf(*m_store, taskPath(uid('c', 2))).contains(uid('b', 2)));

    // An unrelated reload does not bring it in.
    writeFile(path(groupPath(uid('a', 2))), groupJson(uid('a', 2), QStringLiteral("Other")));
    QTRY_VERIFY_WITH_TIMEOUT(model.group(uid('a', 2)), kTimeout);
    QVERIFY(!model.task(uid('c', 2)));

    // Its project arrives: the task follows.
    writeFile(path(projectPath(uid('b', 2))), projectJson(uid('b', 2), uid('a', 2)));
    QTRY_VERIFY_WITH_TIMEOUT(model.task(uid('c', 2)), kTimeout);
    QCOMPARE(model.task(uid('c', 2))->title, QStringLiteral("Early"));
    QVERIFY(m_store->problems().empty());
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::removedGroupLeavesOrphans()
{
    // A task that waits at loading for a project that is not there yet.
    writeFile(path(taskPath(uid('c', 3))), taskJson(uid('c', 3), uid('b', 3), QStringLiteral("Waiting")));
    open();
    Model &model = *m_model;
    QVERIFY(problemFiles(*m_store).contains(taskPath(uid('c', 3))));
    writeFile(path(projectPath(uid('b', 3))), projectJson(uid('b', 3), uid('a', 1), QStringLiteral("Late")));
    QTRY_VERIFY_WITH_TIMEOUT(model.task(uid('c', 3)), kTimeout);
    QVERIFY(m_store->problems().empty());

    // The group's file goes, but its children's files stay: the model drops
    // them, and their files are problems.
    QVERIFY(QFile::remove(path(groupPath(uid('a', 1)))));
    QTRY_VERIFY_WITH_TIMEOUT(!model.group(uid('a', 1)), kTimeout);
    QVERIFY(!model.project(uid('b', 1)));
    QVERIFY(!model.task(uid('c', 1)));
    QCOMPARE(problemFiles(*m_store), (QStringList{projectPath(uid('b', 1)), projectPath(uid('b', 3)),
                                                  taskPath(uid('c', 1)), taskPath(uid('c', 3))}));
    // Nothing is deleted.
    QVERIFY(QFile::exists(path(projectPath(uid('b', 1)))));
    QVERIFY(QFile::exists(path(taskPath(uid('c', 1)))));

    // The group comes back, and its children with it.
    writeFile(path(groupPath(uid('a', 1))), groupJson(uid('a', 1), QStringLiteral("Work")));
    QTRY_VERIFY_WITH_TIMEOUT(model.task(uid('c', 1)) && model.task(uid('c', 3)), kTimeout);
    QVERIFY(m_store->problems().empty());
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::badFileIsAProblem()
{
    open();
    Model &model = *m_model;
    QSignalSpy problems(m_store.get(), &Store::problemsChanged);

    writeFile(path(taskPath(uid('c', 1))), "{ broken");
    QTRY_VERIFY_WITH_TIMEOUT(problemFiles(*m_store).contains(taskPath(uid('c', 1))), kTimeout);
    QVERIFY(problems.count() > 0);
    QVERIFY(problemOf(*m_store, taskPath(uid('c', 1))).contains(QStringLiteral("JSON")));
    // The model keeps the task as it was, and refuses changes to it.
    QVERIFY(model.task(uid('c', 1)));
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Review"));
    QVERIFY(!m_store->canChange(taskPath(uid('c', 1))));
    QVERIFY(m_store->canChange(projectPath(uid('b', 1))));

    // A file whose id does not match its name is a problem too.
    writeFile(path(groupPath(uid('a', 1))), groupJson(uid('a', 9), QStringLiteral("Wrong")));
    QTRY_VERIFY_WITH_TIMEOUT(problemFiles(*m_store).contains(groupPath(uid('a', 1))), kTimeout);
    QCOMPARE(model.group(uid('a', 1))->name, QStringLiteral("Work"));
    QVERIFY(!model.group(uid('a', 9)));

    // Fixed files clear their problems.
    writeFile(path(taskPath(uid('c', 1))), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Fixed")));
    writeFile(path(groupPath(uid('a', 1))), groupJson(uid('a', 1), QStringLiteral("Work")));
    QTRY_VERIFY_WITH_TIMEOUT(m_store->problems().empty(), kTimeout);
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Fixed"));
    QVERIFY(m_store->canChange(taskPath(uid('c', 1))));
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::conflictCopiesListed()
{
    const QString copy = QStringLiteral("tasks/%1 (conflicted copy).json").arg(uid('c', 1));
    writeFile(path(copy), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Theirs")));
    open();
    QCOMPARE(m_store->lastResult().conflictCopies, QStringList{copy});
    QCOMPARE(m_store->conflicts().size(), std::size_t(1));
    QCOMPARE(m_store->conflicts().front().file, taskPath(uid('c', 1)));
    QCOMPARE(m_store->conflicts().front().copy, copy);
    // A copy is not read into the model.
    QCOMPARE(m_model->task(uid('c', 1))->title, QStringLiteral("Review"));

    // Copies that appear later, of the workspace file too.
    QSignalSpy conflicts(m_store.get(), &Store::conflictsChanged);
    const QString workspaceCopy = QStringLiteral("workspace (conflicted copy).mirantepages");
    const QString groupCopy = QStringLiteral("groups/%1.sync-conflict-20261201-101500-ABCDEFG.json").arg(uid('a', 1));
    writeFile(path(workspaceCopy), workspaceJson(QStringLiteral("Theirs")));
    writeFile(path(groupCopy), groupJson(uid('a', 1), QStringLiteral("Theirs")));
    QTRY_COMPARE_WITH_TIMEOUT(m_store->conflicts().size(), std::size_t(3), kTimeout);
    QVERIFY(conflicts.count() > 0);
    QCOMPARE(copiesOf(*m_store), (QStringList{groupCopy, copy, workspaceCopy}));
    for (const Store::Conflict &conflict : m_store->conflicts()) {
        if (conflict.copy == workspaceCopy)
            QCOMPARE(conflict.file, kWorkspaceFile);
        if (conflict.copy == groupCopy)
            QCOMPARE(conflict.file, groupPath(uid('a', 1)));
    }
    QCOMPARE(m_model->workspace().name, QStringLiteral("Test"));
    QVERIFY(m_store->problems().empty());

    // A copy removed outside goes from the list.
    QVERIFY(QFile::remove(path(groupCopy)));
    QTRY_COMPARE_WITH_TIMEOUT(m_store->conflicts().size(), std::size_t(2), kTimeout);

    // Closing empties it.
    m_store->close();
    QVERIFY(m_store->conflicts().empty());
}

void TestStoreReload::keepCurrent()
{
    const QString copy = QStringLiteral("tasks/%1 (conflicted copy).json").arg(uid('c', 1));
    writeFile(path(copy), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Theirs")));
    open();
    QSignalSpy conflicts(m_store.get(), &Store::conflictsChanged);

    m_store->keepCurrent(m_store->conflicts().front());
    QVERIFY(!QFile::exists(path(copy)));
    QVERIFY(m_store->conflicts().empty());
    QCOMPARE(conflicts.count(), 1);
    QCOMPARE(m_model->task(uid('c', 1))->title, QStringLiteral("Review"));
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Review")));

    // The watcher's later scan does not bring it back or repeat the signal.
    QTest::qWait(300);
    QVERIFY(m_store->conflicts().empty());
    QCOMPARE(conflicts.count(), 1);
    QVERIFY(m_store->problems().empty());
}

void TestStoreReload::useCopy()
{
    const QString copy = QStringLiteral("tasks/%1 (conflicted copy).json").arg(uid('c', 1));
    const QByteArray theirs = taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Theirs"));
    writeFile(path(copy), theirs);
    const QString workspaceCopy = QStringLiteral("workspace (conflicted copy).mirantepages");
    writeFile(path(workspaceCopy), workspaceJson(QStringLiteral("Their workspace")));
    open();
    QCOMPARE(m_store->conflicts().size(), std::size_t(2));
    QSignalSpy conflicts(m_store.get(), &Store::conflictsChanged);

    // A local change is pending: the copy wins over it.
    Task task = *m_model->task(uid('c', 1));
    task.title = QStringLiteral("Mine");
    m_store->setWriteDelay(60000);
    m_model->setTask(task);

    Store::Conflict conflict = m_store->conflicts().front();
    QCOMPARE(conflict.copy, copy);
    m_store->useCopy(conflict);
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), theirs);
    QVERIFY(!QFile::exists(path(copy)));
    QCOMPARE(m_model->task(uid('c', 1))->title, QStringLiteral("Theirs"));
    QCOMPARE(copiesOf(*m_store), QStringList{workspaceCopy});
    QCOMPARE(conflicts.count(), 1);

    // The workspace file too.
    m_store->useCopy(m_store->conflicts().front());
    QCOMPARE(m_model->workspace().name, QStringLiteral("Their workspace"));
    QCOMPARE(readFile(path(kWorkspaceFile)), workspaceJson(QStringLiteral("Their workspace")));
    QVERIFY(m_store->conflicts().empty());

    // The watcher does not report the copy's content as a change made outside.
    QSignalSpy taskChanged(m_model.get(), &Model::taskChanged);
    QTest::qWait(300);
    QCOMPARE(taskChanged.count(), 0);
    QVERIFY(m_store->problems().empty());
}

void TestStoreReload::unusableCopyStays()
{
    const QString broken = QStringLiteral("tasks/%1 (conflicted copy).json").arg(uid('c', 1));
    const QString wrongId = QStringLiteral("groups/%1 (conflicted copy).json").arg(uid('a', 1));
    const QString newer = QStringLiteral("projects/%1 (conflicted copy).json").arg(uid('b', 1));
    writeFile(path(broken), "{ broken");
    writeFile(path(wrongId), groupJson(uid('a', 7), QStringLiteral("Other")));
    writeFile(path(newer), QStringLiteral(R"({"schemaVersion":2,"id":"%1","groupId":"%2","name":"Future"})")
                               .arg(uid('b', 1), uid('a', 1)).toUtf8());
    open();
    QCOMPARE(m_store->conflicts().size(), std::size_t(3));

    for (const Store::Conflict &conflict : m_store->conflicts())
        m_store->useCopy(conflict);
    // Each copy stays, with a problem, and the files and model are unchanged.
    QCOMPARE(m_store->conflicts().size(), std::size_t(3));
    QCOMPARE(problemFiles(*m_store), (QStringList{wrongId, newer, broken}));
    for (const QString &copy : {broken, wrongId, newer})
        QVERIFY2(QFile::exists(path(copy)), qPrintable(copy));
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Review")));
    QCOMPARE(m_model->group(uid('a', 1))->name, QStringLiteral("Work"));
    QCOMPARE(m_model->project(uid('b', 1))->name, QStringLiteral("Backend"));
    QCOMPARE(m_written->count(), 0);

    // Keeping the current file removes the copy and its problem.
    for (const Store::Conflict &conflict : m_store->conflicts())
        m_store->keepCurrent(conflict);
    QVERIFY(m_store->conflicts().empty());
    QVERIFY(m_store->problems().empty());
}

// A local edit waits for the write delay; meanwhile another instance writes
// the same file. The other change wins: the local write is dropped, so the
// disk and the model both hold the other version.
void TestStoreReload::changeElsewhereBeatsPendingWrite()
{
    open();
    Model &model = *m_model;
    m_store->setWriteDelay(2000);

    Task task = *model.task(uid('c', 1));
    task.title = QStringLiteral("Mine");
    model.setTask(task);
    QTest::qWait(100);
    const QByteArray theirs = taskJson(uid('c', 1), uid('b', 1), QStringLiteral("Theirs"));
    writeFile(path(taskPath(uid('c', 1))), theirs);
    QTRY_COMPARE_WITH_TIMEOUT(model.task(uid('c', 1))->title, QStringLiteral("Theirs"), kTimeout);

    // Past the write delay, nothing was written.
    QTest::qWait(2500);
    QCOMPARE(m_written->count(), 0);
    QCOMPARE(readFile(path(taskPath(uid('c', 1)))), theirs);
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Theirs"));
    QVERIFY(!m_store->hasUnsavedChanges());
}

// The same for a removal: the file removed elsewhere is not written again.
void TestStoreReload::removalElsewhereBeatsPendingWrite()
{
    open();
    Model &model = *m_model;
    m_store->setWriteDelay(2000);

    Task task = *model.task(uid('c', 1));
    task.title = QStringLiteral("Mine");
    model.setTask(task);
    QTest::qWait(100);
    QVERIFY(QFile::remove(path(taskPath(uid('c', 1)))));
    QTRY_VERIFY_WITH_TIMEOUT(!model.task(uid('c', 1)), kTimeout);

    QTest::qWait(2500);
    QCOMPARE(m_written->count(), 0);
    QVERIFY(!QFile::exists(path(taskPath(uid('c', 1)))));
    QVERIFY(!model.task(uid('c', 1)));
}

// A tab group moved elsewhere from one task to another: both task files
// arrive in one scan. The task that gains the tab group is applied before
// the one that drops it, so the model never holds it in no task. The source
// task's id sorts first, so the order of the paths alone would apply it
// first.
void TestStoreReload::moveElsewhereKeepsTabGroupInATask()
{
    const QString from = uid('c', 1);
    const QString to = uid('c', 2);
    const QString tabGroup = uid('d', 1);
    writeFile(path(taskPath(from)), taskWithTabGroups(from, uid('b', 1), {tabGroup}));
    writeFile(path(taskPath(to)), taskWithTabGroups(to, uid('b', 1), {}));
    open();
    Model &model = *m_model;
    // A long quiet time, so both files are read in one scan.
    m_store->setReloadDelay(300);
    QVERIFY(model.taskOfTabGroup(tabGroup));
    const QString item = QLatin1Char('e') + tabGroup.mid(1);
    QVERIFY(model.item(item));

    QStringList outside;
    connect(&model, &Model::taskChanged, this, [&] {
        if (!model.taskOfTabGroup(tabGroup))
            outside << QStringLiteral("tab group");
        if (!model.tabGroupOfItem(item))
            outside << QStringLiteral("item");
    });

    writeFile(path(taskPath(to)), taskWithTabGroups(to, uid('b', 1), {tabGroup}));
    writeFile(path(taskPath(from)), taskWithTabGroups(from, uid('b', 1), {}));
    QTRY_VERIFY_WITH_TIMEOUT(model.task(from)->tabGroups.empty() && model.task(to)->tabGroups.size() == 1,
                             kTimeout);
    QCOMPARE(outside, QStringList());
    QCOMPARE(model.taskOfTabGroup(tabGroup)->id, to);
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::focusGroupReloads()
{
    open();
    Model &model = *m_model;
    QSignalSpy added(&model, &Model::focusGroupAdded);

    // Added, with the task whose item it names, which may arrive in the
    // same scan or later.
    writeFile(path(focusPath(uid('7', 1))), focusJson(uid('7', 1), QStringLiteral("Release"), {uid('e', 1)}));
    writeFile(path(taskPath(uid('c', 1))), taskWithTabGroups(uid('c', 1), uid('b', 1), {uid('d', 1)}));
    QTRY_COMPARE_WITH_TIMEOUT(model.focusItems(uid('7', 1)).size(), std::size_t(1), kTimeout);
    QCOMPARE(added.count(), 1);
    QCOMPARE(model.focusGroup(uid('7', 1))->name, QStringLiteral("Release"));

    // Changed.
    writeFile(path(focusPath(uid('7', 1))), focusJson(uid('7', 1), QStringLiteral("Release week"), {}));
    QTRY_COMPARE_WITH_TIMEOUT(model.focusGroup(uid('7', 1))->name, QStringLiteral("Release week"), kTimeout);
    QCOMPARE(model.focusGroupOfItem(uid('e', 1)), nullptr);

    // Removed.
    QVERIFY(QFile::remove(path(focusPath(uid('7', 1)))));
    QTRY_COMPARE_WITH_TIMEOUT(model.focusGroup(uid('7', 1)), nullptr, kTimeout);

    // A bad file is a problem; the model keeps what it had.
    writeFile(path(focusPath(uid('7', 2))), focusJson(uid('7', 2), QStringLiteral("Mine"), {}));
    QTRY_VERIFY_WITH_TIMEOUT(model.focusGroup(uid('7', 2)), kTimeout);
    writeFile(path(focusPath(uid('7', 2))), QByteArrayLiteral("{ \"schemaVersion\": 1, \"name\": \"x\" }"));
    QTRY_VERIFY_WITH_TIMEOUT(!problemOf(*m_store, focusPath(uid('7', 2))).isEmpty(), kTimeout);
    QCOMPARE(model.focusGroup(uid('7', 2))->name, QStringLiteral("Mine"));
    QVERIFY(!m_store->canChange(focusPath(uid('7', 2))));

    // Nothing was written back.
    m_store->flush();
    QCOMPARE(m_written->count(), 0);
}

void TestStoreReload::focusConflictCopies()
{
    writeFile(path(focusPath(uid('7', 1))), focusJson(uid('7', 1), QStringLiteral("Mine"), {}));
    const QString copy = QStringLiteral("focus/%1 (conflicted copy).json").arg(uid('7', 1));
    const QByteArray theirs = focusJson(uid('7', 1), QStringLiteral("Theirs"), {uid('e', 1)});
    writeFile(path(copy), theirs);
    open();
    QCOMPARE(copiesOf(*m_store), QStringList{copy});
    QCOMPARE(m_store->conflicts().front().file, focusPath(uid('7', 1)));
    QCOMPARE(m_model->focusGroup(uid('7', 1))->name, QStringLiteral("Mine"));

    // One that appears later.
    const QString later = QStringLiteral("focus/%1 (conflicted copy 2).json").arg(uid('7', 1));
    writeFile(path(later), theirs);
    QTRY_COMPARE_WITH_TIMEOUT(m_store->conflicts().size(), std::size_t(2), kTimeout);

    m_store->useCopy(m_store->conflicts().front());
    QCOMPARE(m_model->focusGroup(uid('7', 1))->name, QStringLiteral("Theirs"));
    QCOMPARE(m_model->focusGroup(uid('7', 1))->items, QStringList{uid('e', 1)});
    QCOMPARE(readFile(path(focusPath(uid('7', 1)))), theirs);
    QCOMPARE(m_store->conflicts().size(), std::size_t(1));
    QVERIFY(m_store->problems().empty());
}

// An item changed on another computer keeps the changedAt of its file, or
// none, and nothing is written back (docs/data-model.md#item).
void TestStoreReload::reloadedItemsKeepTheirChangedTimes()
{
    writeFile(path(taskPath(uid('c', 1))), taskWithTabGroups(uid('c', 1), uid('b', 1), {uid('d', 1)}));
    open();
    Model &model = *m_model;
    const QString itemId = QLatin1Char('e') + uid('d', 1).mid(1);
    QVERIFY(model.item(itemId));
    QVERIFY(model.stampsChanges());

    QJsonObject json = QJsonDocument::fromJson(taskWithTabGroups(uid('c', 1), uid('b', 1), {uid('d', 1)})).object();
    QJsonArray tabGroups = json.value(QStringLiteral("tabGroups")).toArray();
    QJsonObject tabGroup = tabGroups.at(0).toObject();
    QJsonArray items = tabGroup.value(QStringLiteral("items")).toArray();
    QJsonObject item = items.at(0).toObject();
    item.insert(QStringLiteral("title"), QStringLiteral("Renamed elsewhere"));
    items.replace(0, item);
    tabGroup.insert(QStringLiteral("items"), items);
    tabGroups.replace(0, tabGroup);
    json.insert(QStringLiteral("tabGroups"), tabGroups);
    writeFile(path(taskPath(uid('c', 1))), QJsonDocument(json).toJson());

    QTRY_COMPARE_WITH_TIMEOUT(model.item(itemId)->title, QStringLiteral("Renamed elsewhere"), kTimeout);
    QVERIFY(model.item(itemId)->changedAt.isEmpty());
    QVERIFY(model.stampsChanges());
    QTest::qWait(200);
    QCOMPARE(m_written->count(), 0);
}

QTEST_GUILESS_MAIN(TestStoreReload)
#include "tst_store_reload.moc"
