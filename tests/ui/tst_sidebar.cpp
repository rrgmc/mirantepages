// Tests the Sidebar widget on a model made by hand: opening by click and by
// Enter, branch arrows, the filter button, expansion and its state across
// resets, the expand and collapse buttons, the name label, reveal, and the
// colours in light and dark palettes.
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QLabel>
#include <QPalette>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

#include <memory>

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

    Fixture()
    {
        model.reset(sampleData());
        sidebar = std::make_unique<Sidebar>(model, kinds);
        sidebar->resize(300, 600);
        sidebar->show();
    }

    SidebarTree *tree() const { return sidebar->tree(); }
    QModelIndex at(const QString &id) const { return sidebar->model()->indexOf(id); }
    bool expanded(const QString &id) const { return tree()->isExpanded(at(id)); }

    // Shows a row by expanding its parents, without the sidebar's reveal().
    void show(const QString &id)
    {
        for (QModelIndex parent = at(id).parent(); parent.isValid(); parent = parent.parent())
            tree()->expand(parent);
    }

    void click(const QString &id)
    {
        const QRect rect = tree()->visualRect(at(id));
        QVERIFY(rect.isValid());
        QTest::mouseClick(tree()->viewport(), Qt::LeftButton, {}, rect.center());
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
    // the tasks first, then the projects. Groups are left as they are.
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

        collapse->click();
        QVERIFY(!f.expanded(fixLogin));
        QVERIFY(!f.expanded(holidays));
        QVERIFY(f.expanded(backend));
        collapse->click();
        QVERIFY(!f.expanded(backend));
        QVERIFY(!f.expanded(home));
        QVERIFY(f.expanded(work));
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

    void nameLabelFollowsModel()
    {
        Fixture f;
        auto *name = f.sidebar->findChild<QLabel *>(QStringLiteral("workspaceName"));
        QVERIFY(name);
        QCOMPARE(name->text(), QStringLiteral("Sample workspace"));
        QVERIFY(name->font().bold());

        WorkspaceInfo info = f.model.workspace();
        info.name = QStringLiteral("Renamed");
        f.model.setWorkspace(info);
        QCOMPARE(name->text(), QStringLiteral("Renamed"));

        f.model.reset(sampleData(QStringLiteral("Other")));
        QCOMPARE(name->text(), QStringLiteral("Other"));

        // A workspace without a name.
        f.model.reset(sampleData(QString()));
        QCOMPARE(name->text(), QStringLiteral("Untitled workspace"));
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
};

QTEST_MAIN(TestSidebar)
#include "tst_sidebar.moc"
