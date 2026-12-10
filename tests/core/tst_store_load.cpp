// Adapted from mirante-core tests/core/tst_store_load.cpp.
//
// Tests loading a workspace folder: the sample, from the source tree and as
// :/sample; each case of tests/data/problems; conflict copies; the folders
// that open() refuses; an empty folder; Store's open() and close(); and the
// focus/ folder.
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cstddef>
#include <set>

using namespace mirantepages;

namespace {

const QString kSample = QStringLiteral(MP_SAMPLE_DIR);

QString dataDir(const QString &name)
{
    return QStringLiteral(MP_TEST_DATA_DIR) + QLatin1Char('/') + name;
}

QString uid(char prefix, int n)
{
    return QLatin1Char(prefix) + QStringLiteral("0000000-0000-4000-8000-%1").arg(n, 12, 10, QLatin1Char('0'));
}

void writeFile(const QString &dir, const QString &path, const QByteArray &content)
{
    QVERIFY(QDir(dir).mkpath(QFileInfo(path).path()));
    QFile file(dir + QLatin1Char('/') + path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(content), qint64(content.size()));
}

QStringList filesOf(const std::vector<LoadProblem> &problems)
{
    QStringList files;
    for (const LoadProblem &problem : problems)
        files << problem.file;
    return files;
}

QString messageOf(const std::vector<LoadProblem> &problems, const QString &file)
{
    for (const LoadProblem &problem : problems) {
        if (problem.file == file)
            return problem.message;
    }
    return {};
}

void printProblems(const LoadResult &result)
{
    for (const LoadProblem &problem : result.problems)
        qWarning().noquote() << problem.file << problem.message;
}

struct Counts {
    std::size_t groups = 0;
    std::size_t projects = 0;
    std::size_t tasks = 0;
    std::size_t tabGroups = 0;
    std::size_t items = 0;
    std::size_t inbox = 0;
};

Counts countsOf(const Model &model)
{
    Counts counts;
    for (const Group *group : model.groups()) {
        ++counts.groups;
        for (const Project *project : model.projectsOfGroup(group->id)) {
            ++counts.projects;
            for (const Task *task : model.tasksOfProject(project->id)) {
                ++counts.tasks;
                for (const TabGroup &tabGroup : task->tabGroups) {
                    ++counts.tabGroups;
                    counts.items += tabGroup.items.size();
                }
            }
        }
    }
    counts.inbox = model.inboxEntries().size();
    return counts;
}

void checkSampleCounts(const Model &model)
{
    const Counts counts = countsOf(model);
    QCOMPARE(counts.groups, std::size_t(2));
    QCOMPARE(counts.projects, std::size_t(4));
    QCOMPARE(counts.tasks, std::size_t(6));
    QCOMPARE(counts.tabGroups, std::size_t(9));
    QCOMPARE(counts.items, std::size_t(13));
    QCOMPARE(counts.inbox, std::size_t(2));
}

} // namespace

class TestStoreLoad : public QObject
{
    Q_OBJECT

private slots:
    void sampleLoads();
    void sampleDetails();
    void sampleFromResources();
    void problems();
    void problemsAreSorted();
    void conflictCopiesAreListedAndNotRead();
    void filesThatCannotBeUsed();
    void emptyFolder();
    void workspaceChecks();
    void openAndClose();
    void openSampleFromResources();
    void newerIsRefused();
    void notAWorkspaceIsRefused();
    void focusFolder();
    void newerFocusFileIsRefused();
};

void TestStoreLoad::sampleLoads()
{
    Model model;
    QSignalSpy spy(&model, &Model::modelReset);
    const LoadResult result = store::load(kSample, model);

    printProblems(result);
    QVERIFY(result.opened);
    QVERIFY(result.error.isEmpty());
    QVERIFY(result.problems.empty());
    QVERIFY(result.conflictCopies.isEmpty());
    QCOMPARE(spy.count(), 1);
    checkSampleCounts(model);
}

void TestStoreLoad::sampleDetails()
{
    Model model;
    QVERIFY(store::load(kSample, model).problems.empty());

    // The workspace and its profiles.
    const QString workProfile = QStringLiteral("10000000-0000-4000-8000-000000000001");
    QCOMPARE(model.workspace().id, QStringLiteral("90000000-0000-4000-8000-000000000001"));
    QCOMPARE(model.workspace().name, QStringLiteral("Sample workspace"));
    QCOMPARE(model.workspace().defaultProfile, QStringLiteral("default"));
    QCOMPARE(model.profiles().size(), std::size_t(2));
    QCOMPARE(model.profiles()[0].id, QStringLiteral("default"));
    QCOMPARE(model.profiles()[0].name, QStringLiteral("Default"));
    QCOMPARE(model.profiles()[1].id, workProfile);
    QCOMPARE(model.profiles()[1].name, QStringLiteral("Work"));
    QVERIFY(!model.workspace().extra.contains(QStringLiteral("schemaVersion")));

    // Groups: an unknown field, a profile, a colour.
    const Group *work = model.group(uid('a', 1));
    QVERIFY(work);
    QCOMPARE(work->name, QStringLiteral("Work"));
    QCOMPARE(work->order, 0);
    QCOMPARE(work->profile, workProfile);
    QVERIFY(work->colour.isEmpty());
    QCOMPARE(work->extra.value(QStringLiteral("futureField")).toObject().value(QStringLiteral("tags")).toArray(),
             QJsonArray{QStringLiteral("office")});
    QVERIFY(!work->extra.contains(QStringLiteral("schemaVersion")));
    const Group *personal = model.group(uid('a', 2));
    QVERIFY(personal);
    QCOMPARE(personal->name, QStringLiteral("Personal"));
    QCOMPARE(personal->order, 1);
    QCOMPARE(personal->colour, QStringLiteral("#22c55e"));

    // Projects, one of them in the trash.
    QCOMPARE(model.project(uid('b', 1))->name, QStringLiteral("Backend"));
    QCOMPARE(model.project(uid('b', 2))->name, QStringLiteral("Website"));
    QCOMPARE(model.project(uid('b', 2))->groupId, uid('a', 1));
    QCOMPARE(model.project(uid('b', 3))->groupId, uid('a', 2));
    QVERIFY(!model.project(uid('b', 3))->isTrashed());
    QCOMPARE(model.project(uid('b', 4))->name, QStringLiteral("Old trip"));
    QVERIFY(model.project(uid('b', 4))->isTrashed());

    // Tasks: the three states and both kinds of trash.
    QCOMPARE(model.task(uid('c', 1))->title, QStringLiteral("Release 2.4"));
    QCOMPARE(model.task(uid('c', 1))->state, TaskState::Active);
    QCOMPARE(model.task(uid('c', 2))->state, TaskState::Done);
    QCOMPARE(model.task(uid('c', 3))->state, TaskState::Archived);
    QVERIFY(model.task(uid('c', 5))->isTrashed());
    QVERIFY(model.taskInTrash(uid('c', 5)));
    QVERIFY(!model.task(uid('c', 6))->isTrashed());
    QVERIFY(model.taskInTrash(uid('c', 6)));
    QVERIFY(!model.taskInTrash(uid('c', 1)));
    QCOMPARE(model.tasksOfProject(uid('b', 1)).size(), std::size_t(3));

    // The tab groups of Release 2.4 and their items.
    const TabGroup *review = model.tabGroup(uid('d', 1));
    QVERIFY(review);
    QCOMPARE(review->name, QStringLiteral("Review MR 13500"));
    QCOMPARE(review->colour, QStringLiteral("blue"));
    QCOMPARE(review->items.size(), std::size_t(3));
    QCOMPARE(model.taskOfTabGroup(uid('d', 1))->id, uid('c', 1));
    QVERIFY(review->items[0].titleFromPage);
    QCOMPARE(review->items[0].config.value(QStringLiteral("url")).toString(),
             QStringLiteral("https://gitlab.com/example/backend/-/merge_requests/13500"));
    QCOMPARE(review->items[1].profile, QStringLiteral("default"));
    QCOMPARE(review->items[2].source, QStringLiteral("extension"));
    const TabGroup *notes = model.tabGroup(uid('d', 2));
    QVERIFY(notes);
    QCOMPARE(notes->name, QStringLiteral("Release notes"));
    QCOMPARE(notes->colour, QStringLiteral("green"));
    QCOMPARE(notes->items.size(), std::size_t(2));
    QCOMPARE(notes->items[0].kind, QStringLiteral("markdown"));
    QVERIFY(notes->items[0].config.value(QStringLiteral("text")).toString().startsWith(
        QStringLiteral("# Release notes\n")));
    QCOMPARE(notes->items[1].kind, QStringLiteral("web"));

    // Redesign: a tab group with its own profile, an unknown kind and an
    // unknown field.
    QCOMPARE(model.tabGroup(uid('d', 5))->profile, QStringLiteral("default"));
    const Item *pdf = model.item(uid('e', 9));
    QVERIFY(pdf);
    QCOMPARE(pdf->kind, QStringLiteral("pdf"));
    QCOMPARE(model.tabGroupOfItem(uid('e', 9))->id, uid('d', 6));
    QCOMPARE(model.item(uid('e', 10))->extra.value(QStringLiteral("priority")).toInt(), 2);

    // Every Chrome colour once, and every item with addedAt.
    std::multiset<QString> colours;
    for (int n = 1; n <= 9; ++n) {
        const TabGroup *tabGroup = model.tabGroup(uid('d', n));
        QVERIFY2(tabGroup, qPrintable(uid('d', n)));
        colours.insert(tabGroup->colour);
        for (const Item &item : tabGroup->items)
            QVERIFY2(!item.addedAt.isEmpty(), qPrintable(item.id));
    }
    const std::multiset<QString> chrome{
        QStringLiteral("grey"), QStringLiteral("blue"),   QStringLiteral("red"),
        QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("pink"),
        QStringLiteral("purple"), QStringLiteral("cyan"),  QStringLiteral("orange")};
    QVERIFY(colours == chrome);

    // The Inbox, by addedAt.
    const std::vector<const InboxEntry *> inbox = model.inboxEntries();
    QCOMPARE(inbox.size(), std::size_t(2));
    QCOMPARE(inbox[0]->id, uid('f', 1));
    QCOMPARE(inbox[0]->suggestedName, QStringLiteral("Research"));
    QCOMPARE(inbox[0]->item.kind, QStringLiteral("web"));
    QCOMPARE(inbox[0]->item.source, QStringLiteral("extension"));
    QVERIFY(!inbox[0]->item.addedAt.isEmpty());
    QCOMPARE(inbox[1]->id, uid('f', 2));
    QCOMPARE(inbox[1]->item.kind, QStringLiteral("markdown"));
    QVERIFY(inbox[1]->suggestedName.isEmpty());
}

void TestStoreLoad::sampleFromResources()
{
    Model fromResources;
    QSignalSpy spy(&fromResources, &Model::modelReset);
    const LoadResult result = store::load(QStringLiteral(":/sample"), fromResources);
    printProblems(result);
    QVERIFY(result.problems.empty());
    QVERIFY(result.conflictCopies.isEmpty());
    QCOMPARE(spy.count(), 1);
    checkSampleCounts(fromResources);

    Model fromFolder;
    QVERIFY(store::load(kSample, fromFolder).problems.empty());
    QVERIFY(store::serialise(fromResources) == store::serialise(fromFolder));
}

void TestStoreLoad::problems()
{
    Model model;
    QSignalSpy spy(&model, &Model::modelReset);
    const LoadResult result = store::load(dataDir(QStringLiteral("problems")), model);
    QVERIFY(result.opened);
    QCOMPARE(spy.count(), 1);

    const QStringList expected{
        QStringLiteral("groups/%1.json").arg(uid('a', 2)),
        QStringLiteral("groups/%1.json").arg(uid('a', 9)),
        QStringLiteral("projects/%1.json").arg(uid('b', 2)),
        QStringLiteral("tasks/%1.json").arg(uid('c', 1)),
        QStringLiteral("tasks/%1.json").arg(uid('c', 2)),
        QStringLiteral("tasks/%1.json").arg(uid('c', 3)),
    };
    if (filesOf(result.problems) != expected)
        printProblems(result);
    QCOMPARE(filesOf(result.problems), expected);

    // An id that differs from the file name.
    QVERIFY(messageOf(result.problems, expected[0]).contains(uid('a', 3)));
    // Not JSON.
    QVERIFY(messageOf(result.problems, expected[1]).startsWith(QStringLiteral("not valid JSON")));
    // A missing group.
    QCOMPARE(messageOf(result.problems, expected[2]), QStringLiteral("group \"%1\" not found").arg(uid('a', 99)));
    // An item without a kind makes its whole task file unusable.
    QVERIFY(messageOf(result.problems, expected[3]).contains(QStringLiteral("\"kind\"")));
    // A task under a project that was left out, and one under no project.
    QCOMPARE(messageOf(result.problems, expected[4]),
             QStringLiteral("project \"%1\" was left out").arg(uid('b', 2)));
    QCOMPARE(messageOf(result.problems, expected[5]), QStringLiteral("project \"%1\" not found").arg(uid('b', 98)));

    // What is left out is not in the model; the rest is.
    QCOMPARE(model.workspace().name, QStringLiteral("Problems"));
    QCOMPARE(model.groups().size(), std::size_t(1));
    QVERIFY(model.group(uid('a', 1)));
    QVERIFY(!model.group(uid('a', 2)));
    QVERIFY(!model.group(uid('a', 3)));
    QVERIFY(model.project(uid('b', 1)));
    QVERIFY(!model.project(uid('b', 2)));
    QVERIFY(!model.task(uid('c', 1)));
    QVERIFY(!model.task(uid('c', 2)));
    QVERIFY(!model.task(uid('c', 3)));
    QVERIFY(!model.item(uid('e', 1)));
}

void TestStoreLoad::problemsAreSorted()
{
    Model model;
    const LoadResult result = store::load(dataDir(QStringLiteral("problems")), model);
    QVERIFY(result.problems.size() > 1);
    for (std::size_t i = 1; i < result.problems.size(); ++i) {
        const LoadProblem &a = result.problems[i - 1];
        const LoadProblem &b = result.problems[i];
        QVERIFY(a.file < b.file || (a.file == b.file && a.message <= b.message));
        QVERIFY(!a.file.contains(QLatin1Char('\\')));
    }
}

void TestStoreLoad::conflictCopiesAreListedAndNotRead()
{
    const QString dir = dataDir(QStringLiteral("problems"));
    const QStringList expected{
        QStringLiteral("groups/%1 (conflicted copy 2026-12-01).json").arg(uid('a', 1)),
        QStringLiteral("workspace (conflicted copy 2026-12-01).mirantepages"),
    };
    QCOMPARE(store::conflictCopies(dir), expected);

    Model model;
    const LoadResult result = store::load(dir, model);
    QCOMPARE(result.conflictCopies, expected);
    // The copies have other names, which must not reach the model.
    QCOMPARE(model.group(uid('a', 1))->name, QStringLiteral("Work"));
    QCOMPARE(model.workspace().name, QStringLiteral("Problems"));
    // Hidden files and files that are not *.json are not read either.
    for (const LoadProblem &problem : result.problems) {
        QVERIFY(!problem.file.contains(QStringLiteral(".hidden")));
        QVERIFY(!problem.file.endsWith(QStringLiteral(".txt")));
    }

    QVERIFY(store::conflictCopies(kSample).isEmpty());
}

void TestStoreLoad::filesThatCannotBeUsed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path(), QStringLiteral("workspace.mirantepages"), QByteArrayLiteral("{\"schemaVersion\": 1}"));
    writeFile(dir.path(), QStringLiteral("groups/%1.json").arg(uid('a', 1)),
              QByteArrayLiteral("{\"id\": \"a0000000-0000-4000-8000-000000000001\", \"name\": \"No version\"}"));
    writeFile(dir.path(), QStringLiteral("groups/%1.json").arg(uid('a', 2)), QByteArrayLiteral("[1, 2]"));
    writeFile(dir.path(), QStringLiteral("inbox/%1.json").arg(uid('f', 1)),
              QByteArrayLiteral("{\"id\": \"f0000000-0000-4000-8000-000000000001\", \"schemaVersion\": 1}"));

    Model model;
    const LoadResult result = store::load(dir.path(), model);
    QCOMPARE(filesOf(result.problems), (QStringList{
                                           QStringLiteral("groups/%1.json").arg(uid('a', 1)),
                                           QStringLiteral("groups/%1.json").arg(uid('a', 2)),
                                           QStringLiteral("inbox/%1.json").arg(uid('f', 1)),
                                           QStringLiteral("workspace.mirantepages"),
                                       }));
    QCOMPARE(result.problems[0].message, QStringLiteral("missing schemaVersion"));
    QCOMPARE(result.problems[1].message, QStringLiteral("not a JSON object"));
    QVERIFY(result.problems[2].message.contains(QStringLiteral("\"item\"")));
    QVERIFY(result.problems[3].message.contains(QStringLiteral("\"id\"")));
    QVERIFY(model.groups().empty());
    QVERIFY(model.inboxEntries().empty());
    QVERIFY(model.workspace().id.isEmpty());
}

void TestStoreLoad::emptyFolder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Model model;
    QSignalSpy spy(&model, &Model::modelReset);
    const LoadResult result = store::load(dir.path(), model);
    QVERIFY(result.opened);
    QVERIFY(result.problems.empty());
    QVERIFY(result.conflictCopies.isEmpty());
    QCOMPARE(spy.count(), 1);
    QVERIFY(model.groups().empty());
    QVERIFY(model.inboxEntries().empty());
    QVERIFY(store::newerFiles(dir.path()).isEmpty());
    QVERIFY(store::serialise(model).empty());

    // Loading replaces what the model held.
    QVERIFY(store::load(kSample, model).problems.empty());
    QVERIFY(store::load(dir.path(), model).problems.empty());
    QVERIFY(model.groups().empty());
    QVERIFY(model.workspace().name.isEmpty());
}

void TestStoreLoad::workspaceChecks()
{
    QCOMPARE(store::workspaceFileName(), QStringLiteral("workspace.mirantepages"));
    QVERIFY(store::isWorkspace(kSample));
    QVERIFY(store::isWorkspace(QStringLiteral(":/sample")));
    QVERIFY(store::isWorkspace(dataDir(QStringLiteral("problems"))));
    QVERIFY(!store::isWorkspace(dataDir(QStringLiteral("not-a-workspace"))));
    QVERIFY(!store::isWorkspace(dataDir(QStringLiteral("missing"))));
    QVERIFY(!store::isWorkspace(QString()));

    QVERIFY(store::newerFiles(kSample).isEmpty());
    QVERIFY(store::newerFiles(dataDir(QStringLiteral("problems"))).isEmpty());
    QCOMPARE(store::newerFiles(dataDir(QStringLiteral("newer"))),
             QStringList{QStringLiteral("projects/%1.json").arg(uid('b', 1))});
}

void TestStoreLoad::openAndClose()
{
    Model model;
    Store store(model);
    QVERIFY(store.dir().isEmpty());
    QVERIFY(store.isReadOnly());

    QSignalSpy spy(&model, &Model::modelReset);
    const LoadResult result = store.open(kSample);
    QVERIFY(result.opened);
    QVERIFY(result.error.isEmpty());
    QVERIFY(result.problems.empty());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(store.dir(), kSample);
    QVERIFY(!store.isReadOnly());   // only the sample in the resources is read-only
    QVERIFY(store.lastResult().opened);
    checkSampleCounts(model);

    store.open(dataDir(QStringLiteral("problems")));
    QCOMPARE(spy.count(), 2);
    QCOMPARE(store.lastResult().problems.size(), std::size_t(6));
    QCOMPARE(store.lastResult().conflictCopies.size(), 2);

    store.close();
    QCOMPARE(spy.count(), 3);
    QVERIFY(store.dir().isEmpty());
    QVERIFY(!store.lastResult().opened);
    QVERIFY(store.lastResult().problems.empty());
    QVERIFY(model.groups().empty());
    QVERIFY(model.workspace().id.isEmpty());
}

void TestStoreLoad::openSampleFromResources()
{
    Model model;
    Store store(model);
    const LoadResult result = store.open(QStringLiteral(":/sample"));
    QVERIFY(result.opened);
    QVERIFY(result.problems.empty());
    QCOMPARE(store.dir(), QStringLiteral(":/sample"));
    QVERIFY(store.isReadOnly());
    checkSampleCounts(model);
}

void TestStoreLoad::newerIsRefused()
{
    Model model;
    Store store(model);
    QVERIFY(store.open(kSample).opened);

    QSignalSpy spy(&model, &Model::modelReset);
    const LoadResult result = store.open(dataDir(QStringLiteral("newer")));
    QVERIFY(!result.opened);
    QVERIFY(result.problems.empty());
    QVERIFY2(result.error.contains(QStringLiteral("projects/%1.json").arg(uid('b', 1))), qPrintable(result.error));
    QVERIFY(result.error.contains(QStringLiteral("newer version")));

    // The model and the open workspace are as they were.
    QCOMPARE(spy.count(), 0);
    QCOMPARE(store.dir(), kSample);
    QVERIFY(store.lastResult().opened);
    QCOMPARE(model.workspace().name, QStringLiteral("Sample workspace"));
    checkSampleCounts(model);
}

void TestStoreLoad::notAWorkspaceIsRefused()
{
    Model model;
    Store store(model);
    QVERIFY(store.open(kSample).opened);

    QSignalSpy spy(&model, &Model::modelReset);
    for (const QString &name : {QStringLiteral("not-a-workspace"), QStringLiteral("missing")}) {
        const LoadResult result = store.open(dataDir(name));
        QVERIFY(!result.opened);
        QVERIFY2(result.error.contains(QStringLiteral("workspace.mirantepages")), qPrintable(result.error));
    }
    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    QVERIFY(!store.open(empty.path()).opened);
    QVERIFY(!store.open(QString()).opened);

    QCOMPARE(spy.count(), 0);
    QCOMPARE(store.dir(), kSample);
    checkSampleCounts(model);
}

// Focus tab groups are read from focus/, with no parent to check: an id that
// matches no item is kept. A file that cannot be used is a problem, and a
// conflict copy is listed and not read.
void TestStoreLoad::focusFolder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path(), QStringLiteral("workspace.mirantepages"),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Focus" })").arg(uid('9', 1)).toUtf8());
    writeFile(dir.path(), QStringLiteral("inbox/%1.json").arg(uid('f', 1)),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "item": { "id": "%2", "kind": "web" } })")
                  .arg(uid('f', 1), uid('e', 1)).toUtf8());
    const QString focus = QStringLiteral("focus/%1.json").arg(uid('7', 1));
    writeFile(dir.path(), focus,
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Release week", "colour": "red",
                  "order": 2, "items": [ "%2", "%3" ] })")
                  .arg(uid('7', 1), uid('e', 1), uid('e', 9)).toUtf8());
    const QString noId = QStringLiteral("focus/%1.json").arg(uid('7', 2));
    writeFile(dir.path(), noId, QByteArrayLiteral("{ \"schemaVersion\": 1, \"items\": [] }"));
    const QString copy = QStringLiteral("focus/%1 (conflicted copy).json").arg(uid('7', 1));
    writeFile(dir.path(), copy,
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Theirs" })").arg(uid('7', 1)).toUtf8());

    QCOMPARE(store::focusPath(uid('7', 1)), focus);
    Model model;
    const LoadResult result = store::load(dir.path(), model);
    QCOMPARE(filesOf(result.problems), QStringList{noId});
    QVERIFY(result.problems[0].message.contains(QStringLiteral("\"id\"")));
    QCOMPARE(result.conflictCopies, QStringList{copy});
    QCOMPARE(store::conflictCopies(dir.path()), QStringList{copy});

    QCOMPARE(model.focusGroups().size(), std::size_t(1));
    const FocusGroup *group = model.focusGroup(uid('7', 1));
    QVERIFY(group);
    QCOMPARE(group->name, QStringLiteral("Release week"));
    QCOMPARE(group->colour, QStringLiteral("red"));
    QCOMPARE(group->order, 2);
    QCOMPARE(group->items, (QStringList{uid('e', 1), uid('e', 9)}));
    QVERIFY(!group->extra.contains(QStringLiteral("schemaVersion")));
    QCOMPARE(model.focusGroupOfItem(uid('e', 1)), group);
    QCOMPARE(model.focusItems(uid('7', 1)).size(), std::size_t(1));

    // serialise() writes it back, with its schemaVersion.
    const std::map<QString, QJsonObject> files = store::serialise(model);
    QVERIFY(files.count(focus) == 1);
    QCOMPARE(files.at(focus).value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(files.at(focus).value(QStringLiteral("items")).toArray().size(), 2);
}

void TestStoreLoad::newerFocusFileIsRefused()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeFile(dir.path(), QStringLiteral("workspace.mirantepages"),
              QStringLiteral(R"({ "schemaVersion": 1, "id": "%1", "name": "Focus" })").arg(uid('9', 1)).toUtf8());
    const QString focus = QStringLiteral("focus/%1.json").arg(uid('7', 1));
    writeFile(dir.path(), focus,
              QStringLiteral(R"({ "schemaVersion": 2, "id": "%1" })").arg(uid('7', 1)).toUtf8());
    QCOMPARE(store::newerFiles(dir.path()), QStringList{focus});

    Model model;
    Store store(model);
    const LoadResult result = store.open(dir.path());
    QVERIFY(!result.opened);
    QVERIFY2(result.error.contains(focus), qPrintable(result.error));
}

QTEST_GUILESS_MAIN(TestStoreLoad)
#include "tst_store_load.moc"
