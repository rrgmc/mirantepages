// Adapted from mirante-core tests/ui/tst_sidebar_model.cpp.
//
// Tests SidebarModel on a model made by hand, shaped like the sample
// workspace: structure and order, hidden and closed tasks, roles, indexes,
// how it follows the model's signals, the Trash row, the Focus section, and
// drag and drop.
#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DragData.h"
#include "ui/LineIcons.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QTextDocumentFragment>
#include <QAbstractItemModelTester>
#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QMimeData>
#include <QPalette>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>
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

const QString today = QStringLiteral("fg-today");   // order 0: mrPage, i-e-1, airline; a missing id
const QString later = QStringLiteral("fg-later");   // order 1: airline (hidden: Today holds it), hotel
const QString inboxItem = QStringLiteral("i-e-1");   // the item of the Inbox entry e-1
const QString otherInboxItem = QStringLiteral("i-e-2");

FocusGroup focusGroup(const QString &id, const QString &name, const QString &colour, int order,
                      const QStringList &items)
{
    FocusGroup g;
    g.id = id;
    g.name = name;
    g.colour = colour;
    g.order = order;
    g.items = items;
    return g;
}

// The sample with two focus tab groups, stored in the wrong order.
ModelData focusData()
{
    ModelData data = sampleData();
    data.focusGroups = {
        focusGroup(later, QStringLiteral("Later"), QStringLiteral("cyan"), 1, {airline, hotel}),
        focusGroup(today, QStringLiteral("Today"), QStringLiteral("purple"), 0,
                   {mrPage, QStringLiteral("i-missing"), inboxItem, airline}),
    };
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

    explicit Fixture(ModelData data = sampleData())
    {
        model.reset(std::move(data));
        sidebar = std::make_unique<SidebarModel>(model, kinds);
        tester = std::make_unique<QAbstractItemModelTester>(
            sidebar.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    QModelIndex at(const QString &id) const { return sidebar->indexOf(id); }
    QModelIndex focusAt(const QString &focusGroupId, const QString &itemId) const
    {
        return sidebar->indexOfFocusItem(focusGroupId, itemId);
    }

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

// FocusItem rows of a focus tab group, as the sidebar drags them.
std::unique_ptr<QMimeData> focusItemData(const QString &focusGroupId, const QStringList &itemIds)
{
    return std::unique_ptr<QMimeData>(
        dragdata::makeRow({SidebarModel::Kind::FocusItem, itemIds.first(), itemIds.mid(1), focusGroupId}));
}

std::unique_ptr<QMimeData> itemData(const QStringList &itemIds)
{
    return std::unique_ptr<QMimeData>(dragdata::makeRow({SidebarModel::Kind::Item, itemIds.first(), itemIds.mid(1)}));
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
    void itemToolTipShowsAddress();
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
    void favoritesRow();
    void recentRow();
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
    void focusHeadingAlwaysShown();
    void focusRows();
    void focusHiddenReferences();
    void focusFollowsChanges();
    void focusMarker();
    void focusDragFlags();
    void focusMimeData();
    void dropFocusGroups();
    void dropItemsOnFocus();
    void dropFocusItems();
    void dropRefusedOnFocus();
};

void TestSidebarModel::initTestCase() { originalPalette = QApplication::palette(); }

// Restored here, so a failed test does not leave its palette behind.
void TestSidebarModel::cleanup() { QApplication::setPalette(originalPalette); }

void TestSidebarModel::structure()
{
    Fixture f;
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kTrashId, kFocusId, work, personal}));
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
    // The tooltip shows the title, and says the kind is unknown, as plain
    // text made into rich text, so a title is never read as markup.
    const QString tip =
        QTextDocumentFragment::fromHtml(f.at(video).data(Qt::ToolTipRole).toString()).toPlainText();
    QVERIFY(tip.startsWith(f.at(video).data(Qt::DisplayRole).toString() + QLatin1Char('\n')));
    QVERIFY(tip.contains(QStringLiteral("video")));
}

// The tooltip of an item row, in its home and in Focus, shows the saved
// address on the second line. An item without an address has only its title,
// and a title that is the address is not repeated.
void TestSidebarModel::itemToolTipShowsAddress()
{
    const QString address = QStringLiteral("https://git.example.com/mr/13500?tab=changes&view=<b>all</b>");
    Fixture f(focusData());
    registerKinds(f.kinds);
    const auto lines = [](const QModelIndex &index) {
        return QTextDocumentFragment::fromHtml(index.data(Qt::ToolTipRole).toString())
            .toPlainText()
            .split(QLatin1Char('\n'));
    };

    Item page = *f.model.item(mrPage);
    page.config = {{QStringLiteral("url"), address}};
    f.model.setItem(reviewMr, page);
    const QStringList homeLines = lines(f.at(mrPage));
    QCOMPARE(homeLines.size(), 3);   // the last line names the focus tab group
    QCOMPARE(homeLines.at(0), QStringLiteral("MR 13500"));
    QCOMPARE(homeLines.at(1), address);
    QCOMPARE(lines(f.focusAt(today, mrPage)), (QStringList{QStringLiteral("MR 13500"), address}));

    page.title = address;
    f.model.setItem(reviewMr, page);
    QCOMPARE(lines(f.focusAt(today, mrPage)), QStringList{address});

    // A long address is whole, in lines that fit a screen.
    const QString longAddress = QStringLiteral("https://git.example.com/") + QString(250, QLatin1Char('a'));
    page.title = QStringLiteral("MR 13500");
    page.config = {{QStringLiteral("url"), longAddress}};
    f.model.setItem(reviewMr, page);
    QStringList broken = lines(f.focusAt(today, mrPage));
    QCOMPARE(broken.takeFirst(), QStringLiteral("MR 13500"));
    QCOMPARE(broken.size(), 3);
    QCOMPARE(broken.join(QString()), longAddress);

    page.config = {};
    f.model.setItem(reviewMr, page);
    QCOMPARE(lines(f.focusAt(today, mrPage)), QStringList{QStringLiteral("MR 13500")});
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
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kTrashId, kFocusId, personal}));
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
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kTrashId, kFocusId, work, personal}));
}

// The Trash row: after the Inbox and Favorites, with the number of projects and tasks in
// the trash. The trashed project, its task and the trashed task make three.
void TestSidebarModel::trashRow()
{
    Fixture f;
    const QModelIndex trash = f.at(kTrashId);
    QVERIFY(trash.isValid());
    QCOMPARE(trash.row(), 3);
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

// The Recent row: after Favorites, always, with no number.
void TestSidebarModel::recentRow()
{
    Fixture f;
    const QModelIndex recent = f.at(kRecentId);
    QVERIFY(recent.isValid());
    QCOMPARE(recent.row(), 2);
    QCOMPARE(recent.data(SidebarModel::KindRole).toInt(), int(Kind::Recent));
    QCOMPARE(recent.data().toString(), QStringLiteral("Recent"));
    QVERIFY(!recent.data(SidebarModel::CountRole).isValid());
    QCOMPARE(iconImage(recent.data(Qt::DecorationRole).value<QIcon>()), iconImage(lineIcon(QStringLiteral("recent"))));
    QVERIFY(f.sidebar->flags(recent) & Qt::ItemNeverHasChildren);
    QVERIFY(!(f.sidebar->flags(recent) & Qt::ItemIsDragEnabled));
    QVERIFY(!(f.sidebar->flags(recent) & Qt::ItemIsDropEnabled));
}

// The Favorites row: after the Inbox, always, with the number of favorite
// items not in the trash, which follows changes of the items.
void TestSidebarModel::favoritesRow()
{
    Fixture f;
    const QModelIndex favorites = f.at(kFavoritesId);
    QVERIFY(favorites.isValid());
    QCOMPARE(favorites.row(), 1);
    QCOMPARE(favorites.data(SidebarModel::KindRole).toInt(), int(Kind::Favorites));
    QCOMPARE(favorites.data().toString(), QStringLiteral("Favorites"));
    QCOMPARE(favorites.data(SidebarModel::CountRole).toInt(), 0);
    QCOMPARE(iconImage(favorites.data(Qt::DecorationRole).value<QIcon>()), iconImage(lineIcon(QStringLiteral("star"))));
    QVERIFY(f.sidebar->flags(favorites) & Qt::ItemNeverHasChildren);
    QVERIFY(!(f.sidebar->flags(favorites) & Qt::ItemIsDragEnabled));
    QVERIFY(!(f.sidebar->flags(favorites) & Qt::ItemIsDropEnabled));

    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    Item page = *f.model.item(mrPage);
    page.favorite = true;
    f.model.setItem(reviewMr, page);
    QCOMPARE(f.at(kFavoritesId).data(SidebarModel::CountRole).toInt(), 1);
    const bool repainted = std::any_of(changed.begin(), changed.end(), [&](const QList<QVariant> &args) {
        return args.at(0).toModelIndex() == f.at(kFavoritesId);
    });
    QVERIFY(repainted);

    // An item of a task in the trash is not counted.
    Task fix = *f.model.task(fixLogin);
    fix.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
    f.model.setTask(fix);
    QCOMPARE(f.at(kFavoritesId).data(SidebarModel::CountRole).toInt(), 0);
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
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kFocusId, work, personal}));

    Task fix = *f.model.task(fixLogin);
    fix.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
    f.model.setTask(fix);
    QCOMPARE(childIds(*f.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kTrashId, kFocusId, work, personal}));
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

// Groups go between groups only, after the Inbox, the Trash and the Focus
// heading.
void TestSidebarModel::dropGroups()
{
    Fixture f;
    const auto data = rowData(Kind::Group, personal);
    QVERIFY(f.canDrop(*data, rowOf(f, work), {}));      // before Work
    QVERIFY(f.canDrop(*data, -1, {}));                  // on the empty space: at the end
    QVERIFY(!f.canDrop(*data, 0, {}));                  // before the Inbox
    QVERIFY(!f.canDrop(*data, 1, {}));                  // before Favorites
    QVERIFY(!f.canDrop(*data, 2, {}));                  // before Recent
    QVERIFY(!f.canDrop(*data, 3, {}));                  // before the Trash
    QVERIFY(!f.canDrop(*data, 4, {}));                  // before the Focus heading
    QVERIFY(!f.canDrop(*data, -1, kFocusId));           // on it
    QVERIFY(f.canDrop(*data, -1, work));                // on a group: before it
    QVERIFY(!f.canDrop(*data, 0, work));                // among projects
    QVERIFY(!f.canDrop(*data, -1, backend));
    const auto workData = rowData(Kind::Group, work);
    QVERIFY(f.canDrop(*workData, 7, {}));               // after Personal: the end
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

// The Focus heading shows after the Inbox and the Trash, before the groups,
// even without a focus tab group, so a first one can be made from its menu.
void TestSidebarModel::focusHeadingAlwaysShown()
{
    Fixture f;
    const QModelIndex focus = f.at(kFocusId);
    QVERIFY(focus.isValid());
    QCOMPARE(focus.row(), 4);
    QVERIFY(!focus.parent().isValid());
    QCOMPARE(focus.data(SidebarModel::KindRole).toInt(), int(Kind::Focus));
    QCOMPARE(focus.data().toString(), QStringLiteral("Focus"));
    QVERIFY(focus.data(Qt::FontRole).value<QFont>().bold());
    QVERIFY(!focus.data(SidebarModel::CountRole).isValid());
    QVERIFY(!focus.data(Qt::DecorationRole).isValid());
    QCOMPARE(f.sidebar->rowCount(focus), 0);

    // Without the Trash, it follows the Inbox.
    Fixture restored(focusData());
    Project old = *restored.model.project(oldProject);
    old.trashedAt.clear();
    restored.model.setProject(old);
    Task trashed = *restored.model.task(trashedTask);
    trashed.trashedAt.clear();
    restored.model.setTask(trashed);
    QCOMPARE(childIds(*restored.sidebar, {}), (QStringList{kInboxId, kFavoritesId, kRecentId, kFocusId, work, personal}));
}

void TestSidebarModel::focusRows()
{
    Fixture f(focusData());
    // Focus tab groups in order, each with its visible references in tab order.
    QCOMPARE(childIds(*f.sidebar, f.at(kFocusId)), (QStringList{today, later}));
    QCOMPARE(childIds(*f.sidebar, f.at(today)), (QStringList{mrPage, inboxItem, airline}));
    QCOMPARE(childIds(*f.sidebar, f.at(later)), QStringList{hotel});

    const QModelIndex group = f.at(today);
    QCOMPARE(group.parent(), f.at(kFocusId));
    QCOMPARE(group.data(SidebarModel::KindRole).toInt(), int(Kind::FocusGroup));
    QCOMPARE(group.data().toString(), QStringLiteral("Today"));
    QCOMPARE(group.data(SidebarModel::FocusGroupIdRole).toString(), today);
    QCOMPARE(group.data(SidebarModel::CountRole).toInt(), 3);
    QCOMPARE(f.at(later).data(SidebarModel::CountRole).toInt(), 1);
    QCOMPARE(group.data(Qt::ToolTipRole).toString(), QStringLiteral("3 tabs"));
    // The colour as a tab group's: the dot and the rail.
    const QColor purple = tints::tabGroupColour(QStringLiteral("purple"), QApplication::palette());
    QCOMPARE(group.data(SidebarModel::TabGroupColourRole).value<QColor>(), purple);
    const QImage dot = iconImage(group.data(Qt::DecorationRole).value<QIcon>());
    QCOMPARE(dot.pixelColor(dot.width() / 2, dot.height() / 2).rgb(), purple.rgb());
    QVERIFY(!group.data(SidebarModel::TaskIdRole).isValid());
    QVERIFY(!group.data(SidebarModel::TabGroupIdRole).isValid());

    // A FocusItem row: its id is the item's, it names its focus tab group,
    // and it shows its item as the home row does.
    const QModelIndex reference = f.focusAt(today, mrPage);
    QVERIFY(reference.isValid());
    QCOMPARE(reference.parent(), group);
    QCOMPARE(reference.row(), 0);
    QCOMPARE(reference.data(SidebarModel::KindRole).toInt(), int(Kind::FocusItem));
    QCOMPARE(reference.data(SidebarModel::IdRole).toString(), mrPage);
    QCOMPARE(reference.data(SidebarModel::FocusGroupIdRole).toString(), today);
    QCOMPARE(reference.data().toString(), QStringLiteral("MR 13500"));
    // Its tooltip is the home row's, without the focus tab group the row sits under.
    QVERIFY(reference.data(Qt::ToolTipRole).toString().contains(QStringLiteral("13500")));
    QVERIFY(!reference.data(Qt::ToolTipRole).toString().contains(QStringLiteral("›")));
    QVERIFY(!reference.data(Qt::DecorationRole).value<QIcon>().isNull());
    QVERIFY(!reference.data(SidebarModel::CountRole).isValid());
    QCOMPARE(f.sidebar->rowCount(reference), 0);
    // An Inbox entry's item shows too.
    QCOMPARE(f.focusAt(today, inboxItem).data().toString(), QStringLiteral("e-1"));

    // indexOf() keeps finding the home row of an item, and finds focus tab
    // groups by id; indexOfFocusItem() finds the other row.
    QCOMPARE(f.at(mrPage).data(SidebarModel::KindRole).toInt(), int(Kind::Item));
    QCOMPARE(f.at(mrPage).parent(), f.at(reviewMr));
    QCOMPARE(f.at(later).data(SidebarModel::KindRole).toInt(), int(Kind::FocusGroup));
    QVERIFY(!f.at(inboxItem).isValid());
    QVERIFY(!f.focusAt(later, mrPage).isValid());
    QVERIFY(!f.focusAt(QString(), mrPage).isValid());
    QVERIFY(!f.focusAt(today, QStringLiteral("i-missing")).isValid());
    for (const QModelIndex &index : {group, reference, f.focusAt(later, hotel)})
        QCOMPARE(f.sidebar->index(index.row(), 0, index.parent()), index);
}

// References whose item is gone, whose task is in the trash, or that an
// earlier focus tab group holds, show no row.
void TestSidebarModel::focusHiddenReferences()
{
    Fixture f(focusData());
    QVERIFY(!f.focusAt(today, QStringLiteral("i-missing")).isValid());
    QVERIFY(!f.focusAt(later, airline).isValid());
    QVERIFY(f.focusAt(today, airline).isValid());

    // Today after Later: Later's reference shows instead.
    FocusGroup moved = *f.model.focusGroup(today);
    moved.order = 2;
    f.model.setFocusGroup(moved);
    QCOMPARE(childIds(*f.sidebar, f.at(kFocusId)), (QStringList{later, today}));
    QCOMPARE(childIds(*f.sidebar, f.at(later)), (QStringList{airline, hotel}));
    QCOMPARE(childIds(*f.sidebar, f.at(today)), (QStringList{mrPage, inboxItem}));

    // Holidays to the trash hides its items, and back again shows them.
    Task trip = *f.model.task(holidays);
    trip.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
    f.model.setTask(trip);
    QCOMPARE(f.sidebar->rowCount(f.at(later)), 0);
    QCOMPARE(f.at(later).data(SidebarModel::CountRole).toInt(), 0);
    trip.trashedAt.clear();
    f.model.setTask(trip);
    QCOMPARE(childIds(*f.sidebar, f.at(later)), (QStringList{airline, hotel}));

    // A done task keeps its references.
    Task done = *f.model.task(fixLogin);
    done.state = TaskState::Done;
    f.model.setTask(done);
    QVERIFY(f.focusAt(today, mrPage).isValid());
    QVERIFY(!f.focusAt(today, mrPage).data(SidebarModel::ClosedRole).toBool());
}

// Focus tab groups added, changed and removed, and changes to the items they
// show, through tasks and the Inbox.
void TestSidebarModel::focusFollowsChanges()
{
    Fixture f;
    QSignalSpy reset(f.sidebar.get(), &QAbstractItemModel::modelReset);
    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    const auto sawChange = [&](const QModelIndex &index) {
        for (const QList<QVariant> &args : std::as_const(changed)) {
            if (args.at(0).value<QModelIndex>() == index)
                return true;
        }
        return false;
    };

    f.model.setFocusGroup(focusGroup(today, QStringLiteral("Today"), QStringLiteral("purple"), 0, {mrPage}));
    QCOMPARE(reset.count(), 1);
    QCOMPARE(childIds(*f.sidebar, f.at(today)), QStringList{mrPage});

    // A new name repaints the row and its rows; the shape stays.
    changed.clear();
    f.model.setFocusGroup(focusGroup(today, QStringLiteral("Now"), QStringLiteral("red"), 0, {mrPage}));
    QCOMPARE(reset.count(), 1);
    QVERIFY(sawChange(f.at(today)));
    QVERIFY(sawChange(f.focusAt(today, mrPage)));
    QCOMPARE(f.at(today).data().toString(), QStringLiteral("Now"));

    // A new reference adds a row.
    f.model.setFocusGroup(focusGroup(today, QStringLiteral("Now"), QStringLiteral("red"), 0, {mrPage, inboxItem}));
    QCOMPARE(reset.count(), 2);
    QCOMPARE(childIds(*f.sidebar, f.at(today)), (QStringList{mrPage, inboxItem}));

    // A renamed item repaints its focus row too.
    changed.clear();
    Item renamed = *f.model.item(mrPage);
    renamed.title = QStringLiteral("MR 13501");
    f.model.setItem(reviewMr, renamed);
    QCOMPARE(reset.count(), 2);
    QVERIFY(sawChange(f.focusAt(today, mrPage)));
    QCOMPARE(f.focusAt(today, mrPage).data().toString(), QStringLiteral("MR 13501"));

    // So does a changed Inbox entry; a removed one takes its row away.
    changed.clear();
    InboxEntry entry = *f.model.inboxEntry(QStringLiteral("e-1"));
    entry.item.title = QStringLiteral("First");
    f.model.setInboxEntry(entry);
    QCOMPARE(reset.count(), 2);
    QVERIFY(sawChange(f.focusAt(today, inboxItem)));
    QCOMPARE(f.focusAt(today, inboxItem).data().toString(), QStringLiteral("First"));
    f.model.removeInboxEntry(QStringLiteral("e-1"));
    QCOMPARE(reset.count(), 3);
    QCOMPARE(childIds(*f.sidebar, f.at(today)), QStringList{mrPage});

    f.model.removeFocusGroup(today);
    QCOMPARE(reset.count(), 4);
    QVERIFY(!f.at(today).isValid());
    QVERIFY(f.at(kFocusId).isValid());
}

// An item row in its home names the focus tab group that shows it, with that
// group's colour and in its tooltip; a FocusItem row and an item outside
// focus do not. A new colour or name repaints the home rows.
void TestSidebarModel::focusMarker()
{
    Fixture f(focusData());
    const QColor purple = tints::tabGroupColour(QStringLiteral("purple"), QApplication::palette());
    const QColor cyan = tints::tabGroupColour(QStringLiteral("cyan"), QApplication::palette());
    QCOMPARE(f.at(mrPage).data(SidebarModel::FocusMarkerRole).value<QColor>(), purple);
    QCOMPARE(f.at(hotel).data(SidebarModel::FocusMarkerRole).value<QColor>(), cyan);
    // Named by both, shown by the first in order.
    QCOMPARE(f.at(airline).data(SidebarModel::FocusMarkerRole).value<QColor>(), purple);
    QVERIFY(!f.at(video).data(SidebarModel::FocusMarkerRole).isValid());
    QVERIFY(!f.focusAt(today, mrPage).data(SidebarModel::FocusMarkerRole).isValid());
    QVERIFY(!f.at(today).data(SidebarModel::FocusMarkerRole).isValid());

    // Qt::convertFromPlainText() may turn the spaces into non-breaking ones.
    const auto names = [](const QModelIndex &index, const QString &name) {
        const QString tip = index.data(Qt::ToolTipRole).toString();
        return tip.contains(QStringLiteral("In")) && tip.contains(QStringLiteral("Focus"))
            && tip.contains(QStringLiteral("›")) && tip.contains(name);
    };
    QVERIFY(names(f.at(mrPage), QStringLiteral("Today")));
    QVERIFY(!f.at(video).data(Qt::ToolTipRole).toString().contains(QStringLiteral("›")));
    QVERIFY(!f.focusAt(today, mrPage).data(Qt::ToolTipRole).toString().contains(QStringLiteral("›")));

    QSignalSpy changed(f.sidebar.get(), &QAbstractItemModel::dataChanged);
    FocusGroup renamed = *f.model.focusGroup(today);
    renamed.name = QStringLiteral("Now");
    renamed.colour = QStringLiteral("red");
    f.model.setFocusGroup(renamed);
    bool sawHome = false;
    for (const QList<QVariant> &args : std::as_const(changed)) {
        const QModelIndex first = args.at(0).value<QModelIndex>();
        const QModelIndex last = args.at(1).value<QModelIndex>();
        if (first.parent() == f.at(reviewMr) && first.row() <= f.at(mrPage).row()
            && last.row() >= f.at(mrPage).row())
            sawHome = true;
    }
    QVERIFY(sawHome);
    QCOMPARE(f.at(mrPage).data(SidebarModel::FocusMarkerRole).value<QColor>(),
             tints::tabGroupColour(QStringLiteral("red"), QApplication::palette()));
    QVERIFY(names(f.at(mrPage), QStringLiteral("Now")));
}

// The heading takes drops but is not dragged; focus tab groups and their
// rows are dragged and take drops.
void TestSidebarModel::focusDragFlags()
{
    Fixture f(focusData());
    const Qt::ItemFlags heading = f.sidebar->flags(f.at(kFocusId));
    QVERIFY(!(heading & Qt::ItemIsDragEnabled));
    QVERIFY(heading & Qt::ItemIsDropEnabled);
    QVERIFY(heading & Qt::ItemIsSelectable);
    QVERIFY(!(heading & Qt::ItemNeverHasChildren));
    for (const QModelIndex &index : {f.at(today), f.focusAt(today, mrPage)}) {
        QVERIFY(f.sidebar->flags(index) & Qt::ItemIsDragEnabled);
        QVERIFY(f.sidebar->flags(index) & Qt::ItemIsDropEnabled);
        QVERIFY(f.sidebar->flags(index) & Qt::ItemIsSelectable);
    }
    QVERIFY(!(f.sidebar->flags(f.at(today)) & Qt::ItemNeverHasChildren));
    QVERIFY(f.sidebar->flags(f.focusAt(today, mrPage)) & Qt::ItemNeverHasChildren);
    QVERIFY(!f.sidebar->mimeData({f.at(kFocusId)}));
}

// FocusItem rows are dragged with their focus tab group; only the rows of
// the first one's go together.
void TestSidebarModel::focusMimeData()
{
    Fixture f(focusData());
    const std::unique_ptr<QMimeData> data(f.sidebar->mimeData(
        {f.focusAt(today, airline), f.focusAt(later, hotel), f.focusAt(today, mrPage), f.at(pipeline)}));
    QVERIFY(data);
    const std::optional<dragdata::Row> row = dragdata::readRow(data.get());
    QVERIFY(row);
    QCOMPARE(row->kind, Kind::FocusItem);
    QCOMPARE(row->ids(), (QStringList{mrPage, airline}));
    QCOMPARE(row->parentId, today);

    const std::unique_ptr<QMimeData> groups(f.sidebar->mimeData({f.at(later), f.at(today)}));
    const std::optional<dragdata::Row> groupRow = dragdata::readRow(groups.get());
    QVERIFY(groupRow);
    QCOMPARE(groupRow->kind, Kind::FocusGroup);
    QCOMPARE(groupRow->ids(), (QStringList{today, later}));
    QVERIFY(groupRow->parentId.isEmpty());

    // Item rows have no parent; a damaged parent makes the drag damaged.
    const std::unique_ptr<QMimeData> items(f.sidebar->mimeData({f.at(mrPage)}));
    QVERIFY(dragdata::readRow(items.get())->parentId.isEmpty());
    QMimeData damaged;
    damaged.setData(dragdata::rowMimeType(), QByteArray(R"({"kind":"FocusItem","id":"i-hotel","parent":3})"));
    QVERIFY(!dragdata::readRow(&damaged));
}

// Focus tab groups reorder among themselves, under the Focus heading.
void TestSidebarModel::dropFocusGroups()
{
    const QString third = QStringLiteral("fg-third");
    ModelData data = focusData();
    data.focusGroups.push_back(focusGroup(third, QStringLiteral("Third"), QStringLiteral("grey"), 2, {}));
    Fixture f(std::move(data));
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy adds(f.sidebar.get(), &SidebarModel::addToFocusRequested);
    const auto expectMove = [&](const QStringList &ids, const QString &beforeId) {
        QCOMPARE(moves.count(), ids.size());
        for (int i = 0; i < ids.size(); ++i) {
            QCOMPARE(moves.at(i).at(0).value<Kind>(), Kind::FocusGroup);
            QCOMPARE(moves.at(i).at(1).toString(), ids.at(i));
            QCOMPARE(moves.at(i).at(2).toString(), kFocusId);
            QCOMPARE(moves.at(i).at(3).toString(), beforeId);
        }
        moves.clear();
    };
    const auto drop = [&](const QMimeData &mime, int row, const QModelIndex &parent) {
        QVERIFY(f.sidebar->canDropMimeData(&mime, Qt::MoveAction, row, 0, parent));
        QVERIFY(!f.sidebar->dropMimeData(&mime, Qt::MoveAction, row, 0, parent));
    };

    const auto thirdData = rowData(Kind::FocusGroup, third);
    drop(*thirdData, 0, f.at(kFocusId));            // before Today
    expectMove({third}, today);
    drop(*thirdData, -1, f.at(later));              // on Later: before it
    expectMove({third}, later);
    const auto todayData = rowData(Kind::FocusGroup, today);
    drop(*todayData, 3, f.at(kFocusId));            // after Third: the end
    expectMove({today}, QString());
    drop(*todayData, -1, f.at(kFocusId));           // on the heading: the end
    expectMove({today}, QString());
    const std::unique_ptr<QMimeData> several(dragdata::makeRow({Kind::FocusGroup, today, {later}}));
    drop(*several, 3, f.at(kFocusId));
    expectMove({today, later}, QString());

    // In place, at the top level, among groups, on a focus tab group's rows.
    QVERIFY(!f.canDrop(*todayData, 0, kFocusId));
    QVERIFY(!f.canDrop(*todayData, 1, kFocusId));
    QVERIFY(!f.canDrop(*todayData, -1, today));
    QVERIFY(!f.canDrop(*todayData, -1, {}));
    QVERIFY(!f.canDrop(*todayData, rowOf(f, work), {}));
    QVERIFY(!f.canDrop(*todayData, -1, work));
    QVERIFY(!f.canDrop(*todayData, 0, later));
    QVERIFY(!f.sidebar->canDropMimeData(todayData.get(), Qt::MoveAction, -1, 0, f.focusAt(later, hotel)));
    QCOMPARE(adds.count(), 0);
}

// Item rows and tabs dropped on a focus tab group are added at its end;
// between its rows, or on one of them, before that row.
void TestSidebarModel::dropItemsOnFocus()
{
    Fixture f(focusData());
    QSignalSpy adds(f.sidebar.get(), &SidebarModel::addToFocusRequested);
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    const auto expectAdd = [&](const QStringList &ids, const QString &focusGroupId, const QString &beforeId) {
        QCOMPARE(adds.count(), 1);
        const QList<QVariant> args = adds.takeFirst();
        QCOMPARE(args.at(0).toStringList(), ids);
        QCOMPARE(args.at(1).toString(), focusGroupId);
        QCOMPARE(args.at(2).toString(), beforeId);
    };
    const auto drop = [&](const QMimeData &mime, int row, const QModelIndex &parent) {
        QVERIFY(f.sidebar->canDropMimeData(&mime, Qt::MoveAction, row, 0, parent));
        QVERIFY(!f.sidebar->dropMimeData(&mime, Qt::MoveAction, row, 0, parent));
    };

    const auto pipelineData = itemData({pipeline});
    drop(*pipelineData, -1, f.at(today));                    // on it: the end
    expectAdd({pipeline}, today, QString());
    drop(*pipelineData, 1, f.at(today));                     // between its rows
    expectAdd({pipeline}, today, inboxItem);
    drop(*pipelineData, 3, f.at(today));                     // after the last
    expectAdd({pipeline}, today, QString());
    drop(*pipelineData, -1, f.focusAt(later, hotel));        // on a row: before it
    expectAdd({pipeline}, later, hotel);

    // Several, from anywhere; an item already shown in another focus tab
    // group; a tab of an Inbox entry, which has no item row.
    drop(*itemData({hotel, readme, otherInboxItem}), 0, f.at(today));
    expectAdd({hotel, readme, otherInboxItem}, today, mrPage);
    drop(*itemData({otherInboxItem}), -1, f.at(later));
    expectAdd({otherInboxItem}, later, QString());

    // An item already in the focus tab group, dropped just above or below
    // its own row, stays: refused. Elsewhere in it, it moves.
    const auto mrData = itemData({mrPage});
    QVERIFY(!f.sidebar->canDropMimeData(mrData.get(), Qt::MoveAction, 0, 0, f.at(today)));
    QVERIFY(!f.sidebar->canDropMimeData(mrData.get(), Qt::MoveAction, 1, 0, f.at(today)));
    QVERIFY(!f.sidebar->canDropMimeData(mrData.get(), Qt::MoveAction, -1, 0, f.focusAt(today, mrPage)));
    QVERIFY(!f.sidebar->canDropMimeData(mrData.get(), Qt::MoveAction, -1, 0, f.focusAt(today, inboxItem)));
    drop(*mrData, 3, f.at(today));
    expectAdd({mrPage}, today, QString());

    // Not between focus tab groups, nor on the heading.
    QVERIFY(!f.canDrop(*pipelineData, 1, kFocusId));
    QVERIFY(!f.canDrop(*pipelineData, -1, kFocusId));
    QCOMPARE(moves.count(), 0);
    QCOMPARE(adds.count(), 0);
}

// FocusItem rows reorder in their focus tab group or move to another one;
// they go nowhere else.
void TestSidebarModel::dropFocusItems()
{
    Fixture f(focusData());
    QSignalSpy adds(f.sidebar.get(), &SidebarModel::addToFocusRequested);
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    const auto expectAdd = [&](const QStringList &ids, const QString &focusGroupId, const QString &beforeId) {
        QCOMPARE(adds.count(), 1);
        const QList<QVariant> args = adds.takeFirst();
        QCOMPARE(args.at(0).toStringList(), ids);
        QCOMPARE(args.at(1).toString(), focusGroupId);
        QCOMPARE(args.at(2).toString(), beforeId);
    };
    const auto drop = [&](const QMimeData &mime, int row, const QModelIndex &parent) {
        QVERIFY(f.sidebar->canDropMimeData(&mime, Qt::MoveAction, row, 0, parent));
        QVERIFY(!f.sidebar->dropMimeData(&mime, Qt::MoveAction, row, 0, parent));
    };

    // Reordered in the same focus tab group.
    const auto airlineData = focusItemData(today, {airline});
    drop(*airlineData, 0, f.at(today));
    expectAdd({airline}, today, mrPage);
    drop(*airlineData, -1, f.focusAt(today, inboxItem));
    expectAdd({airline}, today, inboxItem);
    QVERIFY(!f.sidebar->canDropMimeData(airlineData.get(), Qt::MoveAction, 2, 0, f.at(today)));
    QVERIFY(!f.sidebar->canDropMimeData(airlineData.get(), Qt::MoveAction, 3, 0, f.at(today)));
    QVERIFY(!f.sidebar->canDropMimeData(airlineData.get(), Qt::MoveAction, -1, 0, f.focusAt(today, airline)));

    // Several gather before the next row that is not dragged.
    const auto two = focusItemData(today, {mrPage, inboxItem});
    drop(*two, 1, f.at(today));
    expectAdd({mrPage, inboxItem}, today, airline);

    // Moved to another focus tab group.
    drop(*airlineData, -1, f.at(later));
    expectAdd({airline}, later, QString());
    drop(*two, 0, f.at(later));
    expectAdd({mrPage, inboxItem}, later, hotel);

    // Refused on the hierarchy: they move nothing there.
    for (const QString &target : {flights, reviewMr, airline, fixLogin, home, work, kInboxId, kTrashId, kFocusId})
        QVERIFY2(!f.canDrop(*airlineData, -1, target), qPrintable(target));
    QVERIFY(!f.canDrop(*airlineData, 0, flights));
    QVERIFY(!f.canDrop(*airlineData, -1, {}));
    QVERIFY(!f.canDrop(*airlineData, rowOf(f, work), {}));
    QVERIFY(!f.canDrop(*airlineData, 1, kFocusId));
    QCOMPARE(moves.count(), 0);
    QCOMPARE(files.count(), 0);
    QCOMPARE(adds.count(), 0);
}

// Nothing else goes on the focus rows: groups, projects, tasks, tab groups,
// Inbox entries, and items that do not exist.
void TestSidebarModel::dropRefusedOnFocus()
{
    Fixture f(focusData());
    QSignalSpy adds(f.sidebar.get(), &SidebarModel::addToFocusRequested);
    QSignalSpy moves(f.sidebar.get(), &SidebarModel::moveRequested);
    QSignalSpy files(f.sidebar.get(), &SidebarModel::fileRequested);
    const std::pair<Kind, QString> dragged[] = {{Kind::Group, personal}, {Kind::Project, backend},
                                                {Kind::Task, fixLogin}, {Kind::TabGroup, reviewMr}};
    const QModelIndex targets[] = {f.at(kFocusId), f.at(today), f.focusAt(today, mrPage)};
    for (const auto &[kind, id] : dragged) {
        const auto data = rowData(kind, id);
        for (const QModelIndex &target : targets) {
            QVERIFY2(!f.sidebar->canDropMimeData(data.get(), Qt::MoveAction, -1, 0, target), qPrintable(id));
            QVERIFY2(!f.sidebar->dropMimeData(data.get(), Qt::MoveAction, -1, 0, target), qPrintable(id));
            QVERIFY2(!f.sidebar->canDropMimeData(data.get(), Qt::MoveAction, 0, 0, target), qPrintable(id));
        }
    }
    const auto entries = inboxData({QStringLiteral("e-2")});
    for (const QModelIndex &target : targets) {
        QVERIFY(!f.sidebar->canDropMimeData(entries.get(), Qt::MoveAction, -1, 0, target));
        QVERIFY(!f.sidebar->canDropMimeData(entries.get(), Qt::MoveAction, 0, 0, target));
    }
    // An item no one has; only a move.
    QVERIFY(!f.canDrop(*itemData({QStringLiteral("i-none")}), -1, today));
    QVERIFY(!f.canDrop(*focusItemData(today, {QStringLiteral("i-none")}), -1, later));
    QVERIFY(!f.canDrop(*itemData({pipeline}), -1, today, Qt::CopyAction));
    QVERIFY(!f.sidebar->dropMimeData(itemData({pipeline}).get(), Qt::CopyAction, -1, 0, f.at(today)));
    QCOMPARE(adds.count(), 0);
    QCOMPARE(moves.count(), 0);
    QCOMPARE(files.count(), 0);
}

QTEST_MAIN(TestSidebarModel)
#include "tst_sidebar_model.moc"
