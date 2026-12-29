// Tests the Sidebar widget on a model made by hand: opening by click and by
// Enter, branch arrows, the filter button, expansion and its state across
// resets and moves, the expand and collapse buttons, the name label, reveal,
// the colours in light and dark palettes, the menus, the keys, the Trash row
// and a drop. Several selected rows of one kind: selecting, menus, keys,
// collapsing and resets. The tint of the open row. The Focus section: opening,
// menus, selection, keys, the open row and the rail.
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDropEvent>
#include <QImage>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QPalette>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <functional>
#include <memory>
#include <utility>

using namespace mirantepages;

namespace {

const QString work = QStringLiteral("g-work");
const QString personal = QStringLiteral("g-personal");
const QString backend = QStringLiteral("p-backend");
const QString home = QStringLiteral("p-home");
const QString fixLogin = QStringLiteral("t-fix-login");
const QString upgradeGo = QStringLiteral("t-upgrade-go");    // done
const QString holidays = QStringLiteral("t-holidays");
const QString reviewMr = QStringLiteral("tg-review-mr");
const QString flights = QStringLiteral("tg-flights");
const QString mrPage = QStringLiteral("i-mr-page");
const QString pipeline = QStringLiteral("i-pipeline");
const QString hotel = QStringLiteral("i-hotel");
const QString inboxItem = QStringLiteral("i-e-1");
const QString today = QStringLiteral("fg-today");   // mrPage, inboxItem, pipeline
const QString later = QStringLiteral("fg-later");   // hotel

Item item(const QString &id, const QString &title)
{
    Item i;
    i.id = id;
    i.kind = QStringLiteral("web");
    i.title = title;
    return i;
}

TabGroup tabGroup(const QString &id, const QString &name, std::vector<Item> items)
{
    TabGroup g;
    g.id = id;
    g.name = name;
    g.colour = QStringLiteral("blue");
    g.items = std::move(items);
    return g;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          TaskState state, std::vector<TabGroup> tabGroups)
{
    Task t;
    t.id = id;
    t.projectId = projectId;
    t.title = title;
    t.order = order;
    t.state = state;
    t.tabGroups = std::move(tabGroups);
    return t;
}

ModelData sampleData(const QString &name = QStringLiteral("Sample workspace"))
{
    ModelData data;
    data.workspace.id = QStringLiteral("w-sample");
    data.workspace.name = name;
    Group w;
    w.id = work;
    w.name = QStringLiteral("Work");
    w.colour = QStringLiteral("#3b82f6");
    Group p;
    p.id = personal;
    p.name = QStringLiteral("Personal");
    p.order = 1;
    data.groups = {w, p};
    Project b;
    b.id = backend;
    b.groupId = work;
    b.name = QStringLiteral("Backend");
    Project h;
    h.id = home;
    h.groupId = personal;
    h.name = QStringLiteral("Home");
    data.projects = {b, h};
    data.tasks = {
        task(fixLogin, backend, QStringLiteral("Fix login"), 0, TaskState::Active,
             {tabGroup(reviewMr, QStringLiteral("Review MR"),
                       {item(mrPage, QStringLiteral("MR 13500")), item(pipeline, QStringLiteral("Pipeline"))})}),
        task(upgradeGo, backend, QStringLiteral("Upgrade Go"), 1, TaskState::Done, {}),
        task(holidays, home, QStringLiteral("Holidays"), 0, TaskState::Active,
             {tabGroup(flights, QStringLiteral("Flights"), {item(hotel, QStringLiteral("Hotel"))})}),
    };
    InboxEntry entry;
    entry.id = QStringLiteral("e-1");
    entry.item = item(QStringLiteral("i-e-1"), QStringLiteral("Inbox page"));
    data.inbox = {entry};
    return data;
}

FocusGroup focusGroup(const QString &id, const QString &name, int order, const QStringList &items)
{
    FocusGroup g;
    g.id = id;
    g.name = name;
    g.colour = QStringLiteral("purple");
    g.order = order;
    g.items = items;
    return g;
}

// The sample with two focus tab groups.
ModelData focusData()
{
    ModelData data = sampleData();
    data.focusGroups = {focusGroup(today, QStringLiteral("Today"), 0, {mrPage, inboxItem, pipeline}),
                        focusGroup(later, QStringLiteral("Later"), 1, {hotel})};
    return data;
}

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
    palette.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Base, QColor(0x28, 0x28, 0x28));
    palette.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xd0));
    palette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    return palette;
}

// A shown sidebar over the sample, tall enough for every row.
struct Fixture {
    Model model;
    KindRegistry kinds;
    std::unique_ptr<Sidebar> sidebar;

    explicit Fixture(ModelData data = sampleData())
    {
        model.reset(std::move(data));
        sidebar = std::make_unique<Sidebar>(model, kinds);
        sidebar->resize(300, 600);
        sidebar->show();
    }

    SidebarTree *tree() const { return sidebar->tree(); }
    QModelIndex at(const QString &id) const { return sidebar->model()->indexOf(id); }
    QModelIndex focusAt(const QString &focusGroupId, const QString &itemId) const
    {
        return sidebar->model()->indexOfFocusItem(focusGroupId, itemId);
    }
    bool expanded(const QString &id) const { return tree()->isExpanded(at(id)); }

    // Shows a row by expanding its parents, without the sidebar's reveal().
    void show(const QString &id)
    {
        for (QModelIndex parent = at(id).parent(); parent.isValid(); parent = parent.parent())
            tree()->expand(parent);
    }

    void click(const QString &id, Qt::KeyboardModifiers modifiers = {}) { clickIndex(at(id), modifiers); }

    void clickIndex(const QModelIndex &index, Qt::KeyboardModifiers modifiers = {})
    {
        const QRect rect = tree()->visualRect(index);
        QVERIFY(rect.isValid());
        QTest::mouseClick(tree()->viewport(), Qt::LeftButton, modifiers, rect.center());
    }

    // A click on the row's branch arrow, in the indentation left of the row.
    void clickArrow(const QString &id)
    {
        const QRect rect = tree()->visualRect(at(id));
        QVERIFY(rect.isValid());
        QTest::mouseClick(tree()->viewport(), Qt::LeftButton, {},
                          QPoint(rect.left() - tree()->indentation() / 2, rect.center().y()));
    }

    QToolButton *button(const QString &name) const { return sidebar->findChild<QToolButton *>(name); }

    // Puts a task in the trash, so the Trash row shows.
    void trash(const QString &taskId)
    {
        Task t = *model.task(taskId);
        t.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
        model.setTask(t);
    }

    // Closes the next popup menu that opens, choosing its first action first
    // if choose is true. Returns whether one opened while run() ran.
    static bool closePopup(const std::function<void()> &run, bool choose = false)
    {
        bool shown = false;
        QTimer closer;
        closer.setInterval(10);
        QObject::connect(&closer, &QTimer::timeout, [&] {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu)
                return;
            shown = true;
            closer.stop();
            if (choose && !menu->actions().isEmpty())
                menu->actions().first()->trigger();
            menu->close();
        });
        closer.start();
        run();
        return shown;
    }

    // A right click on the row. Returns whether a menu showed.
    bool contextMenu(const QString &id, bool choose = false) { return contextMenuAt(at(id), choose); }

    bool contextMenuAt(const QModelIndex &index, bool choose = false)
    {
        const QRect rect = tree()->visualRect(index);
        if (!rect.isValid())
            return false;
        return closePopup(
            [&] {
                QContextMenuEvent event(QContextMenuEvent::Mouse, rect.center(),
                                        tree()->viewport()->mapToGlobal(rect.center()));
                QApplication::sendEvent(tree()->viewport(), &event);
            },
            choose);
    }

    static void openMenu(QToolButton *button) { closePopup([button] { button->showMenu(); }); }
};

struct FocusFixture : Fixture {
    FocusFixture() : Fixture(focusData()) {}
};

} // namespace

class TestSidebar : public QObject {
    Q_OBJECT

    QPalette originalPalette;

private slots:
    void initTestCase() { originalPalette = QApplication::palette(); }

    // Restored here, so a failed test does not leave its palette behind.
    void cleanup() { QApplication::setPalette(originalPalette); }

    void clickOpensTabGroup()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(reviewMr);
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.click(reviewMr);
        QCOMPARE(open.count(), 1);
        QCOMPARE(open.first().at(0).toString(), reviewMr);
        QVERIFY(open.first().at(1).toString().isEmpty());
    }

    void enterOpensTabGroup()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(reviewMr);
        f.tree()->setCurrentIndex(f.at(reviewMr));
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        QTest::keyClick(f.tree(), Qt::Key_Return);
        QTest::keyClick(f.tree(), Qt::Key_Enter);
        QCOMPARE(open.count(), 2);
        QCOMPARE(open.at(0).at(0).toString(), reviewMr);
        QCOMPARE(open.at(1).at(0).toString(), reviewMr);
    }

    void arrowOnlyExpands()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(reviewMr);
        QVERIFY(!f.expanded(reviewMr));
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.clickArrow(reviewMr);
        QVERIFY(f.expanded(reviewMr));
        QCOMPARE(open.count(), 0);
    }

    void clickOnItemOpensItsTab()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.click(pipeline);
        QCOMPARE(open.count(), 1);
        QCOMPARE(open.first().at(0).toString(), reviewMr);
        QCOMPARE(open.first().at(1).toString(), pipeline);
    }

    void inboxOpensInbox()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        QSignalSpy inbox(f.sidebar.get(), &Sidebar::inboxOpenRequested);
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.click(kInboxId);
        QCOMPARE(inbox.count(), 1);
        QCOMPARE(open.count(), 0);
    }

    // Other rows open nothing.
    void taskOpensNothing()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        QSignalSpy inbox(f.sidebar.get(), &Sidebar::inboxOpenRequested);
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.click(fixLogin);
        f.tree()->setCurrentIndex(f.at(work));
        QTest::keyClick(f.tree(), Qt::Key_Return);
        QCOMPARE(inbox.count(), 0);
        QCOMPARE(open.count(), 0);
    }

    void filterButtonAgrees()
    {
        Fixture f;
        QToolButton *filter = f.button(QStringLiteral("showClosedTasks"));
        QVERIFY(filter);
        QVERIFY(filter->isCheckable());
        QVERIFY(!filter->isChecked());
        QVERIFY(!filter->toolTip().isEmpty());
        QVERIFY(!f.at(upgradeGo).isValid());

        QSignalSpy changed(f.sidebar.get(), &Sidebar::showClosedTasksChanged);
        filter->click();
        QVERIFY(f.sidebar->showClosedTasks());
        QVERIFY(f.sidebar->model()->showClosedTasks());
        QVERIFY(f.at(upgradeGo).isValid());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().at(0).toBool(), true);

        f.sidebar->setShowClosedTasks(false);
        QVERIFY(!filter->isChecked());
        QVERIFY(!f.at(upgradeGo).isValid());
        QCOMPARE(changed.count(), 2);

        // The same value again changes nothing.
        f.sidebar->setShowClosedTasks(false);
        QCOMPARE(changed.count(), 2);
    }

    void expansionDefaults()
    {
        Fixture f;
        QVERIFY(f.expanded(work));
        QVERIFY(f.expanded(personal));
        QVERIFY(f.expanded(backend));
        QVERIFY(f.expanded(home));
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(holidays));
        f.show(reviewMr);
        QVERIFY(!f.expanded(reviewMr));
        const SidebarState state = f.sidebar->state();
        QCOMPARE(state.expanded, (QStringList{fixLogin}));
        QVERIFY(state.collapsed.isEmpty());
        QVERIFY(!state.showClosedTasks);
    }

    void stateSurvivesReset()
    {
        Fixture f;
        f.tree()->collapse(f.at(home));
        f.tree()->expand(f.at(fixLogin));
        f.tree()->expand(f.at(reviewMr));
        f.tree()->setCurrentIndex(f.at(pipeline));

        f.model.reset(sampleData());
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(f.expanded(work));
        QVERIFY(!f.expanded(holidays));
        QCOMPARE(f.tree()->currentIndex(), f.at(pipeline));

        // And across the filter, which resets the model too.
        f.sidebar->setShowClosedTasks(true);
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(reviewMr));

        const SidebarState state = f.sidebar->state();
        QCOMPARE(state.collapsed, QStringList{home});
        QCOMPARE(state.expanded, (QStringList{fixLogin, reviewMr}));
        QVERIFY(state.showClosedTasks);
    }

    void setStateApplies()
    {
        Fixture f;
        SidebarState state;
        state.collapsed = {work};
        state.expanded = {holidays, flights};
        f.sidebar->setState(state);
        QVERIFY(!f.expanded(work));
        QVERIFY(f.expanded(personal));
        QVERIFY(f.expanded(holidays));
        QVERIFY(f.expanded(flights));
        QVERIFY(!f.sidebar->showClosedTasks());

        state.collapsed.clear();
        state.expanded = {fixLogin};
        state.showClosedTasks = true;
        f.sidebar->setState(state);
        QVERIFY(f.sidebar->showClosedTasks());
        QVERIFY(f.button(QStringLiteral("showClosedTasks"))->isChecked());
        QVERIFY(f.expanded(work));
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(!f.expanded(flights));
        QCOMPARE(f.sidebar->state().expanded, QStringList{fixLogin});
    }

    // Expanding opens the projects first, then the tasks; collapsing closes
    // the tasks and their tab groups first, then the projects. Groups are
    // left as they are.
    void expandAndCollapseAll()
    {
        Fixture f;
        QToolButton *expand = f.button(QStringLiteral("expandAll"));
        QToolButton *collapse = f.button(QStringLiteral("collapseAll"));
        QVERIFY(expand);
        QVERIFY(collapse);
        QVERIFY(!expand->toolTip().isEmpty());
        QVERIFY(!collapse->toolTip().isEmpty());

        f.tree()->collapse(f.at(home));
        expand->click();
        QVERIFY(f.expanded(home));
        QVERIFY(!f.expanded(fixLogin));
        expand->click();
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(holidays));
        QVERIFY(!f.expanded(reviewMr));

        f.tree()->expand(f.at(reviewMr));
        f.tree()->expand(f.at(flights));
        f.tree()->collapse(f.at(holidays));
        collapse->click();
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(f.expanded(backend));
        // The tab groups too, also in a task that was closed already.
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(!f.expanded(flights));
        QVERIFY(f.sidebar->state().expanded.isEmpty());
        f.tree()->expand(f.at(fixLogin));
        QVERIFY(!f.expanded(reviewMr));
        f.tree()->collapse(f.at(fixLogin));

        // With the tasks closed, a tab group left open in one closes with
        // the projects.
        f.tree()->expand(f.at(reviewMr));
        collapse->click();
        QVERIFY(!f.expanded(backend));
        QVERIFY(!f.expanded(home));
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(f.expanded(work));
    }

    // Collapse Other Tasks closes the other tasks of the task's group, in all
    // its projects, and leaves the task itself and other groups as they are.
    void collapseOtherTasks()
    {
        Fixture f;
        Project api;
        api.id = QStringLiteral("p-api");
        api.groupId = work;
        api.name = QStringLiteral("API");
        api.order = 1;
        f.model.setProject(api);
        const QString addAuth = QStringLiteral("t-add-auth");
        const QString docs = QStringLiteral("t-docs");
        f.model.setTask(task(addAuth, backend, QStringLiteral("Add auth"), 2, TaskState::Active,
                             {tabGroup(QStringLiteral("tg-auth"), QStringLiteral("Auth"), {})}));
        f.model.setTask(task(docs, api.id, QStringLiteral("Docs"), 0, TaskState::Active,
                             {tabGroup(QStringLiteral("tg-docs"), QStringLiteral("Docs"), {})}));
        for (const QString &id : {fixLogin, addAuth, docs, holidays})
            f.tree()->expand(f.at(id));
        for (const QString &id : {fixLogin, addAuth, docs, holidays})
            QVERIFY2(f.expanded(id), qPrintable(id));

        f.sidebar->collapseOtherTasks(addAuth);
        QVERIFY(f.expanded(addAuth));
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(docs));
        QVERIFY(f.expanded(holidays));
        QVERIFY(f.expanded(backend));
        QVERIFY(f.expanded(api.id));

        // A collapsed task stays collapsed; ids that are not tasks do nothing.
        f.tree()->collapse(f.at(addAuth));
        f.sidebar->collapseOtherTasks(addAuth);
        QVERIFY(!f.expanded(addAuth));
        f.sidebar->collapseOtherTasks(work);
        f.sidebar->collapseOtherTasks(QStringLiteral("unknown"));
        QVERIFY(f.expanded(holidays));
    }

    // Expand Tab Groups opens the task and all its tab groups; Collapse Tab
    // Groups closes the tab groups and leaves the task open. Other tasks'
    // tab groups stay as they are.
    void setTabGroupsExpanded()
    {
        Fixture f;
        const QString notes = QStringLiteral("tg-notes");
        Task login = *f.model.task(fixLogin);
        login.tabGroups.push_back(
            tabGroup(notes, QStringLiteral("Notes"), {item(QStringLiteral("i-notes"), QStringLiteral("Notes"))}));
        f.model.setTask(login);
        f.show(flights);
        f.tree()->expand(f.at(flights));
        f.tree()->collapse(f.at(fixLogin));
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(!f.expanded(notes));

        f.sidebar->setTabGroupsExpanded(fixLogin, true);
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(f.expanded(notes));
        QVERIFY(f.expanded(flights));

        f.sidebar->setTabGroupsExpanded(fixLogin, false);
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(!f.expanded(notes));
        QVERIFY(f.expanded(flights));

        // Ids that are not tasks do nothing.
        f.sidebar->setTabGroupsExpanded(reviewMr, true);
        f.sidebar->setTabGroupsExpanded(QStringLiteral("unknown"), true);
        QVERIFY(!f.expanded(reviewMr));
    }

    // Expand All Children opens the row and every row under it; Collapse All
    // Children closes the rows under it and leaves the row open. Rows
    // elsewhere stay as they are.
    void setChildrenExpanded()
    {
        Fixture f(focusData());
        f.tree()->collapse(f.at(work));
        f.tree()->collapse(f.at(backend));
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(reviewMr));

        f.sidebar->setChildrenExpanded(work, true);
        for (const QString &id : {work, backend, fixLogin, reviewMr})
            QVERIFY2(f.expanded(id), qPrintable(id));
        QVERIFY(!f.expanded(holidays));

        f.sidebar->setChildrenExpanded(personal, true);
        f.sidebar->setChildrenExpanded(work, false);
        QVERIFY(f.expanded(work));
        for (const QString &id : {backend, fixLogin, reviewMr})
            QVERIFY2(!f.expanded(id), qPrintable(id));
        for (const QString &id : {personal, home, holidays, flights})
            QVERIFY2(f.expanded(id), qPrintable(id));

        // From a project, the group stays as it is.
        f.sidebar->setChildrenExpanded(home, false);
        QVERIFY(f.expanded(personal));
        QVERIFY(f.expanded(home));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(!f.expanded(flights));

        // The Focus heading's focus tab groups.
        f.sidebar->setChildrenExpanded(kFocusId, true);
        QVERIFY(f.expanded(today));
        QVERIFY(f.expanded(later));
        f.sidebar->setChildrenExpanded(kFocusId, false);
        QVERIFY(f.expanded(kFocusId));
        QVERIFY(!f.expanded(today));
        QVERIFY(!f.expanded(later));

        // An unknown id does nothing.
        f.sidebar->setChildrenExpanded(QStringLiteral("unknown"), true);
        QVERIFY(!f.expanded(backend));
    }

    void reveal()
    {
        Fixture f;
        f.sidebar->reveal(pipeline);
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(reviewMr));
        QCOMPARE(f.tree()->currentIndex(), f.at(pipeline));
        // An id that is not shown changes nothing.
        f.sidebar->reveal(upgradeGo);
        QCOMPARE(f.tree()->currentIndex(), f.at(pipeline));
    }

    // F6: like Collapse All in two steps, tasks then projects, but the path
    // to the current row stays open, and the first step also closes the
    // other tab groups of its task.
    void collapseAllButFocused()
    {
        Fixture f;
        const QString notes = QStringLiteral("tg-notes");
        Task login = *f.model.task(fixLogin);
        login.tabGroups.push_back(
            tabGroup(notes, QStringLiteral("Notes"), {item(QStringLiteral("i-notes"), QStringLiteral("Notes"))}));
        f.model.setTask(login);
        f.sidebar->setTabGroupsExpanded(fixLogin, true);
        f.show(hotel);
        f.sidebar->reveal(pipeline);
        f.sidebar->collapseAll();
        f.sidebar->collapseAll();
        f.tree()->expand(f.at(fixLogin));
        f.tree()->expand(f.at(holidays));
        f.tree()->expand(f.at(home));
        QVERIFY(!f.expanded(backend));

        f.sidebar->collapseAllButFocused();
        QVERIFY(f.expanded(backend));
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(!f.expanded(notes));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(f.expanded(home));
        QCOMPARE(f.tree()->currentIndex(), f.at(pipeline));

        f.sidebar->collapseAllButFocused();
        QVERIFY(f.expanded(backend));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(personal));

        // With no current row, the open row is kept.
        f.tree()->selectionModel()->clear();
        f.tree()->setCurrentIndex({});
        f.sidebar->setOpen(flights, hotel);
        f.sidebar->collapseAllButFocused();
        QVERIFY(f.expanded(home));
        QVERIFY(f.expanded(holidays));
        QVERIFY(f.expanded(flights));
        QVERIFY(!f.expanded(fixLogin));
    }

    // F5: reveals the current row, else the open row.
    void revealFocused()
    {
        Fixture f;
        f.sidebar->reveal(pipeline);
        f.sidebar->collapseAll();
        f.sidebar->collapseAll();
        f.sidebar->revealFocused();
        QVERIFY(f.expanded(reviewMr));
        QCOMPARE(f.tree()->currentIndex(), f.at(pipeline));

        f.tree()->selectionModel()->clear();
        f.tree()->setCurrentIndex({});
        f.sidebar->setOpen(flights, hotel);
        f.sidebar->revealFocused();
        QVERIFY(f.expanded(flights));
        QCOMPARE(f.tree()->currentIndex(), f.at(hotel));
    }

    // The open item's row takes the tint, else its tab group's, else the
    // nearest row a collapsed row leaves in sight. It follows rows that open
    // and close.
    void openRowFollowsExpansion()
    {
        Fixture f;
        // Tasks start collapsed: the task stands in for its tab group.
        f.sidebar->setOpen(reviewMr, pipeline);
        QCOMPARE(f.sidebar->openRowId(), fixLogin);
        f.tree()->expand(f.at(fixLogin));
        QCOMPARE(f.sidebar->openRowId(), reviewMr);
        f.tree()->expand(f.at(reviewMr));
        QCOMPARE(f.sidebar->openRowId(), pipeline);
        // The outermost collapsed row wins.
        f.tree()->collapse(f.at(work));
        QCOMPARE(f.sidebar->openRowId(), work);
        f.tree()->expand(f.at(work));
        QCOMPARE(f.sidebar->openRowId(), pipeline);
        f.tree()->collapse(f.at(fixLogin));
        QCOMPARE(f.sidebar->openRowId(), fixLogin);

        // A temporary tab is current: no item.
        f.tree()->expand(f.at(fixLogin));
        f.sidebar->setOpen(reviewMr);
        QCOMPARE(f.sidebar->openRowId(), reviewMr);
        f.sidebar->setOpen(kInboxId);
        QCOMPARE(f.sidebar->openRowId(), kInboxId);
        f.sidebar->setOpen({});
        QVERIFY(f.sidebar->openRowId().isEmpty());
    }

    // The tint is put back after a reset of the model, and goes with a row
    // that is no longer in the tree.
    void openRowSurvivesReset()
    {
        Fixture f;
        f.show(hotel);
        f.sidebar->setOpen(flights, hotel);
        QCOMPARE(f.sidebar->openRowId(), hotel);
        Task t = *f.model.task(fixLogin);
        t.title = QStringLiteral("Fix the login");
        f.model.setTask(t);
        QCOMPARE(f.sidebar->openRowId(), hotel);
        f.trash(holidays);
        QVERIFY(f.sidebar->openRowId().isEmpty());
    }

    // The open row is painted with a soft tint of the highlight colour, and
    // the selection's full colour wins over it.
    void openRowPainted()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.tree()->setCurrentIndex(f.at(mrPage));
        f.sidebar->setOpen(reviewMr, pipeline);
        const QPalette palette = f.tree()->palette();
        const QColor base = palette.color(QPalette::Active, QPalette::Base);
        const QColor highlight = palette.color(QPalette::Active, QPalette::Highlight);
        const auto colourAt = [&](const QString &id) {
            const QImage image = f.tree()->viewport()->grab().toImage();
            const qreal ratio = image.devicePixelRatio();
            const QRect rect = f.tree()->visualRect(f.at(id));
            const QPoint point(SidebarTree::selectionInset + 8, rect.center().y());
            return QColor(image.pixel(QPoint(qRound(point.x() * ratio), qRound(point.y() * ratio))));
        };
        const auto near = [](const QColor &a, const QColor &b) {
            return qAbs(a.red() - b.red()) <= 2 && qAbs(a.green() - b.green()) <= 2 && qAbs(a.blue() - b.blue()) <= 2;
        };
        const QColor tint = tints::mix(base, highlight, tints::openRowStrength);
        QVERIFY2(near(colourAt(pipeline), tint), qPrintable(colourAt(pipeline).name()));
        QVERIFY2(near(colourAt(mrPage), highlight), qPrintable(colourAt(mrPage).name()));
        f.tree()->setCurrentIndex(f.at(pipeline));
        QVERIFY2(near(colourAt(pipeline), highlight), qPrintable(colourAt(pipeline).name()));
    }

    // An expanded tab group draws a rail in its colour, in the indentation of
    // its items, from under its dot to its last item. A task row has none,
    // and the rail stops before the bottom of the last item.
    void tabGroupRail()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.tree()->clearSelection();
        f.tree()->setCurrentIndex(QModelIndex());
        const QColor colour = f.at(reviewMr).data(SidebarModel::TabGroupColourRole).value<QColor>();
        QVERIFY(colour.isValid());
        const QImage image = f.tree()->viewport()->grab().toImage();
        const qreal ratio = image.devicePixelRatio();
        const auto near = [](const QColor &a, const QColor &b) {
            return qAbs(a.red() - b.red()) <= 2 && qAbs(a.green() - b.green()) <= 2 && qAbs(a.blue() - b.blue()) <= 2;
        };
        // Whether the rail's colour is in the row at y, left of the items' rows.
        const int itemsLeft = f.tree()->visualRect(f.at(mrPage)).left();
        const auto railAt = [&](int y) {
            for (int x = 0; x < itemsLeft; ++x) {
                if (near(QColor(image.pixel(QPoint(qRound(x * ratio), qRound(y * ratio)))), colour))
                    return true;
            }
            return false;
        };
        const QRect first = f.tree()->visualRect(f.at(mrPage));
        const QRect last = f.tree()->visualRect(f.at(pipeline));
        const QRect group = f.tree()->visualRect(f.at(reviewMr));
        QVERIFY(railAt(first.top()));
        QVERIFY(railAt(first.bottom()));
        QVERIFY(railAt(last.top()));
        QVERIFY(!railAt(last.bottom()));
        QVERIFY(railAt(group.bottom()));
        QVERIFY(!railAt(group.top()));
        QVERIFY(!railAt(f.tree()->visualRect(f.at(fixLogin)).bottom()));

        f.tree()->collapse(f.at(reviewMr));
        const QImage collapsed = f.tree()->viewport()->grab().toImage();
        for (int x = 0; x < itemsLeft; ++x)
            QVERIFY(!near(QColor(collapsed.pixel(QPoint(qRound(x * ratio), qRound(group.bottom() * ratio)))), colour));
    }

    // The header holds the buttons, as in Mirante, without the workspace's
    // name, which the window title shows. The tree indents 16 pixels a level.
    void headerAndIndentation()
    {
        Fixture f;
        QVERIFY(!f.sidebar->findChild<QLabel *>());
        QCOMPARE(f.tree()->indentation(), 16);
        QToolButton *hide = f.button(QStringLiteral("hideSidebar"));
        QVERIFY(hide);
        QSignalSpy spy(f.sidebar.get(), &Sidebar::hideRequested);
        hide->click();
        QCOMPARE(spy.count(), 1);
    }

    // The selection keeps its colour when the tree loses the focus. The tree's
    // base is the sidebar's grey, mixed from the application's palette, and
    // all three follow a switch to a dark palette.
    void colours()
    {
        const QPalette light = QApplication::palette();
        Fixture f;
        const auto check = [&](const QPalette &app) {
            const QPalette tree = f.tree()->palette();
            for (const auto role : {QPalette::Highlight, QPalette::HighlightedText})
                QCOMPARE(tree.color(QPalette::Inactive, role), tree.color(QPalette::Active, role));
            QCOMPARE(tree.color(QPalette::Active, QPalette::Highlight), app.color(QPalette::Active, QPalette::Highlight));
            const QColor grey = tints::mix(app.color(QPalette::Window), app.color(QPalette::WindowText), 0.04);
            QCOMPARE(f.sidebar->palette().color(QPalette::Window), grey);
            QCOMPARE(tree.color(QPalette::Active, QPalette::Base), grey);
            QCOMPARE(tree.color(QPalette::Inactive, QPalette::Base), grey);
        };
        check(light);

        QApplication::setPalette(darkPalette());
        QCoreApplication::processEvents();
        check(QApplication::palette());

        QApplication::setPalette(light);
        QCoreApplication::processEvents();
        check(light);
    }

    void trashOpensTrash()
    {
        Fixture f;
        f.trash(upgradeGo);
        QVERIFY(f.at(kTrashId).isValid());
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        QSignalSpy trash(f.sidebar.get(), &Sidebar::trashOpenRequested);
        QSignalSpy inbox(f.sidebar.get(), &Sidebar::inboxOpenRequested);
        f.click(kTrashId);
        QCOMPARE(trash.count(), 1);
        f.tree()->setCurrentIndex(f.at(kTrashId));
        QTest::keyClick(f.tree(), Qt::Key_Return);
        QCOMPARE(trash.count(), 2);
        QCOMPARE(inbox.count(), 0);
    }

    void currentRow()
    {
        Fixture f;
        f.tree()->setCurrentIndex({});
        QCOMPARE(f.sidebar->currentKind(), SidebarModel::Kind::Inbox);
        QVERIFY(f.sidebar->currentId().isEmpty());
        f.tree()->setCurrentIndex(f.at(fixLogin));
        QCOMPARE(f.sidebar->currentKind(), SidebarModel::Kind::Task);
        QCOMPARE(f.sidebar->currentId(), fixLogin);
        f.tree()->setCurrentIndex(f.at(kInboxId));
        QCOMPARE(f.sidebar->currentKind(), SidebarModel::Kind::Inbox);
        QCOMPARE(f.sidebar->currentId(), kInboxId);
    }

    // The filler gets the row under the mouse, which is not selected. An
    // empty menu is not shown.
    void contextMenuFilledForRow()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        // No filler: nothing happens.
        f.contextMenu(reviewMr);

        QList<std::pair<SidebarModel::Kind, QStringList>> calls;
        f.sidebar->setMenuFiller(
            [&](QMenu *, SidebarModel::Kind kind, const QStringList &ids) { calls.append({kind, ids}); });
        const std::pair<QString, SidebarModel::Kind> rows[] = {
            {kInboxId, SidebarModel::Kind::Inbox}, {work, SidebarModel::Kind::Group},
            {backend, SidebarModel::Kind::Project}, {fixLogin, SidebarModel::Kind::Task},
            {reviewMr, SidebarModel::Kind::TabGroup}, {pipeline, SidebarModel::Kind::Item}};
        for (const auto &[id, kind] : rows) {
            calls.clear();
            QVERIFY2(!f.contextMenu(id), qPrintable(id));
            QCOMPARE(calls.size(), 1);
            QCOMPARE(calls.first().first, kind);
            QCOMPARE(calls.first().second, QStringList{id});
        }

        // A filled menu is shown, and the chosen action runs.
        bool triggered = false;
        f.sidebar->setMenuFiller([&](QMenu *menu, SidebarModel::Kind, const QStringList &) {
            menu->addAction(QStringLiteral("Edit"), [&] { triggered = true; });
        });
        QVERIFY(f.contextMenu(work, true));
        QVERIFY(triggered);
    }

    // The + button's menu is filled each time it opens, with the current row.
    void addMenuFilledForCurrentRow()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        QToolButton *add = f.button(QStringLiteral("add"));
        QVERIFY(add);
        QVERIFY(add->menu());
        QVERIFY(!add->toolTip().isEmpty());
        QVERIFY(!add->icon().isNull());
        QVERIFY(!add->icon().pixmap(QSize(16, 16)).isNull());
        QCOMPARE(add->popupMode(), QToolButton::InstantPopup);

        QList<std::pair<SidebarModel::Kind, QString>> calls;
        f.sidebar->setAddMenuFiller([&](QMenu *menu, SidebarModel::Kind kind, const QString &id) {
            calls.append({kind, id});
            menu->addAction(QStringLiteral("New Task…"));
        });
        f.tree()->setCurrentIndex({});
        f.openMenu(add);
        f.tree()->setCurrentIndex(f.at(backend));
        f.openMenu(add);
        QCOMPARE(calls.size(), 2);
        QCOMPARE(calls.at(0).first, SidebarModel::Kind::Inbox);
        QVERIFY(calls.at(0).second.isEmpty());
        QCOMPARE(calls.at(1).first, SidebarModel::Kind::Project);
        QCOMPARE(calls.at(1).second, backend);
        // Filled again, not added to.
        QCOMPARE(add->menu()->actions().size(), 1);
    }

    void keysOnRows()
    {
        Fixture f;
        QSignalSpy remove(f.sidebar.get(), &Sidebar::removeRequested);
        QSignalSpy edit(f.sidebar.get(), &Sidebar::editRequested);
        f.tree()->setCurrentIndex(f.at(fixLogin));
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QTest::keyClick(f.tree(), Qt::Key_F2);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(remove.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Task);
        QCOMPARE(remove.first().at(1).toStringList(), QStringList{fixLogin});
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Task);
        QCOMPARE(edit.first().at(1).toString(), fixLogin);

        // Shift+Delete too: the command reads Shift to delete for good.
        f.tree()->setCurrentIndex(f.at(work));
        QTest::keyClick(f.tree(), Qt::Key_Delete, Qt::ShiftModifier);
        QCOMPARE(remove.count(), 2);
        QCOMPARE(remove.at(1).at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Group);

        f.show(pipeline);
        f.tree()->setCurrentIndex(f.at(pipeline));
        // Backspace where it deletes, as on macOS.
        QTest::keyClick(f.tree(), platform::backspaceDeletes() ? Qt::Key_Backspace : Qt::Key_Delete);
        QCOMPARE(remove.count(), 3);
        QCOMPARE(remove.at(2).at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Item);
        QCOMPARE(remove.at(2).at(1).toStringList(), QStringList{pipeline});

        // Nothing for the Inbox or the Trash.
        f.trash(upgradeGo);
        for (const QString &id : {kInboxId, kTrashId}) {
            f.tree()->setCurrentIndex(f.at(id));
            QTest::keyClick(f.tree(), Qt::Key_Delete);
            QTest::keyClick(f.tree(), Qt::Key_F2);
        }
        QCOMPARE(remove.count(), 3);
        QCOMPARE(edit.count(), 1);
    }

    // Alt+Up and Alt+Down move the selected rows past the sibling of their
    // kind before or after them, as a drop would.
    void moveKeys()
    {
        Fixture f;
        QSignalSpy move(f.sidebar.get(), &Sidebar::moveRequested);
        using Kind = SidebarModel::Kind;
        f.tree()->setCurrentIndex(f.at(personal));
        QTest::keyClick(f.tree(), Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(move.count(), 1);
        QCOMPARE(move.at(0).at(0).value<Kind>(), Kind::Group);
        QCOMPARE(move.at(0).at(1).toString(), personal);
        QCOMPARE(move.at(0).at(3).toString(), work);
        // Not past the Inbox, which is not a group; not past the end.
        QTest::keyClick(f.tree(), Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(move.count(), 1);
        f.tree()->setCurrentIndex(f.at(work));
        QTest::keyClick(f.tree(), Qt::Key_Up, Qt::AltModifier);
        QCOMPARE(move.count(), 1);

        // The last but one moves to the end.
        Task login = *f.model.task(fixLogin);
        login.tabGroups.front().items.push_back(item(QStringLiteral("i-third"), QStringLiteral("Third")));
        f.model.setTask(login);
        f.show(mrPage);
        f.tree()->setCurrentIndex(f.at(pipeline));
        QTest::keyClick(f.tree(), Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(move.count(), 2);
        QCOMPARE(move.at(1).at(0).value<Kind>(), Kind::Item);
        QCOMPARE(move.at(1).at(1).toString(), pipeline);
        QCOMPARE(move.at(1).at(2).toString(), reviewMr);
        QCOMPARE(move.at(1).at(3).toString(), QString());
        // The first goes before the one after next.
        f.tree()->setCurrentIndex(f.at(mrPage));
        QTest::keyClick(f.tree(), Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(move.count(), 3);
        QCOMPARE(move.at(2).at(3).toString(), QStringLiteral("i-third"));
        // Nothing for the Inbox.
        f.tree()->setCurrentIndex(f.at(kInboxId));
        QTest::keyClick(f.tree(), Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(move.count(), 3);
    }

    // Ctrl+D marks the row's task done, or active when it is closed. A task
    // the filter then hides gives the selection to a neighbour.
    void doneKey()
    {
        Fixture f;
        QObject::connect(f.sidebar.get(), &Sidebar::tasksDoneRequested, [&f](const QStringList &ids, bool done) {
            for (const QString &id : ids) {
                Task t = *f.model.task(id);
                t.state = done ? TaskState::Done : TaskState::Active;
                f.model.setTask(t);
            }
        });
        QSignalSpy done(f.sidebar.get(), &Sidebar::tasksDoneRequested);
        f.show(pipeline);
        f.tree()->setCurrentIndex(f.at(pipeline));
        QTest::keyClick(f.tree(), Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(done.count(), 1);
        QCOMPARE(done.at(0).at(0).toStringList(), QStringList{fixLogin});
        QVERIFY(done.at(0).at(1).toBool());
        QVERIFY(!f.at(fixLogin).isValid());
        QCOMPARE(f.sidebar->currentId(), backend);

        // Shown again, a closed task becomes active.
        f.sidebar->setShowClosedTasks(true);
        f.tree()->setCurrentIndex(f.at(upgradeGo));
        QTest::keyClick(f.tree(), Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(done.count(), 2);
        QCOMPARE(done.at(1).at(0).toStringList(), QStringList{upgradeGo});
        QVERIFY(!done.at(1).at(1).toBool());

        // Nothing for rows without a task.
        f.tree()->setCurrentIndex(f.at(work));
        QTest::keyClick(f.tree(), Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(done.count(), 2);
    }

    void escapeAsksForThePage()
    {
        Fixture f;
        QSignalSpy page(f.sidebar.get(), &Sidebar::pageFocusRequested);
        f.tree()->setCurrentIndex(f.at(work));
        QTest::keyClick(f.tree(), Qt::Key_Escape);
        QCOMPARE(page.count(), 1);
    }

    // Shift+F7 opens the row and everything under it; Shift+F8 closes what
    // is under it, then the row itself.
    void subtreeExpansion()
    {
        Fixture f;
        f.tree()->setCurrentIndex(f.at(backend));
        f.tree()->collapse(f.at(work));
        f.sidebar->setFocusedSubtreeExpanded(true);
        QVERIFY(f.expanded(work));
        QVERIFY(f.expanded(fixLogin));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(!f.expanded(holidays));

        f.sidebar->setFocusedSubtreeExpanded(false);
        QVERIFY(f.expanded(backend));
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(reviewMr));
        f.sidebar->setFocusedSubtreeExpanded(false);
        QVERIFY(!f.expanded(backend));
    }

    // The tree takes the focus with the open row current, else the first.
    void focusTree()
    {
        Fixture f;
        f.sidebar->focusTree();
        QCOMPARE(f.tree()->currentIndex(), f.sidebar->model()->index(0, 0));

        Fixture g;
        g.sidebar->setOpen(flights, hotel);
        g.sidebar->focusTree();
        QCOMPARE(g.tree()->currentIndex(), g.at(hotel));
        QVERIFY(g.expanded(flights));
    }

    // A plain double-click on an item asks for its edit once, after the
    // button is let go. Ctrl and Shift double-clicks, and double-clicks on
    // other rows, do not.
    void doubleClickEditsItem()
    {
        Fixture f;
        f.show(pipeline);
        QSignalSpy edit(f.sidebar.get(), &Sidebar::editRequested);
        // What a mouse sends: a press and a release, then a double-click
        // event in place of the second press, and its release.
        const auto doubleClick = [&](const QString &id, Qt::KeyboardModifiers modifiers) {
            const QPoint pos = f.tree()->visualRect(f.at(id)).center();
            QTest::mouseClick(f.tree()->viewport(), Qt::LeftButton, modifiers, pos);
            QTest::mouseDClick(f.tree()->viewport(), Qt::LeftButton, modifiers, pos);
            QCOMPARE(edit.count(), 0);
            QTest::mouseRelease(f.tree()->viewport(), Qt::LeftButton, modifiers, pos);
        };
        doubleClick(pipeline, Qt::NoModifier);
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Item);
        QCOMPARE(edit.first().at(1).toString(), pipeline);
        edit.clear();

        doubleClick(pipeline, Qt::ControlModifier);
        doubleClick(pipeline, Qt::ShiftModifier);
        QCOMPARE(edit.count(), 0);

        // A single click afterwards asks for nothing.
        f.click(pipeline);
        QCOMPARE(edit.count(), 0);

        // A task's double-click expands or collapses it, and edits nothing.
        const bool wasExpanded = f.expanded(fixLogin);
        doubleClick(fixLogin, Qt::NoModifier);
        QCOMPARE(edit.count(), 0);
        QCOMPARE(f.expanded(fixLogin), !wasExpanded);
    }

    // A double-click that collapses a row at the end of the tree scrolls the
    // rows, so another row lies under the mouse when the button is let go.
    // That row gets no double-click.
    void doubleClickCollapseThatScrolls()
    {
        Fixture f;
        f.sidebar->resize(300, 200);
        f.tree()->expandAll();
        QApplication::processEvents();
        QVERIFY(f.tree()->verticalScrollBar()->maximum() > 0);
        f.tree()->scrollToBottom();
        QApplication::processEvents();

        const QPoint pos = f.tree()->visualRect(f.at(flights)).center();
        QVERIFY(f.tree()->viewport()->rect().contains(pos));
        QSignalSpy doubleClicked(f.tree(), &SidebarTree::rowDoubleClicked);
        QTest::mouseClick(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QTest::mouseDClick(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QVERIFY(!f.expanded(flights));
        QApplication::processEvents();
        QVERIFY(f.tree()->indexAt(pos) != f.at(flights));
        QTest::mouseRelease(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QCOMPARE(doubleClicked.count(), 0);
    }

    // A window shortcut on Delete does not take the key from a row.
    void keysWinOverShortcuts()
    {
        Fixture f;
        auto *action = new QAction(QStringLiteral("Delete"), f.sidebar.get());
        action->setShortcut(QKeySequence(Qt::Key_Delete));
        action->setShortcutContext(Qt::WindowShortcut);
        f.sidebar->addAction(action);
        QSignalSpy triggered(action, &QAction::triggered);
        QSignalSpy remove(f.sidebar.get(), &Sidebar::removeRequested);
        f.sidebar->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(f.sidebar.get()));
        f.tree()->setFocus();
        f.tree()->setCurrentIndex(f.at(fixLogin));
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(triggered.count(), 0);
        // On the Inbox the row does not take it, so the shortcut does.
        f.tree()->setCurrentIndex(f.at(kInboxId));
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(triggered.count(), 1);
    }

    // Ctrl+click adds rows of one kind; a row of another kind starts a new
    // selection; Shift+click keeps the rows of the clicked one's kind. A
    // click with Ctrl or Shift opens nothing (decision 0040).
    void selectSeveralOfOneKind()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.show(hotel);
        QCOMPARE(f.tree()->selectionMode(), QAbstractItemView::ExtendedSelection);
        QSignalSpy open(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);

        f.click(hotel);
        f.click(mrPage, Qt::ControlModifier);
        f.click(pipeline, Qt::ControlModifier);
        QCOMPARE(open.count(), 1);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::Item);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{mrPage, pipeline, hotel}));

        // A task: a new selection.
        f.click(fixLogin, Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::Task);
        QCOMPARE(f.sidebar->selectedIds(), QStringList{fixLogin});

        // The range from Fix login to Holidays holds tab groups, items, a
        // project and a group: only the tasks stay.
        f.click(holidays, Qt::ShiftModifier);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{fixLogin, holidays}));

        // The Inbox is selected alone.
        f.click(kInboxId, Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::Inbox);
        QCOMPARE(f.sidebar->selectedIds(), QStringList{kInboxId});
        QCOMPARE(open.count(), 1);
    }

    // The menu of a selected row gets every selected row; the menu of
    // another row gets that row alone.
    void contextMenuOnSelection()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.show(hotel);
        QList<QStringList> calls;
        f.sidebar->setMenuFiller([&](QMenu *, SidebarModel::Kind kind, const QStringList &ids) {
            QCOMPARE(kind, SidebarModel::Kind::Item);
            calls.append(ids);
        });
        f.click(pipeline);
        f.click(mrPage, Qt::ControlModifier);
        f.contextMenu(pipeline);
        f.contextMenu(hotel);
        QCOMPARE(calls, (QList<QStringList>{{mrPage, pipeline}, {hotel}}));
        // The row outside the selection became the selection.
        QCOMPARE(f.sidebar->selectedIds(), QStringList{hotel});
    }

    // The Menu key, Shift+F10 and a context menu event from the keyboard
    // open the menu of the current row, wherever the mouse is.
    void menuKeyOpensMenuOfCurrentRow()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(hotel);
        QList<std::pair<SidebarModel::Kind, QStringList>> calls;
        f.sidebar->setMenuFiller(
            [&](QMenu *, SidebarModel::Kind kind, const QStringList &ids) { calls.append({kind, ids}); });
        f.tree()->setCurrentIndex(f.at(hotel));
        QTest::keyClick(f.tree(), Qt::Key_Menu);
        QTest::keyClick(f.tree(), Qt::Key_F10, Qt::ShiftModifier);
        QContextMenuEvent keyboard(QContextMenuEvent::Keyboard, QPoint(0, 0), f.tree()->mapToGlobal(QPoint(0, 0)));
        QApplication::sendEvent(f.tree(), &keyboard);
        QCOMPARE(calls.size(), 3);
        for (const auto &call : std::as_const(calls)) {
            QCOMPARE(call.first, SidebarModel::Kind::Item);
            QCOMPARE(call.second, QStringList{hotel});
        }
        // F10 alone is not the menu.
        QTest::keyClick(f.tree(), Qt::Key_F10);
        QCOMPARE(calls.size(), 3);
    }

    // Delete acts on every selected row; F2 on the current one.
    void keysOnSelection()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.show(hotel);
        QSignalSpy remove(f.sidebar.get(), &Sidebar::removeRequested);
        QSignalSpy edit(f.sidebar.get(), &Sidebar::editRequested);
        f.click(hotel);
        f.click(mrPage, Qt::ControlModifier);
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QTest::keyClick(f.tree(), Qt::Key_F2);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(remove.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Item);
        QCOMPARE(remove.first().at(1).toStringList(), (QStringList{mrPage, hotel}));
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(1).toString(), mrPage);

        // A current row taken out of the selection is not removed.
        f.click(mrPage, Qt::ControlModifier);
        f.click(hotel, Qt::ControlModifier);
        QVERIFY(f.sidebar->selectedIds().isEmpty());
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QCOMPARE(remove.count(), 1);
    }

    // Collapsing a row takes the rows under it out of the selection.
    void collapseDeselectsRowsUnder()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.show(hotel);
        f.click(hotel);
        f.click(mrPage, Qt::ControlModifier);
        f.click(pipeline, Qt::ControlModifier);
        f.tree()->collapse(f.at(reviewMr));
        QCOMPARE(f.sidebar->selectedIds(), QStringList{hotel});
        // A later Shift+click does not bring them back.
        f.click(hotel, Qt::ShiftModifier);
        QVERIFY(!f.sidebar->selectedIds().contains(mrPage));
        QVERIFY(!f.sidebar->selectedIds().contains(pipeline));
    }

    // A move rebuilds the tree; the selection stays, by id.
    void selectionSurvivesReset()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.show(hotel);
        f.click(mrPage);
        f.click(hotel, Qt::ControlModifier);
        QSignalSpy reset(f.sidebar->model(), &QAbstractItemModel::modelReset);
        f.model.moveTabGroup(flights, fixLogin, 0);
        QVERIFY(reset.count() > 0);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{hotel, mrPage}));
        QCOMPARE(f.sidebar->currentId(), hotel);
    }

    // The drop line shows only while the place under the mouse takes the
    // drop, so a line left from an earlier place does not promise a drop.
    void dropLineOnlyWhereTaken()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(hotel);
        f.show(pipeline);
        const std::unique_ptr<QMimeData> data(f.sidebar->model()->mimeData({f.at(mrPage)}));
        const auto moveTo = [&](const QString &id) {
            const QPoint centre = f.tree()->visualRect(f.at(id)).center();
            QDragMoveEvent move(centre, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(f.tree()->viewport(), &move);
            return move.isAccepted();
        };
        const QPoint start = f.tree()->visualRect(f.at(hotel)).center();
        QDragEnterEvent enter(start, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(f.tree()->viewport(), &enter);
        QVERIFY(moveTo(hotel));
        QVERIFY(f.tree()->showDropIndicator());
        QVERIFY(!moveTo(holidays));   // an item does not go on a task
        QVERIFY(!f.tree()->showDropIndicator());
        QVERIFY(moveTo(flights));
        QVERIFY(f.tree()->showDropIndicator());
        QVERIFY(!moveTo(home));
        QDragLeaveEvent leave;
        QApplication::sendEvent(f.tree()->viewport(), &leave);
        QVERIFY(f.tree()->showDropIndicator());
    }

    void dragAndDropSettings()
    {
        Fixture f;
        QVERIFY(f.tree()->dragEnabled());
        QCOMPARE(f.tree()->dragDropMode(), QAbstractItemView::DragDrop);
        QCOMPARE(f.tree()->defaultDropAction(), Qt::MoveAction);
        QVERIFY(f.tree()->showDropIndicator());
    }

    // A drop on a row of the tree reaches the model, which asks for the move:
    // at the end of a parent, or before a row of the dragged kind.
    void dropOnRowRequestsMove()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(hotel);
        QSignalSpy moves(f.sidebar->model(), &SidebarModel::moveRequested);
        const auto dropOn = [&](const QString &draggedId, const QString &onId) {
            const std::unique_ptr<QMimeData> data(f.sidebar->model()->mimeData({f.at(draggedId)}));
            QVERIFY(data);
            // Qt delivers a drop to the widget that accepted the drag's entry.
            const QPoint centre = f.tree()->visualRect(f.at(onId)).center();
            QDragEnterEvent enter(centre, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(f.tree()->viewport(), &enter);
            QVERIFY(enter.isAccepted());
            QDragMoveEvent move(centre, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(f.tree()->viewport(), &move);
            QVERIFY(move.isAccepted());
            QDropEvent drop(centre, Qt::MoveAction, data.get(), Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(f.tree()->viewport(), &drop);
            // Not accepted: the model removes nothing, and the source neither.
            QVERIFY(!drop.isAccepted());
        };
        const auto expect = [&](SidebarModel::Kind kind, const QString &id, const QString &parentId,
                                const QString &beforeId) {
            QCOMPARE(moves.count(), 1);
            const QList<QVariant> args = moves.takeFirst();
            QCOMPARE(args.at(0).value<SidebarModel::Kind>(), kind);
            QCOMPARE(args.at(1).toString(), id);
            QCOMPARE(args.at(2).toString(), parentId);
            QCOMPARE(args.at(3).toString(), beforeId);
        };

        dropOn(holidays, backend);
        expect(SidebarModel::Kind::Task, holidays, backend, QString());
        dropOn(holidays, fixLogin);
        expect(SidebarModel::Kind::Task, holidays, backend, fixLogin);
        dropOn(mrPage, hotel);
        expect(SidebarModel::Kind::Item, mrPage, flights, hotel);
    }

    // A move rebuilds the tree; expansion and the current row stay. The
    // current row is shown, so its parents open where it now is.
    void expansionSurvivesMove()
    {
        Fixture f;
        f.tree()->collapse(f.at(home));
        f.tree()->expand(f.at(fixLogin));
        f.tree()->expand(f.at(reviewMr));
        f.tree()->setCurrentIndex(f.at(fixLogin));
        QSignalSpy reset(f.sidebar->model(), &QAbstractItemModel::modelReset);

        f.model.moveTabGroup(reviewMr, holidays, 0);
        QVERIFY(reset.count() > 0);
        QCOMPARE(f.at(reviewMr).parent(), f.at(holidays));
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(work));
        QVERIFY(f.expanded(backend));
        QCOMPARE(f.sidebar->currentId(), fixLogin);

        Project project = *f.model.project(backend);
        project.groupId = personal;
        f.model.setProject(project);
        QCOMPARE(f.at(backend).parent(), f.at(personal));
        QVERIFY(f.expanded(backend));
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(reviewMr));
        QCOMPARE(f.sidebar->currentId(), fixLogin);

        // A current row moved under a closed parent opens it.
        f.tree()->setCurrentIndex(f.at(hotel));
        f.model.moveItem(hotel, reviewMr, 0);
        QCOMPARE(f.sidebar->currentId(), hotel);
        QVERIFY(f.expanded(reviewMr));
        QVERIFY(f.expanded(holidays));
        QVERIFY(f.expanded(home));
    }

    // Closing the parents of the current row leaves it current, out of sight.
    // A later reset, such as a change from another computer, keeps them closed.
    void closedParentsOfCurrentRowStayClosed()
    {
        Fixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.show(pipeline);
        f.click(pipeline);
        f.tree()->collapse(f.at(reviewMr));
        QSignalSpy reset(f.sidebar->model(), &QAbstractItemModel::modelReset);

        f.model.moveTabGroup(flights, fixLogin, 0);
        QVERIFY(reset.count() > 0);
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(f.expanded(fixLogin));
        QCOMPARE(f.sidebar->currentId(), pipeline);

        f.tree()->collapse(f.at(fixLogin));
        f.tree()->collapse(f.at(backend));
        f.model.reset(sampleData());
        QVERIFY(!f.expanded(reviewMr));
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(backend));
        QVERIFY(f.sidebar->state().expanded.isEmpty());
        QCOMPARE(f.sidebar->currentId(), pipeline);
        QCoreApplication::processEvents();
        QVERIFY(!f.expanded(backend));

        // A command that shows the row still opens its parents.
        f.sidebar->revealFocused();
        QVERIFY(f.expanded(reviewMr));
    }

    // A click on a focus tab group opens it; on a FocusItem row, opens it at
    // that tab. Enter does the same. Neither opens the item's home.
    void focusRowsOpen()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        QSignalSpy focusOpen(f.sidebar.get(), &Sidebar::focusGroupOpenRequested);
        QSignalSpy tabGroupOpen(f.sidebar.get(), &Sidebar::tabGroupOpenRequested);
        f.clickIndex(f.at(today));
        f.clickIndex(f.focusAt(today, inboxItem));
        f.tree()->setCurrentIndex(f.focusAt(today, mrPage));
        QTest::keyClick(f.tree(), Qt::Key_Return);
        QCOMPARE(focusOpen.count(), 3);
        QCOMPARE(focusOpen.at(0).at(0).toString(), today);
        QVERIFY(focusOpen.at(0).at(1).toString().isEmpty());
        QCOMPARE(focusOpen.at(1).at(0).toString(), today);
        QCOMPARE(focusOpen.at(1).at(1).toString(), inboxItem);
        QCOMPARE(focusOpen.at(2).at(1).toString(), mrPage);
        // The heading opens nothing.
        f.clickIndex(f.at(kFocusId));
        QCOMPARE(focusOpen.count(), 3);
        QCOMPARE(tabGroupOpen.count(), 0);
    }

    // The heading is expanded at first, focus tab groups collapsed, as tab
    // groups are.
    void focusExpansionDefaults()
    {
        FocusFixture f;
        QVERIFY(f.expanded(kFocusId));
        QVERIFY(!f.expanded(today));
        QVERIFY(!f.expanded(later));
    }

    // The menus of the heading and of focus tab groups go to the menu
    // filler; those of FocusItem rows to the focus menu filler, with their
    // focus tab group, or to the menu filler while there is none.
    void focusMenus()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        QList<std::pair<SidebarModel::Kind, QStringList>> calls;
        f.sidebar->setMenuFiller(
            [&](QMenu *, SidebarModel::Kind kind, const QStringList &ids) { calls.append({kind, ids}); });
        f.contextMenuAt(f.at(kFocusId));
        f.contextMenuAt(f.at(today));
        f.contextMenuAt(f.focusAt(today, mrPage));
        QCOMPARE(calls.size(), 3);
        QCOMPARE(calls.at(0).first, SidebarModel::Kind::Focus);
        QCOMPARE(calls.at(0).second, QStringList{kFocusId});
        QCOMPARE(calls.at(1).first, SidebarModel::Kind::FocusGroup);
        QCOMPARE(calls.at(1).second, QStringList{today});
        QCOMPARE(calls.at(2).first, SidebarModel::Kind::FocusItem);
        QCOMPARE(calls.at(2).second, QStringList{mrPage});

        calls.clear();
        QList<std::pair<QStringList, QString>> focusCalls;
        f.sidebar->setFocusMenuFiller(
            [&](QMenu *, SidebarModel::Kind kind, const QStringList &ids, const QString &focusGroupId) {
                QCOMPARE(kind, SidebarModel::Kind::FocusItem);
                focusCalls.append({ids, focusGroupId});
            });
        f.clickIndex(f.focusAt(today, mrPage));
        f.clickIndex(f.focusAt(today, pipeline), Qt::ControlModifier);
        f.contextMenuAt(f.focusAt(today, pipeline));
        QCOMPARE(focusCalls.size(), 1);
        QCOMPARE(focusCalls.first().first, (QStringList{mrPage, pipeline}));
        QCOMPARE(focusCalls.first().second, today);
        // The home row of an item keeps the menu filler.
        f.show(mrPage);
        f.contextMenuAt(f.at(mrPage));
        QCOMPARE(calls.size(), 1);
        QCOMPARE(calls.first().first, SidebarModel::Kind::Item);
        QCOMPARE(calls.first().second, QStringList{mrPage});
        QCOMPARE(focusCalls.size(), 1);
    }

    // Several FocusItem rows are selected only within one focus tab group:
    // a row of another one starts a new selection, as a row of another kind
    // does, and a range keeps only the rows of the clicked one's.
    void selectSeveralFocusItems()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        f.tree()->expand(f.at(later));
        f.clickIndex(f.focusAt(today, mrPage));
        f.clickIndex(f.focusAt(today, pipeline), Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::FocusItem);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{mrPage, pipeline}));
        QCOMPARE(f.sidebar->selectedFocusGroupId(), today);

        f.clickIndex(f.focusAt(later, hotel), Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedIds(), QStringList{hotel});
        QCOMPARE(f.sidebar->selectedFocusGroupId(), later);

        // From Later's row up to Today's first row: only Today's rows stay.
        f.clickIndex(f.focusAt(today, mrPage), Qt::ShiftModifier);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{mrPage, inboxItem, pipeline}));
        QCOMPARE(f.sidebar->selectedFocusGroupId(), today);

        // An item's home row is of another kind.
        f.show(pipeline);
        f.clickIndex(f.at(pipeline), Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::Item);
        QCOMPARE(f.sidebar->selectedIds(), QStringList{pipeline});
        QVERIFY(f.sidebar->selectedFocusGroupId().isEmpty());

        // Focus tab groups are a kind of their own.
        f.clickIndex(f.at(today), Qt::ControlModifier);
        f.clickIndex(f.at(later), Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::FocusGroup);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{today, later}));
        f.clickIndex(f.at(kFocusId), Qt::ControlModifier);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::Focus);
        QCOMPARE(f.sidebar->selectedIds(), QStringList{kFocusId});
    }

    // Delete on FocusItem rows asks to take them out of their focus tab
    // group; F2 and a double-click edit the item. The heading takes no key.
    void focusKeysAndDoubleClick()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        QSignalSpy remove(f.sidebar.get(), &Sidebar::removeRequested);
        QSignalSpy removeFromFocus(f.sidebar.get(), &Sidebar::removeFromFocusRequested);
        QSignalSpy edit(f.sidebar.get(), &Sidebar::editRequested);
        f.clickIndex(f.focusAt(today, mrPage));
        f.clickIndex(f.focusAt(today, inboxItem), Qt::ControlModifier);
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QTest::keyClick(f.tree(), Qt::Key_F2);
        QCOMPARE(remove.count(), 0);
        QCOMPARE(removeFromFocus.count(), 1);
        QCOMPARE(removeFromFocus.first().at(0).toString(), today);
        QCOMPARE(removeFromFocus.first().at(1).toStringList(), (QStringList{mrPage, inboxItem}));
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Item);
        QCOMPARE(edit.first().at(1).toString(), inboxItem);
        edit.clear();

        const QPoint pos = f.tree()->visualRect(f.focusAt(today, pipeline)).center();
        QTest::mouseClick(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QTest::mouseDClick(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QTest::mouseRelease(f.tree()->viewport(), Qt::LeftButton, {}, pos);
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::Item);
        QCOMPARE(edit.first().at(1).toString(), pipeline);
        edit.clear();

        // A focus tab group is removed as other rows are; the heading takes
        // no key.
        f.clickIndex(f.at(later));
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QTest::keyClick(f.tree(), Qt::Key_F2);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(remove.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::FocusGroup);
        QCOMPARE(remove.first().at(1).toStringList(), QStringList{later});
        QCOMPARE(edit.count(), 1);
        QCOMPARE(edit.first().at(0).value<SidebarModel::Kind>(), SidebarModel::Kind::FocusGroup);
        f.clickIndex(f.at(kFocusId));
        QTest::keyClick(f.tree(), Qt::Key_Delete);
        QTest::keyClick(f.tree(), Qt::Key_F2);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(edit.count(), 1);
        QCOMPARE(removeFromFocus.count(), 1);
    }

    // While a focus tab group shows, the tint is on its FocusItem row of the
    // current item, not the item's home row; on the focus tab group's row
    // while it is collapsed, or when no item is current.
    void focusOpenRow()
    {
        FocusFixture f;
        f.show(mrPage);
        f.sidebar->setOpen(today, mrPage);
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.at(today)));
        f.tree()->expand(f.at(today));
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.focusAt(today, mrPage)));
        QCOMPARE(f.sidebar->openRowId(), mrPage);
        f.tree()->collapse(f.at(kFocusId));
        QCOMPARE(f.sidebar->openRowId(), kFocusId);
        f.tree()->expand(f.at(kFocusId));
        f.sidebar->setOpen(today);
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.at(today)));
        // A tab group with the same item: its home row.
        f.sidebar->setOpen(reviewMr, mrPage);
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.at(mrPage)));

        // It follows a reset, and goes to the focus tab group's row when the
        // reference goes.
        f.sidebar->setOpen(today, pipeline);
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.focusAt(today, pipeline)));
        FocusGroup changed = *f.model.focusGroup(today);
        changed.items = {mrPage, inboxItem};
        f.model.setFocusGroup(changed);
        QCOMPARE(f.tree()->openRow(), QPersistentModelIndex(f.at(today)));
    }

    // FocusItem rows stay selected across a reset as themselves, not as the
    // home rows of their items.
    void focusSelectionSurvivesReset()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        f.show(mrPage);
        f.clickIndex(f.focusAt(today, mrPage));
        f.clickIndex(f.focusAt(today, pipeline), Qt::ControlModifier);
        QSignalSpy reset(f.sidebar->model(), &QAbstractItemModel::modelReset);
        f.model.setFocusGroup(focusGroup(QStringLiteral("fg-new"), QStringLiteral("New"), 3, {}));
        QVERIFY(reset.count() > 0);
        QCOMPARE(f.sidebar->selectedKind(), SidebarModel::Kind::FocusItem);
        QCOMPARE(f.sidebar->selectedIds(), (QStringList{mrPage, pipeline}));
        QCOMPARE(f.sidebar->selectedFocusGroupId(), today);
        QCOMPARE(f.tree()->currentIndex(), f.focusAt(today, pipeline));
        QVERIFY(!f.tree()->selectionModel()->isSelected(f.at(mrPage)));
    }

    // An expanded focus tab group draws its rail along its rows, as a tab
    // group does.
    void focusGroupRail()
    {
        FocusFixture f;
        QVERIFY(QTest::qWaitForWindowExposed(f.sidebar.get()));
        f.tree()->expand(f.at(today));
        f.tree()->clearSelection();
        f.tree()->setCurrentIndex(QModelIndex());
        const QColor colour = f.at(today).data(SidebarModel::TabGroupColourRole).value<QColor>();
        QVERIFY(colour.isValid());
        const QImage image = f.tree()->viewport()->grab().toImage();
        const qreal ratio = image.devicePixelRatio();
        const QRect first = f.tree()->visualRect(f.focusAt(today, mrPage));
        const auto railAt = [&](int y) {
            for (int x = 0; x < first.left(); ++x) {
                const QColor pixel(image.pixel(QPoint(qRound(x * ratio), qRound(y * ratio))));
                if (qAbs(pixel.red() - colour.red()) <= 2 && qAbs(pixel.green() - colour.green()) <= 2
                    && qAbs(pixel.blue() - colour.blue()) <= 2)
                    return true;
            }
            return false;
        };
        QVERIFY(railAt(first.top()));
        QVERIFY(railAt(f.tree()->visualRect(f.at(today)).bottom()));
        QVERIFY(!railAt(f.tree()->visualRect(f.at(later)).bottom()));
    }
};

QTEST_MAIN(TestSidebar)
#include "tst_sidebar.moc"
