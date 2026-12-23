// Tests DestinationPicker on a model made by hand: recent destinations first,
// filtering, active tasks only, the excluded entry, Task mode, "New tab group
// in this task…", the Inbox row for links, where the links are saved already,
// and choosing with Enter or a double click.
#include "core/Edits.h"
#include "core/Model.h"
#include "ui/DestinationPicker.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QJsonObject>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTest>
#include <QTreeWidget>

using namespace mirantepages;

namespace {

const QString work = QStringLiteral("g-work");
const QString personal = QStringLiteral("g-personal");
const QString empty = QStringLiteral("g-empty");            // no projects
const QString backend = QStringLiteral("p-backend");
const QString oldProject = QStringLiteral("p-old");         // in the trash
const QString home = QStringLiteral("p-home");
const QString idle = QStringLiteral("p-idle");              // no active tasks
const QString fixLogin = QStringLiteral("t-fix-login");
const QString addCache = QStringLiteral("t-add-cache");     // order 1, no tab groups
const QString upgradeGo = QStringLiteral("t-upgrade-go");   // done
const QString trashedTask = QStringLiteral("t-trashed");    // in the trash
const QString ghost = QStringLiteral("t-ghost");            // in the trashed project
const QString holidays = QStringLiteral("t-holidays");
const QString reviewMr = QStringLiteral("tg-review-mr");
const QString docs = QStringLiteral("tg-docs");
const QString notes = QStringLiteral("tg-notes");           // in the done task
const QString trashedGroup = QStringLiteral("tg-trashed");  // in the trashed task
const QString ghostGroup = QStringLiteral("tg-ghost");      // in the trashed project
const QString flights = QStringLiteral("tg-flights");

TabGroup tabGroup(const QString &id, const QString &name)
{
    TabGroup g;
    g.id = id;
    g.name = name;
    return g;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          std::vector<TabGroup> tabGroups = {})
{
    Task t;
    t.id = id;
    t.projectId = projectId;
    t.title = title;
    t.order = order;
    t.tabGroups = std::move(tabGroups);
    return t;
}

ModelData sampleData()
{
    ModelData data;
    const auto group = [](const QString &id, const QString &name, int order) {
        Group g;
        g.id = id;
        g.name = name;
        g.order = order;
        return g;
    };
    // Stored in the wrong order, so the sorting shows.
    data.groups = {group(personal, QStringLiteral("Personal"), 1), group(work, QStringLiteral("Work"), 0),
                   group(empty, QStringLiteral("Empty"), 2)};

    const auto project = [](const QString &id, const QString &groupId, const QString &name, int order) {
        Project p;
        p.id = id;
        p.groupId = groupId;
        p.name = name;
        p.order = order;
        return p;
    };
    Project old = project(oldProject, work, QStringLiteral("Old"), 1);
    old.trashedAt = QStringLiteral("2026-11-01T00:00:00Z");
    data.projects = {old, project(backend, work, QStringLiteral("Backend"), 0),
                     project(home, personal, QStringLiteral("Home"), 0),
                     project(idle, personal, QStringLiteral("Idle"), 1)};

    Task done = task(upgradeGo, backend, QStringLiteral("Upgrade Go"), 2, {tabGroup(notes, QStringLiteral("Notes"))});
    done.state = TaskState::Done;
    Task trashed = task(trashedTask, backend, QStringLiteral("Trashed"), 3,
                        {tabGroup(trashedGroup, QStringLiteral("Trashed tabs"))});
    trashed.trashedAt = QStringLiteral("2026-11-02T00:00:00Z");
    Task archived = task(QStringLiteral("t-archived"), idle, QStringLiteral("Archived"), 0);
    archived.state = TaskState::Archived;
    data.tasks = {
        task(addCache, backend, QStringLiteral("Add cache"), 1),
        task(fixLogin, backend, QStringLiteral("Fix login"), 0,
             {tabGroup(reviewMr, QStringLiteral("Review MR")), tabGroup(docs, QStringLiteral("Docs"))}),
        done,
        trashed,
        task(ghost, oldProject, QStringLiteral("Ghost"), 0, {tabGroup(ghostGroup, QStringLiteral("Ghost tabs"))}),
        task(holidays, home, QStringLiteral("Holidays"), 0, {tabGroup(flights, QStringLiteral("Flights"))}),
        archived,
    };
    return data;
}

Item webItem(const QString &id, const QString &url)
{
    Item item = edits::newItem(QStringLiteral("web"), url, QJsonObject{{QStringLiteral("url"), url}});
    item.id = id;
    return item;
}

QTreeWidgetItem *findRow(QTreeWidget *tree, const QString &text)
{
    const QList<QTreeWidgetItem *> rows = tree->findItems(text, Qt::MatchExactly | Qt::MatchRecursive);
    return rows.isEmpty() ? nullptr : rows.front();
}

} // namespace

class TestDestinationPicker : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void tree();
    void recentFirst();
    void filtering();
    void excluded();
    void inbox();
    void savedPages();
    void taskMode();
    void newTabGroup();
    void okFollowsTheCurrentRow();
    void enterAndDoubleClick();

private:
    Model model;
};

void TestDestinationPicker::init() { model.reset(sampleData()); }

void TestDestinationPicker::tree()
{
    // Without recent destinations: the tree in sidebar order, active tasks
    // outside the trash only, each ending with its "New tab group" row.
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
    QCOMPARE(picker.shownIds(), QStringList({reviewMr, docs, fixLogin, addCache, flights, holidays}));
    auto *tree = picker.findChild<QTreeWidget *>();
    QVERIFY(tree);
    QVERIFY(!findRow(tree, QStringLiteral("Recent")));
    // Groups and projects with nothing to choose are left out.
    QVERIFY(findRow(tree, QStringLiteral("Work")));
    QVERIFY(!findRow(tree, QStringLiteral("Empty")));
    QVERIFY(!findRow(tree, QStringLiteral("Idle")));
    QVERIFY(!findRow(tree, QStringLiteral("Old")));
    QCOMPARE(tree->findItems(QStringLiteral("New tab group in this task…"), Qt::MatchExactly | Qt::MatchRecursive)
                 .size(),
             3);
    // The first destination starts as the current row.
    QCOMPARE(picker.chosenId(), reviewMr);
    QVERIFY(!picker.wantsNewTabGroup());
    // The search field has the focus.
    QCOMPARE(picker.focusWidget(), picker.findChild<QLineEdit *>(QStringLiteral("search")));
}

void TestDestinationPicker::recentFirst()
{
    // Unknown ids, a tab group of a done task, of a trashed task or project, and
    // repeats are skipped.
    const QStringList recent = {flights, notes, QStringLiteral("tg-gone"), trashedGroup, ghostGroup, docs, flights};
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, recent);
    QCOMPARE(picker.shownIds(),
             QStringList({flights, docs, reviewMr, docs, fixLogin, addCache, flights, holidays}));
    auto *tree = picker.findChild<QTreeWidget *>();
    QTreeWidgetItem *section = findRow(tree, QStringLiteral("Recent"));
    QVERIFY(section);
    QCOMPARE(tree->indexOfTopLevelItem(section), 0);
    QCOMPARE(section->childCount(), 2);
    QCOMPARE(section->child(0)->text(0), QStringLiteral("Home › Holidays › Flights"));
    QCOMPARE(section->child(1)->text(0), QStringLiteral("Backend › Fix login › Docs"));
    QCOMPARE(picker.chosenId(), flights);
}

void TestDestinationPicker::filtering()
{
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {docs});
    auto *tree = picker.findChild<QTreeWidget *>();

    // A tab group's name; ignoring case.
    picker.setFilter(QStringLiteral("FLIG"));
    QCOMPARE(picker.shownIds(), QStringList({flights}));
    QCOMPARE(picker.chosenId(), flights);
    // Parents of a match stay shown; other branches hide.
    QVERIFY(!findRow(tree, QStringLiteral("Personal"))->isHidden());
    QVERIFY(!findRow(tree, QStringLiteral("Home"))->isHidden());
    QVERIFY(!findRow(tree, QStringLiteral("Holidays"))->isHidden());
    QVERIFY(findRow(tree, QStringLiteral("Work"))->isHidden());
    QVERIFY(findRow(tree, QStringLiteral("Recent"))->isHidden());

    // A parent's name shows everything under it, recent rows included.
    picker.setFilter(QStringLiteral("fix"));
    QCOMPARE(picker.shownIds(), QStringList({docs, reviewMr, docs, fixLogin}));

    // Each word must match, in the row's name or a parent's.
    picker.setFilter(QStringLiteral("work  docs"));
    QCOMPARE(picker.shownIds(), QStringList({docs, docs}));
    picker.setFilter(QStringLiteral("personal docs"));
    QVERIFY(picker.shownIds().isEmpty());
    QVERIFY(picker.chosenId().isEmpty());

    // Words do not match across two names.
    picker.setFilter(QStringLiteral("loginreview"));
    QVERIFY(picker.shownIds().isEmpty());

    picker.setFilter(QString());
    QCOMPARE(picker.shownIds(), QStringList({docs, reviewMr, docs, fixLogin, addCache, flights, holidays}));
}

void TestDestinationPicker::excluded()
{
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {docs, flights});
    picker.setExcluded(docs);
    QCOMPARE(picker.shownIds(), QStringList({flights, reviewMr, fixLogin, addCache, flights, holidays}));
    QCOMPARE(picker.chosenId(), flights);
}

// The Inbox comes first and starts chosen; the filter finds it by name.
// Task mode never offers it.
void TestDestinationPicker::inbox()
{
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {flights});
    picker.setOffersInbox(true);
    QCOMPARE(picker.shownIds(),
             QStringList({kInboxId, flights, reviewMr, docs, fixLogin, addCache, flights, holidays}));
    QCOMPARE(picker.chosenId(), kInboxId);
    QVERIFY(!picker.wantsNewTabGroup());
    auto *tree = picker.findChild<QTreeWidget *>();
    QCOMPARE(tree->indexOfTopLevelItem(findRow(tree, QStringLiteral("Inbox"))), 0);

    picker.setFilter(QStringLiteral("inb"));
    QCOMPARE(picker.shownIds(), QStringList({kInboxId}));
    picker.setFilter(QStringLiteral("flig"));
    QCOMPARE(picker.shownIds(), QStringList({flights, flights}));
    QCOMPARE(picker.chosenId(), flights);

    DestinationPicker tasks(model, DestinationPicker::Mode::Task, {});
    tasks.setOffersInbox(true);
    QVERIFY(!tasks.shownIds().contains(kInboxId));
}

void TestDestinationPicker::savedPages()
{
    // Page a is in Review MR, Docs, Notes (a done task) and Trashed tabs (a
    // trashed task); page b is in Review MR, with a trailing slash, and in
    // the Inbox.
    ModelData data = sampleData();
    for (Task &each : data.tasks) {
        for (TabGroup &group : each.tabGroups) {
            if (group.id == reviewMr)
                group.items = {webItem(QStringLiteral("i-1"), QStringLiteral("https://example.org/a")),
                               webItem(QStringLiteral("i-2"), QStringLiteral("https://example.org/b/")),
                               webItem(QStringLiteral("i-3"), QStringLiteral("https://example.org/a"))};
            else if (group.id == docs || group.id == notes || group.id == trashedGroup)
                group.items = {webItem(QStringLiteral("i-") + group.id, QStringLiteral("https://example.org/a"))};
        }
    }
    model.reset(data);
    InboxEntry entry;
    entry.id = QStringLiteral("e-1");
    entry.item = webItem(QStringLiteral("i-inbox"), QStringLiteral("https://example.org/b"));
    model.setInboxEntry(entry);

    const QUrl a(QStringLiteral("https://example.org/a"));
    const QUrl b(QStringLiteral("https://example.org/b"));
    const QUrl c(QStringLiteral("https://example.org/c"));

    // Without pages, nothing is said.
    DestinationPicker plain(model, DestinationPicker::Mode::TabGroup, {});
    plain.setOffersInbox(true);
    QVERIFY(plain.savedNote().isEmpty());
    QVERIFY(plain.findChild<QFrame *>(QStringLiteral("savedBar"))->isHidden());
    // With no note, there is nothing to show.
    plain.showSaved();
    QVERIFY(plain.shownPlace().itemId.isEmpty());

    // One page: the first place, with its path, and how many others hold it.
    // A tab group that holds it twice counts once; the trash is left out.
    DestinationPicker one(model, DestinationPicker::Mode::TabGroup, {});
    one.setOffersInbox(true);
    one.setPages({a});
    QCOMPARE(one.savedNote(), QStringLiteral("Already in Review MR (Work › Backend › Fix login) and 2 other places."));
    QCOMPARE(one.heldText(reviewMr), QStringLiteral("Already here"));
    QCOMPARE(one.heldText(notes), QStringLiteral("Already here"));
    QVERIFY(one.heldText(flights).isEmpty());
    QVERIFY(one.heldText(trashedGroup).isEmpty());
    QVERIFY(one.heldText(kInboxId).isEmpty());
    // The rows say so in their second column; their names stay as they are.
    auto *tree = one.findChild<QTreeWidget *>();
    QTreeWidgetItem *row = findRow(tree, QStringLiteral("Review MR"));
    QVERIFY(row);
    QCOMPARE(row->text(1), QStringLiteral("Already here"));
    QVERIFY(findRow(tree, QStringLiteral("Flights"))->text(1).isEmpty());
    // The note is on amber, as a warning. A click on it closes the picker,
    // choosing nothing, and gives the first place it names.
    auto *bar = one.findChild<QFrame *>(QStringLiteral("savedBar"));
    QVERIFY(!bar->isHidden());
    QCOMPARE(bar->palette().color(QPalette::Window), tints::problemFill());
    QVERIFY(one.shownPlace().itemId.isEmpty());
    one.showSaved();
    QCOMPARE(one.result(), int(QDialog::Rejected));
    QCOMPARE(one.shownPlace().tabGroupId, reviewMr);
    QCOMPARE(one.shownPlace().itemId, QStringLiteral("i-1"));

    // One page in two places, one of them the Inbox.
    DestinationPicker inInbox(model, DestinationPicker::Mode::TabGroup, {});
    inInbox.setOffersInbox(true);
    inInbox.setPages({b});
    QCOMPARE(inInbox.savedNote(), QStringLiteral("Already in Review MR (Work › Backend › Fix login) and 1 other place."));
    QCOMPARE(inInbox.heldText(kInboxId), QStringLiteral("Already here"));

    // Several pages: how many are saved, and where. A repeated page counts once.
    DestinationPicker several(model, DestinationPicker::Mode::TabGroup, {});
    several.setOffersInbox(true);
    several.setPages({a, b, c, a});
    QCOMPARE(several.savedNote(), QStringLiteral("2 of 3 pages are already saved, in Review MR and 3 other places."));
    QCOMPARE(several.heldText(reviewMr), QStringLiteral("2 of 3 here"));
    QCOMPARE(several.heldText(docs), QStringLiteral("1 of 3 here"));
    QCOMPARE(several.heldText(kInboxId), QStringLiteral("1 of 3 here"));

    DestinationPicker two(model, DestinationPicker::Mode::TabGroup, {});
    two.setPages({b, c});
    QCOMPARE(two.savedNote(), QStringLiteral("1 of 2 pages are already saved, in Review MR and the Inbox."));

    // Pages saved nowhere say nothing.
    DestinationPicker none(model, DestinationPicker::Mode::TabGroup, {});
    none.setPages({c});
    QVERIFY(none.savedNote().isEmpty());
    QVERIFY(none.heldText(reviewMr).isEmpty());
}

void TestDestinationPicker::taskMode()
{
    // No recent destinations, no tab groups and no "New tab group" rows.
    DestinationPicker picker(model, DestinationPicker::Mode::Task, {docs, flights});
    QCOMPARE(picker.shownIds(), QStringList({fixLogin, addCache, holidays}));
    auto *tree = picker.findChild<QTreeWidget *>();
    QVERIFY(!findRow(tree, QStringLiteral("Recent")));
    QVERIFY(!findRow(tree, QStringLiteral("Docs")));
    QVERIFY(!findRow(tree, QStringLiteral("New tab group in this task…")));
    QCOMPARE(picker.chosenId(), fixLogin);
    QVERIFY(!picker.wantsNewTabGroup());

    // The task the tab group is in is left out.
    picker.setExcluded(fixLogin);
    QCOMPARE(picker.shownIds(), QStringList({addCache, holidays}));
    QCOMPARE(picker.chosenId(), addCache);

    picker.setFilter(QStringLiteral("home"));
    QCOMPARE(picker.shownIds(), QStringList({holidays}));
    picker.choose(holidays);
    QCOMPARE(picker.chosenId(), holidays);
}

void TestDestinationPicker::newTabGroup()
{
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
    picker.choose(holidays, true);
    QCOMPARE(picker.chosenId(), holidays);
    QVERIFY(picker.wantsNewTabGroup());

    picker.choose(flights);
    QCOMPARE(picker.chosenId(), flights);
    QVERIFY(!picker.wantsNewTabGroup());

    // A task row in TabGroup mode is not a destination itself.
    picker.choose(holidays);
    QCOMPARE(picker.chosenId(), flights);

    // A task without tab groups offers only the new one.
    picker.choose(addCache, true);
    QCOMPARE(picker.chosenId(), addCache);
    QVERIFY(picker.wantsNewTabGroup());
}

void TestDestinationPicker::okFollowsTheCurrentRow()
{
    DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
    auto *tree = picker.findChild<QTreeWidget *>();
    QPushButton *ok = nullptr;
    for (QPushButton *button : picker.findChildren<QPushButton *>()) {
        if (button->isDefault())
            ok = button;
    }
    QVERIFY(ok);
    QVERIFY(ok->isEnabled());

    // Nothing matches: OK is disabled.
    picker.setFilter(QStringLiteral("nothing like this"));
    QVERIFY(!ok->isEnabled());
    picker.setFilter(QString());
    QVERIFY(ok->isEnabled());

    // A heading made current passes on to the next destination.
    tree->setCurrentItem(findRow(tree, QStringLiteral("Personal")));
    QCOMPARE(picker.chosenId(), flights);
    QVERIFY(ok->isEnabled());

    // The arrow keys in the search field move in the tree, over headings.
    auto *search = picker.findChild<QLineEdit *>(QStringLiteral("search"));
    picker.choose(addCache, true);
    QTest::keyClick(search, Qt::Key_Down);
    QCOMPARE(picker.chosenId(), flights);
    QTest::keyClick(search, Qt::Key_Up);
    QCOMPARE(picker.chosenId(), addCache);
    QVERIFY(picker.wantsNewTabGroup());
}

void TestDestinationPicker::enterAndDoubleClick()
{
    {
        DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        picker.setFilter(QStringLiteral("docs"));
        QTest::keyClick(picker.findChild<QLineEdit *>(QStringLiteral("search")), Qt::Key_Return);
        QCOMPARE(picker.result(), int(QDialog::Accepted));
        QCOMPARE(picker.chosenId(), docs);
    }
    {
        // Enter does nothing while no destination is current.
        DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        picker.setFilter(QStringLiteral("nothing like this"));
        QTest::keyClick(picker.findChild<QLineEdit *>(QStringLiteral("search")), Qt::Key_Return);
        QVERIFY(picker.isVisible());
        QCOMPARE(picker.result(), int(QDialog::Rejected));
    }
    {
        DestinationPicker picker(model, DestinationPicker::Mode::TabGroup, {});
        auto *tree = picker.findChild<QTreeWidget *>();
        // A double click on a heading does nothing.
        emit tree->itemDoubleClicked(findRow(tree, QStringLiteral("Work")), 0);
        QCOMPARE(picker.result(), int(QDialog::Rejected));
        QTreeWidgetItem *row = findRow(tree, QStringLiteral("Flights"));
        emit tree->itemDoubleClicked(row, 0);
        QCOMPARE(picker.result(), int(QDialog::Accepted));
        QCOMPARE(picker.chosenId(), flights);
    }
}

QTEST_MAIN(TestDestinationPicker)
#include "tst_destination_picker.moc"
