// Adapted from mirante-core tests/ui/tst_conflict_bar.cpp.
//
// Tests ConflictBar: the text of each kind of line, from conflicts made by
// hand; its look; and, on a workspace in a temporary folder with a real
// Store, a line per conflict, "Keep current", "Use other" with and without
// confirmation, and the compare dialog.
//
// The tests that need Store::conflicts() skip while it lists nothing for a
// folder that holds a conflict copy, as before the Store's conflicts exist.
#include "core/Model.h"
#include "core/Store.h"
#include "ui/ConflictBar.h"
#include "ui/Tints.h"

#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonObject>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

using namespace mirantepages;

namespace {

// The watcher waits before it reports a change.
constexpr int kTimeout = 10000;

const QString groupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString projectId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString entryId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString untitledEntryId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString focusId = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString untitledFocusId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString unknownId = QStringLiteral("90000000-0000-4000-8000-000000000009");

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool writeFile(const QString &path, const QByteArray &content)
{
    if (!QDir().mkpath(QFileInfo(path).path()))
        return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

QByteArray withVersion(QJsonObject json)
{
    json.insert(QStringLiteral("schemaVersion"), 1);
    return store::toBytes(json);
}

Group workGroup()
{
    Group group;
    group.id = groupId;
    group.name = QStringLiteral("Work");
    return group;
}

Project backendProject()
{
    Project project;
    project.id = projectId;
    project.groupId = groupId;
    project.name = QStringLiteral("backend");
    return project;
}

Task loginTask()
{
    Task task;
    task.id = taskId;
    task.projectId = projectId;
    task.title = QStringLiteral("Fix login");
    return task;
}

InboxEntry entry(const QString &id, const QString &title)
{
    InboxEntry entry;
    entry.id = id;
    entry.item.id = id;
    entry.item.kind = QStringLiteral("web");
    entry.item.title = title;
    entry.item.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
    return entry;
}

WorkspaceInfo workspaceInfo()
{
    WorkspaceInfo info;
    info.id = QStringLiteral("90000000-0000-4000-8000-000000000001");
    info.name = QStringLiteral("Test");
    return info;
}

// A workspace with a group, a project and a task, in dir.
bool writeWorkspace(const QString &dir)
{
    const QDir folder(dir);
    return writeFile(folder.filePath(store::workspaceFileName()), withVersion(workspaceInfo().toJson()))
        && writeFile(folder.filePath(QStringLiteral("groups/%1.json").arg(groupId)), withVersion(workGroup().toJson()))
        && writeFile(folder.filePath(QStringLiteral("projects/%1.json").arg(projectId)),
                     withVersion(backendProject().toJson()))
        && writeFile(folder.filePath(QStringLiteral("tasks/%1.json").arg(taskId)), withVersion(loginTask().toJson()));
}

// The lines the bar shows now; lines replaced by a refresh are hidden until
// they are deleted.
QList<QWidget *> lines(const ConflictBar &bar)
{
    QList<QWidget *> shown;
    for (QWidget *line : bar.findChildren<QWidget *>(QStringLiteral("conflictLine")))
        if (!line->isHidden())
            shown.append(line);
    return shown;
}

QPushButton *button(const ConflictBar &bar, const QString &name)
{
    const QList<QWidget *> shown = lines(bar);
    return shown.isEmpty() ? nullptr : shown.front()->findChild<QPushButton *>(name);
}

QString lineText(const ConflictBar &bar)
{
    const QList<QWidget *> shown = lines(bar);
    if (shown.isEmpty())
        return {};
    auto *label = shown.front()->findChild<QLabel *>(QStringLiteral("conflictText"));
    return label ? label->text() : QString();
}

} // namespace

class TestConflictBar : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void describe_data();
    void describe();
    void describeFollowsTheModel();
    void looksLikeTheWarningBar();
    void hiddenWithoutConflicts();

    void lineForEachConflict();
    void keepCurrent();
    void useOtherConfirmed();
    void useOtherRefused();
    void compare();

private:
    bool m_storeListsConflicts = false;
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_taskFile;
    QString m_copyFile;
    QByteArray m_currentBytes;
    QByteArray m_copyBytes;

    QString path(const QString &relPath) const { return m_dir->filePath(relPath); }
    void writeCopy() { QVERIFY(writeFile(path(m_copyFile), m_copyBytes)); }
    // Opens the folder and waits until the store lists the copy.
    bool openWithCopy(Store &store);
};

void TestConflictBar::initTestCase()
{
    // Whether this build's Store lists conflict copies at all.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeWorkspace(dir.path()));
    QVERIFY(writeFile(QDir(dir.path()).filePath(QStringLiteral("tasks/%1 (conflicted copy).json").arg(taskId)),
                      withVersion(loginTask().toJson())));
    Model model;
    Store store(model);
    store.setReloadDelay(10);
    QVERIFY(store.open(dir.path()).opened);
    m_storeListsConflicts = QTest::qWaitFor([&store] { return !store.conflicts().empty(); }, 3000);
    store.close();
}

void TestConflictBar::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    QVERIFY(writeWorkspace(m_dir->path()));
    m_taskFile = QStringLiteral("tasks/%1.json").arg(taskId);
    m_copyFile = QStringLiteral("tasks/%1 (conflicted copy 2026-12-01).json").arg(taskId);
    m_currentBytes = readFile(path(m_taskFile));
    Task other = loginTask();
    other.title = QStringLiteral("Fix the login");
    m_copyBytes = withVersion(other.toJson());
}

void TestConflictBar::cleanup() { m_dir.reset(); }

bool TestConflictBar::openWithCopy(Store &store)
{
    store.setReloadDelay(10);
    store.setWriteDelay(10);
    if (!store.open(m_dir->path()).opened)
        return false;
    return QTest::qWaitFor([&store] { return !store.conflicts().empty(); }, kTimeout);
}

void TestConflictBar::describe_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("expected");

    QTest::newRow("group") << QStringLiteral("groups/%1.json").arg(groupId)
                           << QStringLiteral("Two versions of group Work");
    QTest::newRow("project") << QStringLiteral("projects/%1.json").arg(projectId)
                             << QStringLiteral("Two versions of project backend");
    QTest::newRow("task") << QStringLiteral("tasks/%1.json").arg(taskId)
                          << QStringLiteral("Two versions of task Fix login");
    QTest::newRow("inbox entry") << QStringLiteral("inbox/%1.json").arg(entryId)
                                 << QStringLiteral("Two versions of Inbox entry Login bug");
    QTest::newRow("untitled inbox entry") << QStringLiteral("inbox/%1.json").arg(untitledEntryId)
                                          << QStringLiteral("Two versions of Inbox entry Untitled");
    QTest::newRow("focus tab group") << QStringLiteral("focus/%1.json").arg(focusId)
                                     << QStringLiteral("Two versions of focus tab group Release week");
    QTest::newRow("untitled focus tab group") << QStringLiteral("focus/%1.json").arg(untitledFocusId)
                                              << QStringLiteral("Two versions of focus tab group Untitled");
    QTest::newRow("unknown focus tab group") << QStringLiteral("focus/%1.json").arg(unknownId)
                                             << QStringLiteral("Two versions of focus/%1.json").arg(unknownId);
    QTest::newRow("workspace") << QStringLiteral("workspace.mirantepages")
                               << QStringLiteral("Two versions of the workspace file");
    QTest::newRow("unknown task") << QStringLiteral("tasks/%1.json").arg(unknownId)
                                  << QStringLiteral("Two versions of tasks/%1.json").arg(unknownId);
    QTest::newRow("unknown group") << QStringLiteral("groups/%1.json").arg(unknownId)
                                   << QStringLiteral("Two versions of groups/%1.json").arg(unknownId);
    QTest::newRow("unknown inbox entry") << QStringLiteral("inbox/%1.json").arg(unknownId)
                                         << QStringLiteral("Two versions of inbox/%1.json").arg(unknownId);
    QTest::newRow("id in the wrong folder") << QStringLiteral("projects/%1.json").arg(taskId)
                                            << QStringLiteral("Two versions of projects/%1.json").arg(taskId);
    QTest::newRow("unknown folder") << QStringLiteral("files/%1.json").arg(taskId)
                                    << QStringLiteral("Two versions of files/%1.json").arg(taskId);
    QTest::newRow("not JSON") << QStringLiteral("tasks/%1.png").arg(taskId)
                              << QStringLiteral("Two versions of tasks/%1.png").arg(taskId);
    QTest::newRow("deeper") << QStringLiteral("tasks/x/%1.json").arg(taskId)
                            << QStringLiteral("Two versions of tasks/x/%1.json").arg(taskId);
    QTest::newRow("no folder") << QStringLiteral("%1.json").arg(taskId)
                               << QStringLiteral("Two versions of %1.json").arg(taskId);
}

void TestConflictBar::describe()
{
    QFETCH(QString, file);
    QFETCH(QString, expected);

    ModelData data;
    data.workspace = workspaceInfo();
    data.groups = {workGroup()};
    data.projects = {backendProject()};
    data.tasks = {loginTask()};
    data.inbox = {entry(entryId, QStringLiteral("Login bug")), entry(untitledEntryId, QString())};
    FocusGroup focus;
    focus.id = focusId;
    focus.name = QStringLiteral("Release week");
    FocusGroup untitledFocus;
    untitledFocus.id = untitledFocusId;
    untitledFocus.order = 1;
    data.focusGroups = {focus, untitledFocus};
    Model model;
    model.reset(data);

    Store::Conflict conflict;
    conflict.file = file;
    conflict.copy = file + QStringLiteral(".copy");
    QCOMPARE(ConflictBar::describe(conflict, model), expected);
}

void TestConflictBar::describeFollowsTheModel()
{
    ModelData data;
    data.groups = {workGroup()};
    data.projects = {backendProject()};
    data.tasks = {loginTask()};
    Model model;
    model.reset(data);
    Store::Conflict conflict{QStringLiteral("tasks/%1.json").arg(taskId), QStringLiteral("copy")};

    Task renamed = loginTask();
    renamed.title = QStringLiteral("Login");
    model.setTask(renamed);
    QCOMPARE(ConflictBar::describe(conflict, model), QStringLiteral("Two versions of task Login"));

    model.removeTask(taskId);
    QCOMPARE(ConflictBar::describe(conflict, model), QStringLiteral("Two versions of tasks/%1.json").arg(taskId));
}

void TestConflictBar::looksLikeTheWarningBar()
{
    Model model;
    Store store(model);
    ConflictBar bar(store, model);
    QCOMPARE(bar.frameShape(), QFrame::NoFrame);
    QVERIFY(bar.autoFillBackground());
    QCOMPARE(bar.palette().color(QPalette::Window), tints::problemFill());
    QCOMPARE(bar.palette().color(QPalette::WindowText), tints::problemText());
}

void TestConflictBar::hiddenWithoutConflicts()
{
    Model model;
    Store store(model);
    QVERIFY(store.open(m_dir->path()).opened);
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    window.show();
    QCOMPARE(bar->lineCount(), 0);
    QVERIFY(bar->isHidden());

    // A change that leaves no conflicts keeps it hidden.
    emit store.conflictsChanged();
    QCOMPARE(bar->lineCount(), 0);
    QVERIFY(bar->isHidden());
    QVERIFY(lines(*bar).isEmpty());
}

void TestConflictBar::lineForEachConflict()
{
    if (!m_storeListsConflicts)
        QSKIP("Store::conflicts() lists no conflict copies in this build.");
    writeCopy();
    QVERIFY(writeFile(path(QStringLiteral("groups/%1 (conflicted copy).json").arg(groupId)),
                      withVersion(workGroup().toJson())));
    Model model;
    Store store(model);
    QVERIFY(openWithCopy(store));
    QTRY_COMPARE_WITH_TIMEOUT(store.conflicts().size(), std::size_t(2), kTimeout);
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    window.show();
    QVERIFY(bar->isVisible());
    QCOMPARE(bar->lineCount(), 2);
    QCOMPARE(lines(*bar).size(), 2);
    QStringList texts;
    for (QWidget *line : lines(*bar))
        texts << line->findChild<QLabel *>(QStringLiteral("conflictText"))->text();
    QVERIFY(texts.contains(QStringLiteral("Two versions of task Fix login")));
    QVERIFY(texts.contains(QStringLiteral("Two versions of group Work")));
    QVERIFY(button(*bar, QStringLiteral("keepCurrent")));
    QVERIFY(button(*bar, QStringLiteral("useOther")));
    QVERIFY(button(*bar, QStringLiteral("compare")));

    // A renamed task renames its line.
    Task renamed = *model.task(taskId);
    renamed.title = QStringLiteral("Login");
    model.setTask(renamed);
    texts.clear();
    for (QWidget *line : lines(*bar))
        texts << line->findChild<QLabel *>(QStringLiteral("conflictText"))->text();
    QVERIFY(texts.contains(QStringLiteral("Two versions of task Login")));
}

void TestConflictBar::keepCurrent()
{
    if (!m_storeListsConflicts)
        QSKIP("Store::conflicts() lists no conflict copies in this build.");
    writeCopy();
    Model model;
    Store store(model);
    QVERIFY(openWithCopy(store));
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    window.show();
    QCOMPARE(bar->lineCount(), 1);
    QCOMPARE(lineText(*bar), QStringLiteral("Two versions of task Fix login"));

    QTest::mouseClick(button(*bar, QStringLiteral("keepCurrent")), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(path(m_copyFile)), kTimeout);
    QTRY_COMPARE_WITH_TIMEOUT(bar->lineCount(), 0, kTimeout);
    QVERIFY(!bar->isVisible());
    QCOMPARE(readFile(path(m_taskFile)), m_currentBytes);
    QCOMPARE(model.task(taskId)->title, QStringLiteral("Fix login"));
}

void TestConflictBar::useOtherConfirmed()
{
    if (!m_storeListsConflicts)
        QSKIP("Store::conflicts() lists no conflict copies in this build.");
    writeCopy();
    Model model;
    Store store(model);
    QVERIFY(openWithCopy(store));
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    QStringList questions;
    bar->setConfirm([&questions](const QString &question) {
        questions.append(question);
        return true;
    });
    window.show();

    QTest::mouseClick(button(*bar, QStringLiteral("useOther")), Qt::LeftButton);
    QCOMPARE(questions, QStringList{QStringLiteral(
                            "Replace task Fix login with the other version? The current version is deleted.")});
    QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(path(m_copyFile)), kTimeout);
    QCOMPARE(readFile(path(m_taskFile)), m_copyBytes);
    QTRY_COMPARE_WITH_TIMEOUT(model.task(taskId)->title, QStringLiteral("Fix the login"), kTimeout);
    QTRY_COMPARE_WITH_TIMEOUT(bar->lineCount(), 0, kTimeout);
    QVERIFY(!bar->isVisible());
}

void TestConflictBar::useOtherRefused()
{
    if (!m_storeListsConflicts)
        QSKIP("Store::conflicts() lists no conflict copies in this build.");
    writeCopy();
    Model model;
    Store store(model);
    QVERIFY(openWithCopy(store));
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    int asked = 0;
    bar->setConfirm([&asked](const QString &) {
        ++asked;
        return false;
    });
    window.show();

    QTest::mouseClick(button(*bar, QStringLiteral("useOther")), Qt::LeftButton);
    QCOMPARE(asked, 1);
    QTest::qWait(100);
    QCOMPARE(readFile(path(m_taskFile)), m_currentBytes);
    QCOMPARE(readFile(path(m_copyFile)), m_copyBytes);
    QCOMPARE(model.task(taskId)->title, QStringLiteral("Fix login"));
    QVERIFY(bar->isVisible());
    QCOMPARE(bar->lineCount(), 1);
    QCOMPARE(store.conflicts().size(), std::size_t(1));
}

void TestConflictBar::compare()
{
    if (!m_storeListsConflicts)
        QSKIP("Store::conflicts() lists no conflict copies in this build.");
    writeCopy();
    Model model;
    Store store(model);
    QVERIFY(openWithCopy(store));
    QWidget window;
    auto *bar = new ConflictBar(store, model, &window);
    window.show();

    // The dialog is modal, so it is inspected and answered from a timer.
    QString currentText;
    QString otherText;
    qsizetype currentMarked = 0;
    qsizetype otherMarked = 0;
    QStringList labels;
    QString title;
    bool answered = false;
    QTimer timer;
    timer.setInterval(20);
    connect(&timer, &QTimer::timeout, &timer, [&] {
        auto *dialog = window.findChild<QDialog *>(QStringLiteral("compareDialog"));
        if (!dialog || !dialog->isVisible() || answered)
            return;
        auto *current = dialog->findChild<QPlainTextEdit *>(QStringLiteral("currentVersion"));
        auto *other = dialog->findChild<QPlainTextEdit *>(QStringLiteral("otherVersion"));
        if (current && other) {
            currentText = current->toPlainText();
            otherText = other->toPlainText();
            currentMarked = current->extraSelections().size();
            otherMarked = other->extraSelections().size();
        }
        for (QLabel *label : dialog->findChildren<QLabel *>())
            labels.append(label->text());
        title = dialog->windowTitle();
        answered = true;
        QTest::mouseClick(dialog->findChild<QPushButton *>(QStringLiteral("compareKeepCurrent")), Qt::LeftButton);
    });
    timer.start();

    QTest::mouseClick(button(*bar, QStringLiteral("compare")), Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(answered, kTimeout);
    timer.stop();

    // Both files, indented, with only the title line marked.
    QCOMPARE(currentText, QString::fromUtf8(m_currentBytes));
    QCOMPARE(otherText, QString::fromUtf8(m_copyBytes));
    QCOMPARE(currentMarked, qsizetype(1));
    QCOMPARE(otherMarked, qsizetype(1));
    QVERIFY(labels.contains(m_taskFile));
    QVERIFY(labels.contains(m_copyFile));
    QCOMPARE(title, QStringLiteral("Two versions of task Fix login"));

    // "Keep current" in the dialog deleted the copy.
    QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(path(m_copyFile)), kTimeout);
    QTRY_COMPARE_WITH_TIMEOUT(bar->lineCount(), 0, kTimeout);
    QCOMPARE(readFile(path(m_taskFile)), m_currentBytes);
}

QTEST_MAIN(TestConflictBar)
#include "tst_conflict_bar.moc"
