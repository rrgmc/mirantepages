// Tests TrashView on a model built by hand: trashed projects with all their
// tasks, then trashed tasks whose project is not trashed, in the sidebar's
// order; the columns; the list following model changes; which buttons are
// enabled; several selected rows; and the details of a row. The buttons' effect on the model is EntityActions' and is
// tested there.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/TrashDetails.h"
#include "ui/TrashView.h"

#include <QDateTime>
#include <QLocale>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <memory>

using namespace mirantepages;

namespace {

const QString workId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString homeId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString backendId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString frontendId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString gardenId = QStringLiteral("b0000000-0000-4000-8000-000000000003");
const QString houseId = QStringLiteral("b0000000-0000-4000-8000-000000000004");
const QString loginId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString deployId = QStringLiteral("c0000000-0000-4000-8000-000000000002");
const QString buttonId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString navId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString seedsId = QStringLiteral("c0000000-0000-4000-8000-000000000005");
const QString roofId = QStringLiteral("c0000000-0000-4000-8000-000000000006");
const QString paintId = QStringLiteral("c0000000-0000-4000-8000-000000000007");

const QString trashedAt = QStringLiteral("2026-12-05T14:30:00Z");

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

Task task(const QString &id, const QString &projectId, const QString &title, int order, const QString &trashed = {})
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = title;
    task.order = order;
    task.trashedAt = trashed;
    return task;
}

// Home is listed before Work, by order. Work's backend and Home's garden are
// trashed. Of the other projects' tasks, Button and Roof and Paint are.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.groups = {group(workId, QStringLiteral("Work"), 1), group(homeId, QStringLiteral("Home"), 0)};
    data.projects = {
        project(backendId, workId, QStringLiteral("backend"), 0, trashedAt),
        project(frontendId, workId, QStringLiteral("frontend"), 1),
        project(gardenId, homeId, QStringLiteral("garden"), 1, QStringLiteral("2026-12-06T08:00:00Z")),
        project(houseId, homeId, QStringLiteral("house"), 0),
    };
    data.tasks = {
        task(loginId, backendId, QStringLiteral("Fix login"), 1),
        task(deployId, backendId, QStringLiteral("Deploy"), 0, trashedAt),
        task(buttonId, frontendId, QStringLiteral("Button"), 0, trashedAt),
        task(navId, frontendId, QStringLiteral("Nav"), 1),
        task(seedsId, gardenId, QStringLiteral("Seeds"), 0),
        task(roofId, houseId, QStringLiteral("Roof"), 2, trashedAt),
        task(paintId, houseId, QStringLiteral("Paint"), 2, trashedAt),
    };
    return data;
}

ModelData nothingTrashed()
{
    ModelData data = modelData();
    for (Project &p : data.projects)
        p.trashedAt.clear();
    for (Task &t : data.tasks)
        t.trashedAt.clear();
    return data;
}

QString localDateTime(const QString &iso)
{
    return QLocale().toString(QDateTime::fromString(iso, Qt::ISODate).toLocalTime(), QLocale::ShortFormat);
}

QTreeWidget *listOf(const TrashView &view) { return view.findChild<QTreeWidget *>(QStringLiteral("trashList")); }

QPushButton *button(const TrashView &view, const QString &name) { return view.findChild<QPushButton *>(name); }

QTreeWidgetItem *rowOf(const TrashView &view, const QString &id)
{
    for (QTreeWidgetItemIterator it(listOf(view)); *it; ++it) {
        if ((*it)->data(0, Qt::UserRole).toString() == id)
            return *it;
    }
    return nullptr;
}

} // namespace

class TestTrashView : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir;
    Model model;
    KindRegistry kinds;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        registerKinds(kinds);
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        actions->setConfirm([](const QString &) { return false; });
    }

    void cleanupTestCase()
    {
        actions.reset();
        settings.reset();
    }

    void init() { model.reset(modelData()); }

    void rowsAndOrder()
    {
        TrashView view(model, *actions);
        // Trashed projects by group, then project order, each with all its
        // tasks; then the tasks of other projects, in the same order.
        QCOMPARE(view.shownIds(), (QStringList{gardenId, seedsId, backendId, deployId, loginId, paintId, roofId,
                                               buttonId}));

        QTreeWidget *list = listOf(view);
        QCOMPARE(list->topLevelItemCount(), 5);
        QCOMPARE(rowOf(view, backendId)->childCount(), 2);
        QCOMPARE(rowOf(view, gardenId)->childCount(), 1);
        QCOMPARE(rowOf(view, loginId)->parent(), rowOf(view, backendId));
        QCOMPARE(rowOf(view, buttonId)->parent(), nullptr);
        QVERIFY(rowOf(view, backendId)->isExpanded());
        QVERIFY(!rowOf(view, navId));
    }

    void columns()
    {
        TrashView view(model, *actions);
        QTreeWidget *list = listOf(view);
        QCOMPARE(list->columnCount(), 3);
        QCOMPARE(list->headerItem()->text(0), QStringLiteral("Name"));
        QCOMPARE(list->headerItem()->text(1), QStringLiteral("Where"));
        QCOMPARE(list->headerItem()->text(2), QStringLiteral("Deleted"));

        const QTreeWidgetItem *backend = rowOf(view, backendId);
        QCOMPARE(backend->text(0), QStringLiteral("backend"));
        QCOMPARE(backend->text(1), QStringLiteral("Work"));
        QCOMPARE(backend->text(2), localDateTime(trashedAt));

        const QTreeWidgetItem *deploy = rowOf(view, deployId);
        QCOMPARE(deploy->text(0), QStringLiteral("Deploy"));
        QCOMPARE(deploy->text(1), QStringLiteral("Work › backend"));
        QCOMPARE(deploy->text(2), localDateTime(trashedAt));

        // A task trashed only with its project has no date of its own.
        QCOMPARE(rowOf(view, loginId)->text(2), QString());

        const QTreeWidgetItem *button = rowOf(view, buttonId);
        QCOMPARE(button->text(1), QStringLiteral("Work › frontend"));
        QCOMPARE(rowOf(view, roofId)->text(1), QStringLiteral("Home › house"));
    }

    void followsTheModel()
    {
        TrashView view(model, *actions);

        Task nav = *model.task(navId);
        nav.trashedAt = trashedAt;
        model.setTask(nav);
        QVERIFY(view.shownIds().contains(navId));
        QCOMPARE(view.shownIds().last(), navId);

        Project backend = *model.project(backendId);
        backend.trashedAt.clear();
        model.setProject(backend);
        QVERIFY(!view.shownIds().contains(backendId));
        QVERIFY(!view.shownIds().contains(loginId));
        // Deploy is still trashed on its own, now under a project that is not.
        QVERIFY(view.shownIds().contains(deployId));
        QCOMPARE(rowOf(view, deployId)->parent(), nullptr);

        model.removeProject(gardenId);
        QVERIFY(!view.shownIds().contains(gardenId));
        QVERIFY(!view.shownIds().contains(seedsId));

        Group home = *model.group(homeId);
        home.name = QStringLiteral("House and home");
        model.setGroup(home);
        QCOMPARE(rowOf(view, roofId)->text(1), QStringLiteral("House and home › house"));

        model.reset(nothingTrashed());
        QVERIFY(view.shownIds().isEmpty());
    }

    void buttonsEnabled()
    {
        TrashView view(model, *actions);
        QPushButton *restore = button(view, QStringLiteral("trashRestore"));
        QPushButton *remove = button(view, QStringLiteral("trashDelete"));
        QPushButton *empty = button(view, QStringLiteral("trashEmpty"));
        QVERIFY(restore && remove && empty);
        QCOMPARE(restore->text(), QStringLiteral("Restore"));
        QCOMPARE(remove->text(), QStringLiteral("Delete Permanently…"));
        QCOMPARE(empty->text(), QStringLiteral("Empty Trash…"));

        QVERIFY(!restore->isEnabled());
        QVERIFY(!remove->isEnabled());
        QVERIFY(empty->isEnabled());

        view.select(deployId);
        QVERIFY(restore->isEnabled());
        QVERIFY(remove->isEnabled());

        view.select(backendId);
        QVERIFY(restore->isEnabled());

        // The buttons call EntityActions; its stubs change nothing here.
        restore->click();
        remove->click();
        empty->click();

        view.select(QStringLiteral("unknown"));
        QVERIFY(!restore->isEnabled());
        QVERIFY(!remove->isEnabled());

        model.reset(nothingTrashed());
        QVERIFY(!restore->isEnabled());
        QVERIFY(!remove->isEnabled());
        QVERIFY(!empty->isEnabled());

        model.reset(modelData());
        QVERIFY(empty->isEnabled());
    }

    void selectionKeptAcrossChanges()
    {
        TrashView view(model, *actions);
        view.select(roofId);
        Task nav = *model.task(navId);
        nav.trashedAt = trashedAt;
        model.setTask(nav);
        QTreeWidget *list = listOf(view);
        QVERIFY(list->currentItem());
        QCOMPARE(list->currentItem()->data(0, Qt::UserRole).toString(), roofId);
        QVERIFY(button(view, QStringLiteral("trashRestore"))->isEnabled());

        // The selected row leaves the trash.
        Task roof = *model.task(roofId);
        roof.trashedAt.clear();
        model.setTask(roof);
        QVERIFY(!button(view, QStringLiteral("trashRestore"))->isEnabled());
    }

    void emptyTrash()
    {
        model.reset(nothingTrashed());
        TrashView view(model, *actions);
        QVERIFY(view.shownIds().isEmpty());
        QVERIFY(!button(view, QStringLiteral("trashEmpty"))->isEnabled());
    }

    // Several rows: the buttons act on all of them. A task whose project is
    // selected too goes with the project.
    void severalRows()
    {
        TrashView view(model, *actions);
        QCOMPARE(listOf(view)->selectionMode(), QAbstractItemView::ExtendedSelection);
        for (const QString &id : {roofId, paintId, buttonId})
            rowOf(view, id)->setSelected(true);
        QVERIFY(button(view, QStringLiteral("trashRestore"))->isEnabled());
        button(view, QStringLiteral("trashRestore"))->click();
        QVERIFY(!model.task(roofId)->isTrashed());
        QVERIFY(!model.task(paintId)->isTrashed());
        QVERIFY(!model.task(buttonId)->isTrashed());

        QStringList questions;
        actions->setConfirm([&questions](const QString &question) {
            questions << question;
            return true;
        });
        model.reset(modelData());
        for (const QString &id : {backendId, deployId, roofId, paintId})
            rowOf(view, id)->setSelected(true);
        button(view, QStringLiteral("trashDelete"))->click();
        QCOMPARE(questions, QStringList{QStringLiteral("Permanently delete 1 project and 4 tasks?")});
        QVERIFY(!model.project(backendId));
        QVERIFY(!model.task(deployId));
        QVERIFY(!model.task(roofId));
        QVERIFY(!model.task(paintId));
        QVERIFY(model.project(gardenId));

        // One project, with one of its tasks: asked as for the project alone.
        questions.clear();
        model.reset(modelData());
        rowOf(view, backendId)->setSelected(true);
        rowOf(view, deployId)->setSelected(true);
        button(view, QStringLiteral("trashDelete"))->click();
        QCOMPARE(questions, QStringList{QStringLiteral("Delete project backend and its 2 tasks?")});
        actions->setConfirm([](const QString &) { return false; });
    }

    // What a row held, as text, in a dialog that opens on a double-click,
    // Enter or Details….
    void details()
    {
        ModelData data = modelData();
        for (Task &t : data.tasks) {
            if (t.id != deployId)
                continue;
            TabGroup tabGroup;
            tabGroup.id = QStringLiteral("d0000000-0000-4000-8000-000000000001");
            tabGroup.name = QStringLiteral("Release");
            Item page;
            page.id = QStringLiteral("e0000000-0000-4000-8000-000000000001");
            page.kind = QStringLiteral("web");
            page.title = QStringLiteral("Pipeline");
            page.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://ci.example.com/42")}};
            Item note;
            note.id = QStringLiteral("e0000000-0000-4000-8000-000000000002");
            note.kind = QStringLiteral("markdown");
            note.title = QStringLiteral("Notes");
            note.config = QJsonObject{{QStringLiteral("text"), QStringLiteral("Check the logs\nthen roll back")}};
            tabGroup.items = {page, note};
            t.tabGroups = {tabGroup};
        }
        model.reset(data);

        const QString task = trashDetailsText(model, deployId);
        QVERIFY(task.startsWith(QStringLiteral("Task: Deploy\nWas in: Work › backend\nDeleted: ")));
        QVERIFY(task.contains(QStringLiteral("Release (2 pages)")));
        QVERIFY(task.contains(QStringLiteral("• Pipeline — https://ci.example.com/42")));
        QVERIFY(task.contains(QStringLiteral("• Notes — Check the logs")));
        QVERIFY(!task.contains(QStringLiteral("roll back")));

        const QString project = trashDetailsText(model, backendId);
        QVERIFY(project.startsWith(QStringLiteral("Project: backend\nWas in: Work\nDeleted: ")));
        QVERIFY(project.contains(QStringLiteral("2 tasks")));
        QVERIFY(project.contains(QStringLiteral("Task: Deploy")));
        QVERIFY(project.contains(QStringLiteral("Task: Fix login\n    No tab groups")));
        QVERIFY(trashDetailsText(model, QStringLiteral("unknown")).isEmpty());

        TrashView view(model, *actions);
        view.showDetails(deployId);
        auto *dialog = view.findChild<TrashDetailsDialog *>(QStringLiteral("trashDetails"));
        QVERIFY(dialog);
        QCOMPARE(dialog->text(), task);
        QCOMPARE(dialog->windowTitle(), QStringLiteral("Details of Deploy"));
        delete dialog;

        emit listOf(view)->itemActivated(rowOf(view, backendId), 0);
        dialog = view.findChild<TrashDetailsDialog *>(QStringLiteral("trashDetails"));
        QVERIFY(dialog);
        QCOMPARE(dialog->text(), project);
        delete dialog;
    }
};

QTEST_MAIN(TestTrashView)
#include "tst_trash_view.moc"
