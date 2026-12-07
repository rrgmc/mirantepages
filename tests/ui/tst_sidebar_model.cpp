// Adapted from mirante-core tests/ui/tst_sidebar_model.cpp.
//
// Tests SidebarModel on a model made by hand, shaped like the sample
// workspace: structure and order, hidden and closed tasks, roles, indexes,
// and how it follows the model's signals.
#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/LineIcons.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QAbstractItemModelTester>
#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QPalette>
#include <QSignalSpy>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

const QString work = QStringLiteral("g-work");
const QString personal = QStringLiteral("g-personal");
const QString backend = QStringLiteral("p-backend");
const QString frontend = QStringLiteral("p-frontend");
const QString oldProject = QStringLiteral("p-old");          // in the trash
const QString home = QStringLiteral("p-home");
const QString fixLogin = QStringLiteral("t-fix-login");      // order 0
const QString addCache = QStringLiteral("t-add-cache");      // order 1, no tab groups
const QString upgradeGo = QStringLiteral("t-upgrade-go");    // done
const QString oldMigration = QStringLiteral("t-old-migration");  // archived
const QString trashedTask = QStringLiteral("t-trashed");     // in the trash
const QString ghost = QStringLiteral("t-ghost");             // in a trashed project
const QString redesign = QStringLiteral("t-redesign");
const QString holidays = QStringLiteral("t-holidays");
const QString reviewMr = QStringLiteral("tg-review-mr");     // blue, two items
const QString docs = QStringLiteral("tg-docs");              // green, one item
const QString notes = QStringLiteral("tg-notes");            // in the done task
const QString archive = QStringLiteral("tg-archive");        // in the archived task
const QString figma = QStringLiteral("tg-figma");            // an unknown colour
const QString flights = QStringLiteral("tg-flights");        // red, three items
const QString mrPage = QStringLiteral("i-mr-page");
const QString pipeline = QStringLiteral("i-pipeline");
const QString readme = QStringLiteral("i-readme");
const QString changelog = QStringLiteral("i-changelog");
const QString oldNotes = QStringLiteral("i-old-notes");
const QString figmaPage = QStringLiteral("i-figma");
const QString airline = QStringLiteral("i-airline");
const QString hotel = QStringLiteral("i-hotel");
const QString video = QStringLiteral("i-video");             // a kind no build knows

Item item(const QString &id, const QString &kind, const QString &title)
{
    Item i;
    i.id = id;
    i.kind = kind;
    i.title = title;
    i.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
    return i;
}

TabGroup tabGroup(const QString &id, const QString &name, const QString &colour, std::vector<Item> items)
{
    TabGroup g;
    g.id = id;
    g.name = name;
    g.colour = colour;
    g.items = std::move(items);
    return g;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          TaskState state = TaskState::Active, std::vector<TabGroup> tabGroups = {})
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

// Two groups, a trashed project and task, done and archived tasks, and several
// tab groups with items, as in the sample workspace.
ModelData sampleData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("w-sample");
    data.workspace.name = QStringLiteral("Sample workspace");

    Group w;
    w.id = work;
    w.name = QStringLiteral("Work");
    w.order = 0;
    w.colour = QStringLiteral("#3b82f6");
    Group p;
    p.id = personal;
    p.name = QStringLiteral("Personal");
    p.order = 1;   // no colour: a palette colour by id
    // Stored in the wrong order, so the sorting shows.
    data.groups = {p, w};

    const auto project = [](const QString &id, const QString &groupId, const QString &name, int order) {
        Project pr;
        pr.id = id;
        pr.groupId = groupId;
        pr.name = name;
        pr.order = order;
        return pr;
    };
    Project old = project(oldProject, work, QStringLiteral("Old"), 2);
    old.trashedAt = QStringLiteral("2026-11-01T00:00:00Z");
    data.projects = {project(frontend, work, QStringLiteral("Frontend"), 1), old,
                     project(backend, work, QStringLiteral("Backend"), 0),
                     project(home, personal, QStringLiteral("Home"), 0)};

    Task trashed = task(trashedTask, backend, QStringLiteral("Trashed"), 5);
    trashed.trashedAt = QStringLiteral("2026-11-02T00:00:00Z");
    data.tasks = {
        task(addCache, backend, QStringLiteral("Add cache"), 1),
        task(fixLogin, backend, QStringLiteral("Fix login"), 0, TaskState::Active,
             {tabGroup(reviewMr, QStringLiteral("Review MR"), QStringLiteral("blue"),
                       {item(mrPage, QStringLiteral("web"), QStringLiteral("MR 13500")),
                        item(pipeline, QStringLiteral("web"), QStringLiteral("Pipeline"))}),
              tabGroup(docs, QStringLiteral("Docs"), QStringLiteral("green"),
                       {item(readme, QStringLiteral("markdown"), QStringLiteral("Readme"))})}),
        task(upgradeGo, backend, QStringLiteral("Upgrade Go"), 2, TaskState::Done,
             {tabGroup(notes, QStringLiteral("Notes"), QStringLiteral("yellow"),
                       {item(changelog, QStringLiteral("web"), QStringLiteral("Changelog"))})}),
        task(oldMigration, backend, QStringLiteral("Old migration"), 3, TaskState::Archived,
             {tabGroup(archive, QStringLiteral("Archive"), QStringLiteral("grey"),
                       {item(oldNotes, QStringLiteral("markdown"), QStringLiteral("Old notes"))})}),
        trashed,
        task(ghost, oldProject, QStringLiteral("Ghost"), 0),
        task(redesign, frontend, QStringLiteral("Redesign"), 0, TaskState::Active,
             {tabGroup(figma, QStringLiteral("Figma"), QStringLiteral("magenta"),
                       {item(figmaPage, QStringLiteral("web"), QStringLiteral("Figma"))})}),
        task(holidays, home, QStringLiteral("Holidays"), 0, TaskState::Active,
             {tabGroup(flights, QStringLiteral("Flights"), QStringLiteral("red"),
                       {item(airline, QStringLiteral("web"), QStringLiteral("Airline")),
                        item(hotel, QStringLiteral("web"), QStringLiteral("Hotel")),
                        item(video, QStringLiteral("video"), QStringLiteral("Video"))})}),
    };

    for (const QString &id : {QStringLiteral("e-1"), QStringLiteral("e-2")}) {
        InboxEntry entry;
        entry.id = id;
        entry.item = item(QStringLiteral("i-") + id, QStringLiteral("web"), id);
        data.inbox.push_back(entry);
    }
    return data;
}

QStringList childIds(const SidebarModel &model, const QModelIndex &parent)
{
    QStringList ids;
    for (int row = 0; row < model.rowCount(parent); ++row)
        ids << model.index(row, 0, parent).data(SidebarModel::IdRole).toString();
    return ids;
}

QImage iconImage(const QIcon &icon)
{
    return icon.pixmap(QSize(32, 32), 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
}

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
    palette.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Base, QColor(0x28, 0x28, 0x28));
    palette.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    return palette;
}

// The model, the sidebar model over it, and a tester that checks every change.
struct Fixture {
    Model model;
    KindRegistry kinds;
    std::unique_ptr<SidebarModel> sidebar;
    std::unique_ptr<QAbstractItemModelTester> tester;

    Fixture()
    {
        model.reset(sampleData());
        sidebar = std::make_unique<SidebarModel>(model, kinds);
        tester = std::make_unique<QAbstractItemModelTester>(
            sidebar.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    QModelIndex at(const QString &id) const { return sidebar->indexOf(id); }
};

} // namespace

class TestSidebarModel : public QObject {
    Q_OBJECT

    QPalette originalPalette;

private slots:
    void initTestCase();
    void cleanup();
    void structure();
    void hidesTrashedAndClosed();
    void showsClosedTasks();
    void groupColours();
    void counts();
    void tabGroupDot();
    void tabGroupDotFollowsDarkPalette();
    void itemRoles();
    void unknownKindIcon();
    void duplicateIdsShowTheirOwnRows();
    void indexOfEveryKind();
    void sameShapeChangeRepaints();
    void newTabGroupResets();
    void groupChangeRepaintsProjects();
    void inboxCountFollowsEntries();
    void modelResetResets();
    void testerThroughChanges();
};

void TestSidebarModel::initTestCase() { originalPalette = QApplication::palette(); }

// Restored here, so a failed test does not leave its palette behind.
void TestSidebarModel::cleanup() { QApplication::setPalette(originalPalette); }

void TestSidebarModel::structure()
{
    Fixture f;
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, work, personal}));
    const QModelIndex inbox = f.sidebar->index(0, 0);
    QCOMPARE(inbox.data(SidebarModel::KindRole).toInt(), int(SidebarModel::Kind::Inbox));
    QCOMPARE(inbox.data().toString(), QStringLiteral("Inbox"));
    QCOMPARE(f.sidebar->rowCount(inbox), 0);
    QVERIFY(f.sidebar->flags(inbox) & Qt::ItemNeverHasChildren);

    QCOMPARE(childIds(*f.sidebar, f.at(work)), (QStringList{backend, frontend}));
    QCOMPARE(childIds(*f.sidebar, f.at(backend)), (QStringList{fixLogin, addCache}));
    // Tab groups and items keep their stored order.
    QCOMPARE(childIds(*f.sidebar, f.at(fixLogin)), (QStringList{reviewMr, docs}));
    QCOMPARE(childIds(*f.sidebar, f.at(reviewMr)), (QStringList{mrPage, pipeline}));
    QCOMPARE(childIds(*f.sidebar, f.at(flights)), (QStringList{airline, hotel, video}));
    QCOMPARE(f.sidebar->rowCount(f.at(mrPage)), 0);

    const auto kindOf = [&](const QString &id) { return f.at(id).data(SidebarModel::KindRole).toInt(); };
    QCOMPARE(kindOf(work), int(SidebarModel::Kind::Group));
    QCOMPARE(kindOf(backend), int(SidebarModel::Kind::Project));
    QCOMPARE(kindOf(fixLogin), int(SidebarModel::Kind::Task));
    QCOMPARE(kindOf(reviewMr), int(SidebarModel::Kind::TabGroup));
    QCOMPARE(kindOf(mrPage), int(SidebarModel::Kind::Item));

    QCOMPARE(f.at(work).data().toString(), QStringLiteral("Work"));
    QCOMPARE(f.at(backend).data().toString(), QStringLiteral("Backend"));
    QCOMPARE(f.at(fixLogin).data().toString(), QStringLiteral("Fix login"));
    QCOMPARE(f.at(reviewMr).data().toString(), QStringLiteral("Review MR"));
    QCOMPARE(f.at(mrPage).data().toString(), QStringLiteral("MR 13500"));
    QVERIFY(f.at(work).data(Qt::FontRole).value<QFont>().bold());
}

void TestSidebarModel::hidesTrashedAndClosed()
{
    Fixture f;
    QVERIFY(!f.sidebar->showClosedTasks());
    for (const QString &id : {oldProject, ghost, trashedTask, upgradeGo, oldMigration, notes, changelog})
        QVERIFY2(!f.at(id).isValid(), qPrintable(id));
    for (const QString &id : {fixLogin, reviewMr, mrPage})
        QVERIFY(!f.at(id).data(SidebarModel::ClosedRole).toBool());
}

void TestSidebarModel::showsClosedTasks()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    f.sidebar->setShowClosedTasks(true);
    QVERIFY(f.sidebar->showClosedTasks());
    QCOMPARE(reset.count(), 1);
    QCOMPARE(childIds(*f.sidebar, f.at(backend)), (QStringList{fixLogin, addCache, upgradeGo, oldMigration}));
    // Trashed entries stay hidden.
    QVERIFY(!f.at(trashedTask).isValid());
    QVERIFY(!f.at(oldProject).isValid());

    for (const QString &id : {upgradeGo, notes, changelog, oldMigration, archive, oldNotes})
        QVERIFY2(f.at(id).data(SidebarModel::ClosedRole).toBool(), qPrintable(id));
    for (const QString &id : {work, backend, fixLogin, reviewMr, mrPage, kInboxId})
        QVERIFY2(!f.at(id).data(SidebarModel::ClosedRole).toBool(), qPrintable(id));
    QVERIFY(f.at(upgradeGo).data(Qt::FontRole).value<QFont>().strikeOut());
    QVERIFY(f.at(oldMigration).data(Qt::FontRole).value<QFont>().italic());

    f.sidebar->setShowClosedTasks(false);
    QCOMPARE(reset.count(), 2);
    QVERIFY(!f.at(upgradeGo).isValid());
}

void TestSidebarModel::groupColours()
{
    Fixture f;
    const QColor workColour(QStringLiteral("#3b82f6"));
    const QColor personalColour(groupcolours::fallback(personal));
    QCOMPARE(f.at(work).data(SidebarModel::GroupColourRole).value<QColor>(), workColour);
    QCOMPARE(f.at(personal).data(SidebarModel::GroupColourRole).value<QColor>(), personalColour);
    QCOMPARE(f.at(backend).data(SidebarModel::GroupColourRole).value<QColor>(), workColour);
    QCOMPARE(f.at(home).data(SidebarModel::GroupColourRole).value<QColor>(), personalColour);
    QVERIFY(!f.at(fixLogin).data(SidebarModel::GroupColourRole).isValid());
}

void TestSidebarModel::counts()
{
    Fixture f;
    QCOMPARE(f.at(kInboxId).data(SidebarModel::CountRole).toInt(), 2);
    QCOMPARE(f.at(reviewMr).data(SidebarModel::CountRole).toInt(), 2);
    QCOMPARE(f.at(docs).data(SidebarModel::CountRole).toInt(), 1);
    QCOMPARE(f.at(flights).data(SidebarModel::CountRole).toInt(), 3);
    for (const QString &id : {work, backend, fixLogin, mrPage})
        QVERIFY2(!f.at(id).data(SidebarModel::CountRole).isValid(), qPrintable(id));
}

void TestSidebarModel::tabGroupDot()
{
    Fixture f;
    const auto centre = [&](const QString &id) {
        const QImage image = iconImage(f.at(id).data(Qt::DecorationRole).value<QIcon>());
        return image.pixelColor(image.width() / 2, image.height() / 2).rgb();
    };
    const QPalette palette = QApplication::palette();
    QCOMPARE(centre(reviewMr), tints::tabGroupColour(QStringLiteral("blue"), palette).rgb());
    QCOMPARE(centre(flights), tints::tabGroupColour(QStringLiteral("red"), palette).rgb());
    // An unknown colour name shows grey.
    QCOMPARE(centre(figma), tints::tabGroupColour(QStringLiteral("grey"), palette).rgb());
}

void TestSidebarModel::tabGroupDotFollowsDarkPalette()
{
    Fixture f;
    const auto centre = [&] {
        const QImage image = iconImage(f.at(reviewMr).data(Qt::DecorationRole).value<QIcon>());
        return image.pixelColor(image.width() / 2, image.height() / 2).rgb();
    };
    const QRgb lightDot = centre();
    QApplication::setPalette(darkPalette());
    const QRgb darkDot = centre();
    QCOMPARE(darkDot, QColor(tabgroupcolours::hex(QStringLiteral("blue"), true)).rgb());
    QVERIFY(darkDot != lightDot);
}

void TestSidebarModel::itemRoles()
{
    Fixture f;
    const QModelIndex page = f.at(pipeline);
    QCOMPARE(page.data(SidebarModel::TaskIdRole).toString(), fixLogin);
    QCOMPARE(page.data(SidebarModel::TabGroupIdRole).toString(), reviewMr);
    QCOMPARE(f.at(reviewMr).data(SidebarModel::TaskIdRole).toString(), fixLogin);
    QCOMPARE(f.at(reviewMr).data(SidebarModel::TabGroupIdRole).toString(), reviewMr);
    QCOMPARE(f.at(fixLogin).data(SidebarModel::TaskIdRole).toString(), fixLogin);
    QVERIFY(!f.at(fixLogin).data(SidebarModel::TabGroupIdRole).isValid());
    QVERIFY(!f.at(backend).data(SidebarModel::TaskIdRole).isValid());
    QCOMPARE(f.at(kInboxId).data(SidebarModel::IdRole).toString(), kInboxId);
}

// The kinds are not registered here, so every item shows the unknown icon. A
// registered kind's icon is tested with the window, where the kinds exist.
void TestSidebarModel::unknownKindIcon()
{
    Fixture f;
    const QImage unknown = iconImage(lineIcon(QStringLiteral("unknown")));
    QVERIFY(!unknown.isNull());
    QCOMPARE(iconImage(f.at(video).data(Qt::DecorationRole).value<QIcon>()), unknown);
    QCOMPARE(iconImage(f.at(kInboxId).data(Qt::DecorationRole).value<QIcon>()),
             iconImage(lineIcon(QStringLiteral("inbox"))));
    QVERIFY(f.at(video).data(Qt::ToolTipRole).toString().contains(QStringLiteral("video")));
}

// An id held twice: each row shows its own tab group or item, not the first
// that the model finds by id.
void TestSidebarModel::duplicateIdsShowTheirOwnRows()
{
    Fixture f;
    ModelData data = sampleData();
    for (Task &t : data.tasks) {
        if (t.id == fixLogin)
            t.tabGroups[1].items.push_back(item(mrPage, QStringLiteral("web"), QStringLiteral("Duplicate page")));
        if (t.id == holidays)
            t.tabGroups.push_back(tabGroup(reviewMr, QStringLiteral("Duplicate group"), QStringLiteral("cyan"), {}));
    }
    f.model.reset(data);

    QCOMPARE(childIds(*f.sidebar, f.at(docs)), (QStringList{readme, mrPage}));
    QCOMPARE(f.sidebar->index(1, 0, f.at(docs)).data().toString(), QStringLiteral("Duplicate page"));
    QCOMPARE(f.sidebar->index(0, 0, f.at(reviewMr)).data().toString(), QStringLiteral("MR 13500"));

    QCOMPARE(childIds(*f.sidebar, f.at(holidays)), (QStringList{flights, reviewMr}));
    const QModelIndex duplicate = f.sidebar->index(1, 0, f.at(holidays));
    QCOMPARE(duplicate.data().toString(), QStringLiteral("Duplicate group"));
    QCOMPARE(duplicate.data(SidebarModel::CountRole).toInt(), 0);
    QCOMPARE(f.at(reviewMr).data().toString(), QStringLiteral("Review MR"));
    QCOMPARE(f.at(reviewMr).data(SidebarModel::CountRole).toInt(), 2);
}

void TestSidebarModel::indexOfEveryKind()
{
    Fixture f;
    for (const QString &id : {kInboxId, work, backend, fixLogin, reviewMr, mrPage, video}) {
        const QModelIndex index = f.at(id);
        QVERIFY2(index.isValid(), qPrintable(id));
        QCOMPARE(index.data(SidebarModel::IdRole).toString(), id);
        QCOMPARE(f.sidebar->index(index.row(), 0, index.parent()), index);
    }
    QVERIFY(!f.at(QStringLiteral("no-such-id")).isValid());
    QVERIFY(!f.at(QString()).isValid());
}

void TestSidebarModel::sameShapeChangeRepaints()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    TabGroup renamed = *f.model.tabGroup(reviewMr);
    renamed.name = QStringLiteral("Review MR 13500");
    f.model.setTabGroup(fixLogin, renamed);
    QCOMPARE(reset.count(), 0);
    QVERIFY(changed.count() > 0);
    bool sawTabGroup = false;
    for (const QList<QVariant> &args : changed)
        sawTabGroup = sawTabGroup || args.at(0).value<QModelIndex>() == f.at(reviewMr);
    QVERIFY(sawTabGroup);
    QCOMPARE(f.at(reviewMr).data().toString(), QStringLiteral("Review MR 13500"));
}

void TestSidebarModel::newTabGroupResets()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    f.model.setTabGroup(addCache, tabGroup(QStringLiteral("tg-new"), QStringLiteral("New"), QStringLiteral("cyan"),
                                           {item(QStringLiteral("i-new"), QStringLiteral("web"), QStringLiteral("New"))}));
    QCOMPARE(reset.count(), 1);
    QCOMPARE(childIds(*f.sidebar, f.at(addCache)), QStringList{QStringLiteral("tg-new")});
    QCOMPARE(childIds(*f.sidebar, f.at(QStringLiteral("tg-new"))), QStringList{QStringLiteral("i-new")});

    // Closing a task while closed tasks are hidden removes its rows.
    Task closed = *f.model.task(addCache);
    closed.state = TaskState::Done;
    f.model.setTask(closed);
    QCOMPARE(reset.count(), 2);
    QVERIFY(!f.at(addCache).isValid());
}

void TestSidebarModel::groupChangeRepaintsProjects()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    Group group = *f.model.group(work);
    group.colour = QStringLiteral("#ef4444");
    f.model.setGroup(group);
    QCOMPARE(reset.count(), 0);
    bool sawGroup = false;
    bool sawProjects = false;
    for (const QList<QVariant> &args : changed) {
        const QModelIndex from = args.at(0).value<QModelIndex>();
        const QModelIndex to = args.at(1).value<QModelIndex>();
        sawGroup = sawGroup || from == f.at(work);
        sawProjects = sawProjects || (from == f.at(backend) && to == f.at(frontend));
    }
    QVERIFY(sawGroup);
    QVERIFY(sawProjects);
    QCOMPARE(f.at(backend).data(SidebarModel::GroupColourRole).value<QColor>(), QColor(QStringLiteral("#ef4444")));
}

void TestSidebarModel::inboxCountFollowsEntries()
{
    Fixture f;
    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    InboxEntry entry;
    entry.id = QStringLiteral("e-3");
    entry.item = item(QStringLiteral("i-e-3"), QStringLiteral("web"), QStringLiteral("Third"));
    f.model.setInboxEntry(entry);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.first().at(0).value<QModelIndex>(), f.at(kInboxId));
    QCOMPARE(f.at(kInboxId).data(SidebarModel::CountRole).toInt(), 3);
    f.model.removeInboxEntry(QStringLiteral("e-1"));
    QCOMPARE(f.at(kInboxId).data(SidebarModel::CountRole).toInt(), 2);
}

void TestSidebarModel::modelResetResets()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    ModelData data = sampleData();
    data.groups.pop_back();   // the work group
    f.model.reset(data);
    QCOMPARE(reset.count(), 1);
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, personal}));
}

// The tester stays attached through every kind of change.
void TestSidebarModel::testerThroughChanges()
{
    Fixture f;
    f.sidebar->setShowClosedTasks(true);
    Task task = *f.model.task(fixLogin);
    task.title = QStringLiteral("Fix the login");
    f.model.setTask(task);
    f.model.removeTask(redesign);
    f.model.removeProject(home);
    f.model.removeGroup(personal);
    f.sidebar->setShowClosedTasks(false);
    f.model.reset(sampleData());
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, work, personal}));
}

QTEST_MAIN(TestSidebarModel)
#include "tst_sidebar_model.moc"
