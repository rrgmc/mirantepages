// Adapted from mirante-core tests/ui/tst_sidebar_model.cpp.
//
// Tests SidebarModel on a model made by hand, shaped like the sample
// workspace: structure and order, hidden and closed tasks, roles, indexes,
// how it follows the model's signals, the Trash row, and drag and drop.
#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DragData.h"
#include "ui/LineIcons.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QAbstractItemModelTester>
#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QMimeData>
#include <QPalette>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <optional>
#include <utility>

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

    // Whether data can be dropped at row under the row with parentId; an
    // empty parentId is the top level.
    bool canDrop(const QMimeData &data, int row, const QString &parentId,
                 Qt::DropAction action = Qt::MoveAction) const
    {
        return sidebar->canDropMimeData(&data, action, row, 0, parentId.isEmpty() ? QModelIndex() : at(parentId));
    }
};

std::unique_ptr<QMimeData> rowData(SidebarModel::Kind kind, const QString &id)
{
    return std::unique_ptr<QMimeData>(dragdata::makeRow({kind, id, {}}));
}

std::unique_ptr<QMimeData> inboxData(const QStringList &entryIds)
{
    return std::unique_ptr<QMimeData>(dragdata::makeInbox(entryIds));
}

using Kind = SidebarModel::Kind;

// The row of a top-level row, such as a group.
int rowOf(const Fixture &f, const QString &id) { return f.at(id).row(); }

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
    void taskSquare();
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
    void trashRow();
    void trashRowFollowsTrashing();
    void trashCountRepaints();
    void dragFlags();
    void mimeDataRoundTrip();
    void dropGroups();
    void dropProjects();
    void dropTasks();
    void dropTabGroups();
    void dropItems();
    void dropInboxEntries();
    void dropRefusals();
    void dropInClosedParts();
    void dropMovesWithBeforeId();
    void dropOnRowGoesBefore();
    void dropSeveralItems();
    void dropSeveralRowsOfEveryKind();
    void mimeDataOfSeveralRows();
    void dropBeforeIdWithHiddenSiblings();
    void dropFilesWithBeforeId();
    void refusedDropEmitsNothing();
};

void TestSidebarModel::initTestCase() { originalPalette = QApplication::palette(); }

// Restored here, so a failed test does not leave its palette behind.
void TestSidebarModel::cleanup() { QApplication::setPalette(originalPalette); }

void TestSidebarModel::structure()
{
    Fixture f;
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kTrashId, work, personal}));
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
    // Tasks are in a medium weight; tab groups and items keep the view's font.
    QCOMPARE(f.at(fixLogin).data(Qt::FontRole).value<QFont>().weight(), QFont::Medium);
    QVERIFY(!f.at(reviewMr).data(Qt::FontRole).isValid());
    QVERIFY(!f.at(mrPage).data(Qt::FontRole).isValid());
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
    QCOMPARE(f.at(upgradeGo).data(Qt::FontRole).value<QFont>().weight(), QFont::Medium);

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
    QCOMPARE(f.at(kTrashId).data(SidebarModel::CountRole).toInt(), 3);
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
    // The same colour for the rail, on tab group rows only.
    QCOMPARE(f.at(reviewMr).data(SidebarModel::TabGroupColourRole).value<QColor>(),
             tints::tabGroupColour(QStringLiteral("blue"), palette));
    for (const QString &id : {fixLogin, mrPage})
        QVERIFY2(!f.at(id).data(SidebarModel::TabGroupColourRole).isValid(), qPrintable(id));
}

// A task with a colour shows a square in it; one without has no icon, and
// the delegate draws its marker.
void TestSidebarModel::taskSquare()
{
    Fixture f;
    QVERIFY(!f.at(fixLogin).data(Qt::DecorationRole).isValid());
    Task task = *f.model.task(fixLogin);
    task.colour = QStringLiteral("#14b8a6");
    f.model.setTask(task);
    const QIcon icon = f.at(fixLogin).data(Qt::DecorationRole).value<QIcon>();
    QVERIFY(isColourDot(icon));
    const QImage image = iconImage(icon);
    QCOMPARE(image.pixelColor(image.width() / 2, image.height() / 2).rgb(), QColor(task.colour).rgb());
    // A square: its corner is filled further out than a dot's would be.
    const QImage dot = iconImage(colourDot(QColor(task.colour)));
    const int corner = image.width() * 30 / 100;
    QVERIFY(image.pixelColor(corner, corner).alpha() > dot.pixelColor(corner, corner).alpha());
    // An invalid colour shows none.
    task.colour = QStringLiteral("teal");
    f.model.setTask(task);
    QVERIFY(!f.at(fixLogin).data(Qt::DecorationRole).isValid());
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
    // The tooltip shows the title, and says the kind is unknown.
    const QString tip = f.at(video).data(Qt::ToolTipRole).toString();
    QVERIFY(tip.startsWith(f.at(video).data(Qt::DisplayRole).toString() + QLatin1Char('\n')));
    QVERIFY(tip.contains(QStringLiteral("video")));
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
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kTrashId, personal}));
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
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kTrashId, work, personal}));
}

// The Trash row: after the Inbox, with the number of projects and tasks in
// the trash. The trashed project, its task and the trashed task make three.
void TestSidebarModel::trashRow()
{
    Fixture f;
    const QModelIndex trash = f.at(kTrashId);
    QVERIFY(trash.isValid());
    QCOMPARE(trash.row(), 1);
    QVERIFY(!trash.parent().isValid());
    QCOMPARE(trash.data(SidebarModel::KindRole).toInt(), int(Kind::Trash));
    QCOMPARE(trash.data(SidebarModel::IdRole).toString(), kTrashId);
    QCOMPARE(trash.data().toString(), QStringLiteral("Trash"));
    QCOMPARE(trash.data(SidebarModel::CountRole).toInt(), 3);
    QVERIFY(!trash.data(Qt::ToolTipRole).toString().isEmpty());
    const QImage icon = iconImage(trash.data(Qt::DecorationRole).value<QIcon>());
    QVERIFY(!icon.isNull());
    QCOMPARE(icon, iconImage(lineIcon(QStringLiteral("trash"))));
    QVERIFY(!trash.data(SidebarModel::ClosedRole).toBool());
    QCOMPARE(f.sidebar->rowCount(trash), 0);
    QVERIFY(f.sidebar->flags(trash) & Qt::ItemNeverHasChildren);
    QVERIFY(!(f.sidebar->flags(trash) & Qt::ItemIsDragEnabled));
    QVERIFY(!(f.sidebar->flags(trash) & Qt::ItemIsDropEnabled));
}

// The row goes when the trash is empty and comes back when something is
// trashed, with the count following.
void TestSidebarModel::trashRowFollowsTrashing()
{
    Fixture f;
    Project old = *f.model.project(oldProject);
    old.trashedAt.clear();
    f.model.setProject(old);
    QCOMPARE(f.at(kTrashId).data(SidebarModel::CountRole).toInt(), 1);
    QVERIFY(f.at(oldProject).isValid());

    Task trashed = *f.model.task(trashedTask);
    trashed.trashedAt.clear();
    f.model.setTask(trashed);
    QVERIFY(!f.at(kTrashId).isValid());
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, work, personal}));

    Task fix = *f.model.task(fixLogin);
    fix.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
    f.model.setTask(fix);
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kTrashId, work, personal}));
    QCOMPARE(f.at(kTrashId).data(SidebarModel::CountRole).toInt(), 1);
    QVERIFY(!f.at(fixLogin).isValid());

    // Trashing a project counts it and its task.
    Project front = *f.model.project(frontend);
    front.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
    f.model.setProject(front);
    QCOMPARE(f.at(kTrashId).data(SidebarModel::CountRole).toInt(), 3);

    f.model.removeTask(fixLogin);
    f.model.removeProject(frontend);
    QVERIFY(!f.at(kTrashId).isValid());
}

// Deleting a trashed task for good keeps every row, so only the Trash row is
// repainted with its new count.
void TestSidebarModel::trashCountRepaints()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    f.model.removeTask(ghost);
    QCOMPARE(reset.count(), 0);
    bool sawTrash = false;
    for (const QList<QVariant> &args : changed)
        sawTrash = sawTrash || args.at(0).value<QModelIndex>() == f.at(kTrashId);
    QVERIFY(sawTrash);
    QCOMPARE(f.at(kTrashId).data(SidebarModel::CountRole).toInt(), 2);
}

void TestSidebarModel::dragFlags()
{
    Fixture f;
    for (const QString &id : {work, backend, fixLogin, reviewMr, mrPage})
        QVERIFY2(f.sidebar->flags(f.at(id)) & Qt::ItemIsDragEnabled, qPrintable(id));
    for (const QString &id : {kInboxId, kTrashId})
        QVERIFY2(!(f.sidebar->flags(f.at(id)) & Qt::ItemIsDragEnabled), qPrintable(id));
    // Every row but the Inbox and the Trash takes drops on it; the top level
    // takes groups.
    for (const QString &id : {work, backend, fixLogin, reviewMr, mrPage})
        QVERIFY2(f.sidebar->flags(f.at(id)) & Qt::ItemIsDropEnabled, qPrintable(id));
    for (const QString &id : {kInboxId, kTrashId})
        QVERIFY2(!(f.sidebar->flags(f.at(id)) & Qt::ItemIsDropEnabled), qPrintable(id));
    QVERIFY(f.sidebar->flags({}) & Qt::ItemIsDropEnabled);
    QCOMPARE(f.sidebar->supportedDragActions(), Qt::MoveAction);
    QCOMPARE(f.sidebar->supportedDropActions(), Qt::MoveAction);
    QCOMPARE(f.sidebar->mimeTypes(), (QStringList{dragdata::rowMimeType(), dragdata::inboxMimeType()}));
}

// mimeData() writes the first draggable row; the Inbox and the Trash give none.
void TestSidebarModel::mimeDataRoundTrip()
{
    Fixture f;
    const std::pair<QString, Kind> rows[] = {{work, Kind::Group},    {backend, Kind::Project},
                                             {fixLogin, Kind::Task}, {reviewMr, Kind::TabGroup},
                                             {pipeline, Kind::Item}};
    for (const auto &[id, kind] : rows) {
        const std::unique_ptr<QMimeData> data(f.sidebar->mimeData({f.at(id)}));
        QVERIFY2(data, qPrintable(id));
        const std::optional<dragdata::Row> row = dragdata::readRow(data.get());
        QVERIFY2(row, qPrintable(id));
        QCOMPARE(row->kind, kind);
        QCOMPARE(row->id, id);
    }
    const std::unique_ptr<QMimeData> first(f.sidebar->mimeData({f.at(kInboxId), f.at(docs), f.at(readme)}));
    QVERIFY(first);
    QCOMPARE(dragdata::readRow(first.get())->id, docs);
    QVERIFY(!f.sidebar->mimeData({f.at(kInboxId)}));
    QVERIFY(!f.sidebar->mimeData({f.at(kTrashId)}));
    QVERIFY(!f.sidebar->mimeData({}));
}

// Groups go between groups only, after the Inbox and the Trash.
void TestSidebarModel::dropGroups()
{
    Fixture f;
    const auto data = rowData(Kind::Group, personal);
    QVERIFY(f.canDrop(*data, rowOf(f, work), {}));      // before Work
    QVERIFY(f.canDrop(*data, -1, {}));                  // on the empty space: at the end
    QVERIFY(!f.canDrop(*data, 0, {}));                  // before the Inbox
    QVERIFY(!f.canDrop(*data, 1, {}));                  // before the Trash
    QVERIFY(f.canDrop(*data, -1, work));                // on a group: before it
    QVERIFY(!f.canDrop(*data, 0, work));                // among projects
    QVERIFY(!f.canDrop(*data, -1, backend));
    const auto workData = rowData(Kind::Group, work);
    QVERIFY(f.canDrop(*workData, 4, {}));               // after Personal: the end
}

void TestSidebarModel::dropProjects()
{
    Fixture f;
    const auto data = rowData(Kind::Project, backend);
    QVERIFY(f.canDrop(*data, -1, personal));            // on a group: at its end
    QVERIFY(f.canDrop(*data, 0, personal));             // between projects of another group
    QVERIFY(f.canDrop(*data, 1, personal));
    QVERIFY(f.canDrop(*data, -1, home));                // on a project: before it
    QVERIFY(!f.canDrop(*data, -1, frontend));           // on the next one: in place
    QVERIFY(!f.canDrop(*data, -1, {}));
    QVERIFY(!f.canDrop(*data, rowOf(f, personal), {})); // between groups
    QVERIFY(!f.canDrop(*data, 0, frontend));            // among tasks
}

void TestSidebarModel::dropTasks()
{
    Fixture f;
    const auto data = rowData(Kind::Task, fixLogin);
    QVERIFY(f.canDrop(*data, -1, home));                // on a project: at its end
    QVERIFY(f.canDrop(*data, 0, home));                 // between tasks of another project
    QVERIFY(f.canDrop(*data, -1, backend));             // its own project: to the end
    QVERIFY(!f.canDrop(*data, -1, work));               // on a group
    QVERIFY(!f.canDrop(*data, 0, work));                // among projects
    QVERIFY(f.canDrop(*data, -1, holidays));            // on a task: before it
    QVERIFY(!f.canDrop(*data, -1, reviewMr));           // on a tab group
    QVERIFY(!f.canDrop(*data, 0, holidays));            // among tab groups
}

void TestSidebarModel::dropTabGroups()
{
    Fixture f;
    const auto data = rowData(Kind::TabGroup, reviewMr);
    QVERIFY(f.canDrop(*data, -1, holidays));            // on a task: at its end
    QVERIFY(f.canDrop(*data, 0, holidays));             // between tab groups of another task
    QVERIFY(f.canDrop(*data, 1, holidays));
    QVERIFY(f.canDrop(*data, 0, addCache));             // a task without tab groups
    QVERIFY(f.canDrop(*data, -1, flights));             // on a tab group: before it
    QVERIFY(!f.canDrop(*data, -1, docs));               // on the next one: in place
    QVERIFY(!f.canDrop(*data, -1, hotel));              // on an item
    QVERIFY(!f.canDrop(*data, 0, flights));             // among items
    QVERIFY(!f.canDrop(*data, -1, home));               // on a project
}

void TestSidebarModel::dropItems()
{
    Fixture f;
    const auto data = rowData(Kind::Item, mrPage);
    QVERIFY(f.canDrop(*data, -1, flights));             // on a tab group: at its end
    QVERIFY(f.canDrop(*data, 1, flights));              // between items of another tab group
    QVERIFY(f.canDrop(*data, 3, flights));
    QVERIFY(f.canDrop(*data, -1, reviewMr));            // its own tab group: to the end
    QVERIFY(f.canDrop(*data, -1, hotel));               // on an item: before it
    QVERIFY(!f.canDrop(*data, -1, pipeline));           // on the next one: in place
    QVERIFY(!f.canDrop(*data, -1, holidays));           // on a task
    QVERIFY(!f.canDrop(*data, 0, holidays));            // among tab groups
}

void TestSidebarModel::dropInboxEntries()
{
    Fixture f;
    const auto data = inboxData({QStringLiteral("e-1"), QStringLiteral("e-2")});
    QVERIFY(f.canDrop(*data, -1, flights));             // on a tab group: at its end
    QVERIFY(f.canDrop(*data, 0, flights));              // between items of a tab group
    QVERIFY(f.canDrop(*data, 3, flights));
    QVERIFY(f.canDrop(*data, -1, hotel));               // on an item: before it
    QVERIFY(!f.canDrop(*data, -1, work));               // on a group
    QVERIFY(!f.canDrop(*data, -1, holidays));           // on a task
    QVERIFY(!f.canDrop(*data, 0, holidays));
    QVERIFY(!f.canDrop(*data, -1, {}));
    QVERIFY(!f.canDrop(*data, -1, kInboxId));
    QVERIFY(!f.canDrop(*inboxData({}), -1, flights));   // no entries
}

void TestSidebarModel::dropRefusals()
{
    Fixture f;
    // On the Inbox and the Trash rows, whatever is dragged.
    const std::pair<Kind, QString> dragged[] = {{Kind::Group, personal}, {Kind::Project, backend},
                                                {Kind::Task, fixLogin},  {Kind::TabGroup, reviewMr},
                                                {Kind::Item, mrPage}};
    for (const auto &[kind, id] : dragged) {
        const auto data = rowData(kind, id);
        QVERIFY2(!f.canDrop(*data, -1, kInboxId), qPrintable(id));
        QVERIFY2(!f.canDrop(*data, -1, kTrashId), qPrintable(id));
        // On the row itself and on its own children.
        QVERIFY2(!f.canDrop(*data, -1, id), qPrintable(id));
        if (f.sidebar->rowCount(f.at(id)) > 0) {
            const QString child = f.sidebar->index(0, 0, f.at(id)).data(SidebarModel::IdRole).toString();
            QVERIFY2(!f.canDrop(*data, -1, child), qPrintable(id));
            QVERIFY2(!f.canDrop(*data, 0, id), qPrintable(id));
        }
    }
    QVERIFY(!f.canDrop(*inboxData({QStringLiteral("e-1")}), -1, kTrashId));

    // Just above or just below the dragged row, which would leave it in place.
    const auto task = rowData(Kind::Task, addCache);
    QVERIFY(!f.canDrop(*task, 1, backend));
    QVERIFY(!f.canDrop(*task, 2, backend));
    QVERIFY(f.canDrop(*task, 0, backend));

    // Only a move; a damaged or stale drag; a kind that does not match the row.
    QVERIFY(!f.canDrop(*task, 0, backend, Qt::CopyAction));
    QVERIFY(!f.canDrop(*rowData(Kind::Task, QStringLiteral("t-none")), -1, home));
    QVERIFY(!f.canDrop(*rowData(Kind::Task, reviewMr), -1, home));
    QVERIFY(!f.canDrop(*rowData(Kind::Inbox, kInboxId), -1, {}));
    QVERIFY(!f.canDrop(*rowData(Kind::Trash, kTrashId), -1, {}));
    QVERIFY(!f.canDrop(*rowData(Kind::Task, trashedTask), -1, home));   // not in the tree
    QMimeData empty;
    QVERIFY(!f.canDrop(empty, -1, flights));
    QVERIFY(!f.sidebar->canDropMimeData(nullptr, Qt::MoveAction, -1, 0, f.at(flights)));
}

// Done and archived tasks, dimmed, take drops as active ones do.
void TestSidebarModel::dropInClosedParts()
{
    Fixture f;
    f.sidebar->setShowClosedTasks(true);
    QVERIFY(f.canDrop(*rowData(Kind::TabGroup, reviewMr), -1, upgradeGo));
    QVERIFY(f.canDrop(*rowData(Kind::Item, mrPage), -1, notes));
    QVERIFY(f.canDrop(*rowData(Kind::Item, mrPage), 0, archive));
    QVERIFY(f.canDrop(*inboxData({QStringLiteral("e-1")}), -1, notes));
    QVERIFY(f.canDrop(*rowData(Kind::Task, upgradeGo), -1, home));
    QVERIFY(f.canDrop(*rowData(Kind::Item, changelog), -1, flights));
}

void TestSidebarModel::dropMovesWithBeforeId()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    const auto drop = [&](Kind kind, const QString &id, int row, const QString &parentId) {
        const auto data = rowData(kind, id);
        // Returns false, so the view removes nothing.
        return f.sidebar->dropMimeData(data.get(), Qt::MoveAction, row, 0,
                                       parentId.isEmpty() ? QModelIndex() : f.at(parentId));
    };
    struct Expected {
        Kind kind;
        QString id;
        int row;
        QString parentId;
        QString beforeId;
    };
    const Expected cases[] = {
        {Kind::Group, personal, rowOf(f, work), QString(), work},
        {Kind::Group, work, -1, QString(), QString()},
        {Kind::Project, home, 1, work, frontend},
        {Kind::Project, home, -1, work, QString()},
        {Kind::Task, holidays, 0, backend, fixLogin},
        {Kind::Task, addCache, 0, backend, fixLogin},
        {Kind::Task, fixLogin, -1, frontend, QString()},
        {Kind::TabGroup, flights, 1, fixLogin, docs},
        {Kind::TabGroup, docs, 0, fixLogin, reviewMr},
        {Kind::TabGroup, reviewMr, -1, addCache, QString()},
        {Kind::Item, hotel, 1, reviewMr, pipeline},
        {Kind::Item, airline, 3, flights, QString()},
        {Kind::Item, mrPage, -1, flights, QString()},
    };
    for (const Expected &e : cases) {
        QVERIFY2(!drop(e.kind, e.id, e.row, e.parentId), qPrintable(e.id));
        QCOMPARE(moves.count(), 1);
        const QList<QVariant> args = moves.takeFirst();
        QCOMPARE(args.at(0).value<Kind>(), e.kind);
        QCOMPARE(args.at(1).toString(), e.id);
        QCOMPARE(args.at(2).toString(), e.parentId);
        QCOMPARE(args.at(3).toString(), e.beforeId);
    }
    QCOMPARE(files.count(), 0);
}

// A drop on a row of the dragged kind asks for the place before that row,
// in that row's parent.
void TestSidebarModel::dropOnRowGoesBefore()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    struct Expected {
        Kind kind;
        QString id;
        QString onId;
        QString parentId;
    };
    const Expected cases[] = {
        {Kind::Group, personal, work, QString()},
        {Kind::Project, home, frontend, work},
        {Kind::Task, holidays, addCache, backend},
        {Kind::TabGroup, flights, docs, fixLogin},
        {Kind::Item, hotel, pipeline, reviewMr},
        {Kind::Item, mrPage, airline, flights},
    };
    for (const Expected &e : cases) {
        const auto data = rowData(e.kind, e.id);
        QVERIFY2(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, -1, 0, f.at(e.onId)), qPrintable(e.id));
        QCOMPARE(moves.count(), 1);
        const QList<QVariant> args = moves.takeFirst();
        QCOMPARE(args.at(0).value<Kind>(), e.kind);
        QCOMPARE(args.at(1).toString(), e.id);
        QCOMPARE(args.at(2).toString(), e.parentId);
        QCOMPARE(args.at(3).toString(), e.onId);
    }

    // Inbox entries on an item go before it.
    const QStringList entries{QStringLiteral("e-1")};
    QVERIFY(!f.sidebar->dropMimeData(inboxData(entries).get(), Qt::MoveAction, -1, 0, f.at(hotel)));
    QCOMPARE(files.count(), 1);
    QCOMPARE(files.first().at(0).toStringList(), entries);
    QCOMPARE(files.first().at(1).toString(), flights);
    QCOMPARE(files.first().at(2).toString(), hotel);

    // On the row itself, or on the next one, which would leave it in place.
    QVERIFY(!f.sidebar->dropMimeData(rowData(Kind::Task, fixLogin).get(), Qt::MoveAction, -1, 0, f.at(fixLogin)));
    QVERIFY(!f.sidebar->dropMimeData(rowData(Kind::Task, fixLogin).get(), Qt::MoveAction, -1, 0, f.at(addCache)));
    QCOMPARE(moves.count(), 0);
}

// Several items, the selected tabs of a strip, each go before the same row,
// in their order.
void TestSidebarModel::dropSeveralItems()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    const std::unique_ptr<QMimeData> data(dragdata::makeRow({Kind::Item, mrPage, {pipeline}}));
    QVERIFY(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, -1, 0, f.at(hotel)));
    QCOMPARE(moves.count(), 2);
    for (int i = 0; i < 2; ++i) {
        QCOMPARE(moves.at(i).at(0).value<Kind>(), Kind::Item);
        QCOMPARE(moves.at(i).at(1).toString(), i == 0 ? mrPage : pipeline);
        QCOMPARE(moves.at(i).at(2).toString(), flights);
        QCOMPARE(moves.at(i).at(3).toString(), hotel);
    }
    moves.clear();
    QVERIFY(f.sidebar->canDropMimeData(data.get(), Qt::MoveAction, -1, 0, f.at(flights)));

}

// Several selected rows of any kind each go before the same row, in their
// order (decision 0040).
void TestSidebarModel::dropSeveralRowsOfEveryKind()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    const auto expect = [&](Kind kind, const QStringList &ids, const QString &parentId, const QString &beforeId) {
        QCOMPARE(moves.count(), ids.size());
        for (int i = 0; i < ids.size(); ++i) {
            QCOMPARE(moves.at(i).at(0).value<Kind>(), kind);
            QCOMPARE(moves.at(i).at(1).toString(), ids.at(i));
            QCOMPARE(moves.at(i).at(2).toString(), parentId);
            QCOMPARE(moves.at(i).at(3).toString(), beforeId);
        }
        moves.clear();
    };

    // Tasks from two projects, at the end of one.
    const std::unique_ptr<QMimeData> tasks(dragdata::makeRow({Kind::Task, holidays, {addCache}}));
    QVERIFY(!f.sidebar->dropMimeData(tasks.get(), Qt::MoveAction, -1, 0, f.at(frontend)));
    expect(Kind::Task, {holidays, addCache}, frontend, QString());

    // Tab groups before another one.
    const std::unique_ptr<QMimeData> tabGroups(dragdata::makeRow({Kind::TabGroup, flights, {docs}}));
    QVERIFY(!f.sidebar->dropMimeData(tabGroups.get(), Qt::MoveAction, -1, 0, f.at(reviewMr)));
    expect(Kind::TabGroup, {flights, docs}, fixLogin, reviewMr);

    // Projects and groups.
    const std::unique_ptr<QMimeData> projects(dragdata::makeRow({Kind::Project, home, {frontend}}));
    QVERIFY(!f.sidebar->dropMimeData(projects.get(), Qt::MoveAction, -1, 0, f.at(backend)));
    expect(Kind::Project, {home, frontend}, work, backend);
    const std::unique_ptr<QMimeData> groups(dragdata::makeRow({Kind::Group, personal, {work}}));
    QVERIFY(!f.sidebar->dropMimeData(groups.get(), Qt::MoveAction, -1, 0, QModelIndex()));
    expect(Kind::Group, {personal, work}, QString(), QString());

    // Just below the first of several rows gathers them there: Holidays goes
    // after Fix login, before the next row that is not dragged.
    const std::unique_ptr<QMimeData> gather(dragdata::makeRow({Kind::Task, fixLogin, {holidays}}));
    QVERIFY(f.sidebar->canDropMimeData(gather.get(), Qt::MoveAction, 1, 0, f.at(backend)));
    QVERIFY(!f.sidebar->dropMimeData(gather.get(), Qt::MoveAction, 1, 0, f.at(backend)));
    expect(Kind::Task, {fixLogin, holidays}, backend, addCache);

    // Just above the first of them keeps their order.
    QVERIFY(!f.sidebar->dropMimeData(gather.get(), Qt::MoveAction, 0, 0, f.at(backend)));
    expect(Kind::Task, {fixLogin, holidays}, backend, addCache);

    // Still refused: on the first row, under a row of the wrong kind.
    QVERIFY(!f.sidebar->canDropMimeData(tasks.get(), Qt::MoveAction, -1, 0, f.at(holidays)));
    QVERIFY(!f.sidebar->canDropMimeData(tasks.get(), Qt::MoveAction, -1, 0, f.at(work)));
    QCOMPARE(moves.count(), 0);
}

// The drag of several rows holds those of the first one's kind, in the
// tree's order, whatever order the view gives them in.
void TestSidebarModel::mimeDataOfSeveralRows()
{
    Fixture f;
    const std::unique_ptr<QMimeData> data(
        f.sidebar->mimeData({f.at(holidays), f.at(fixLogin), f.at(reviewMr), f.at(addCache), f.at(fixLogin)}));
    QVERIFY(data);
    const std::optional<dragdata::Row> row = dragdata::readRow(data.get());
    QVERIFY(row);
    QCOMPARE(row->kind, Kind::Task);
    QCOMPARE(row->id, fixLogin);
    QCOMPARE(row->more, (QStringList{addCache, holidays}));

    // The Inbox and the Trash are not dragged.
    const std::unique_ptr<QMimeData> items(f.sidebar->mimeData({f.at(kInboxId), f.at(hotel), f.at(mrPage)}));
    QVERIFY(items);
    QCOMPARE(dragdata::readRow(items.get())->ids(), (QStringList{mrPage, hotel}));
    QVERIFY(!f.sidebar->mimeData({f.at(kInboxId)}));
}

// beforeId names a row, not a place: done and archived tasks hidden between
// the visible ones are siblings too.
void TestSidebarModel::dropBeforeIdWithHiddenSiblings()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    const auto data = rowData(Kind::Task, holidays);
    // Hidden: Upgrade Go and Old migration come after Add cache.
    QCOMPARE(childIds(*f.sidebar, f.at(backend)), (QStringList{fixLogin, addCache}));
    f.sidebar->dropMimeData(data.get(), Qt::MoveAction, 1, 0, f.at(backend));
    f.sidebar->dropMimeData(data.get(), Qt::MoveAction, 2, 0, f.at(backend));
    QCOMPARE(moves.count(), 2);
    QCOMPARE(moves.at(0).at(3).toString(), addCache);
    QCOMPARE(moves.at(1).at(3).toString(), QString());   // after them all

    f.sidebar->setShowClosedTasks(true);
    QCOMPARE(childIds(*f.sidebar, f.at(backend)), (QStringList{fixLogin, addCache, upgradeGo, oldMigration}));
    f.sidebar->dropMimeData(data.get(), Qt::MoveAction, 2, 0, f.at(backend));
    QCOMPARE(moves.count(), 3);
    QCOMPARE(moves.at(2).at(2).toString(), backend);
    QCOMPARE(moves.at(2).at(3).toString(), upgradeGo);
}

void TestSidebarModel::dropFilesWithBeforeId()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    const QStringList entries{QStringLiteral("e-2"), QStringLiteral("e-1")};
    const auto data = inboxData(entries);

    QVERIFY(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, -1, 0, f.at(flights)));
    QVERIFY(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, 1, 0, f.at(flights)));
    QVERIFY(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, 3, 0, f.at(flights)));
    QCOMPARE(files.count(), 3);
    QCOMPARE(files.at(0).at(0).toStringList(), entries);
    QCOMPARE(files.at(0).at(1).toString(), flights);
    QCOMPARE(files.at(0).at(2).toString(), QString());
    QCOMPARE(files.at(1).at(2).toString(), hotel);
    QCOMPARE(files.at(2).at(2).toString(), QString());
    QCOMPARE(moves.count(), 0);
}

void TestSidebarModel::refusedDropEmitsNothing()
{
    Fixture f;
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    QVERIFY(!f.sidebar->dropMimeData(rowData(Kind::Task, fixLogin).get(), Qt::MoveAction, -1, 0, f.at(work)));
    QVERIFY(!f.sidebar->dropMimeData(rowData(Kind::Task, fixLogin).get(), Qt::CopyAction, -1, 0, f.at(home)));
    QVERIFY(!f.sidebar->dropMimeData(inboxData({QStringLiteral("e-1")}).get(), Qt::MoveAction, -1, 0,
                                     f.at(kInboxId)));
    QCOMPARE(moves.count(), 0);
    QCOMPARE(files.count(), 0);
}

QTEST_MAIN(TestSidebarModel)
#include "tst_sidebar_model.moc"
