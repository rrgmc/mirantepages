// Tests Switcher on a model made by hand: the candidates list focus tab
// groups first, then tasks, tab groups and items, leave out the trash and the
// Inbox and mark closed tasks; ranking by label and by address, the address
// penalty and the tie order; the popup's keys, a click, Escape and the focus
// moving out. Opening the chosen tab group goes through MainWindow and is
// tested there.
#include "../support/LightKinds.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/Switcher.h"

#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>

#include <vector>

using namespace mirantepages;

namespace {

const QString work = QStringLiteral("g-work");
const QString personal = QStringLiteral("g-personal");
const QString backend = QStringLiteral("p-backend");
const QString oldProject = QStringLiteral("p-old");          // in the trash
const QString home = QStringLiteral("p-home");
const QString fixLogin = QStringLiteral("t-fix-login");
const QString upgradeGo = QStringLiteral("t-upgrade-go");    // done
const QString cleanUp = QStringLiteral("t-clean-up");        // archived
const QString trashedTask = QStringLiteral("t-trashed");     // in the trash
const QString ghost = QStringLiteral("t-ghost");             // in the trashed project
const QString holidays = QStringLiteral("t-holidays");
const QString reviewMr = QStringLiteral("tg-review-mr");
const QString docs = QStringLiteral("tg-docs");
const QString notes = QStringLiteral("tg-notes");            // in the done task
const QString chores = QStringLiteral("tg-chores");          // in the archived task, without a name
const QString flights = QStringLiteral("tg-flights");
const QString mergeRequest = QStringLiteral("i-merge-request");
const QString sketch = QStringLiteral("i-sketch");           // a note without a title
const QString airline = QStringLiteral("i-airline");         // a page without a title
const QString goNotes = QStringLiteral("i-go-notes");

// The labels of an empty query: open entries in the sidebar's order, then
// closed ones.
const QStringList allLabels = {
    QStringLiteral("Fix login"),  QStringLiteral("Review MR"), QStringLiteral("Merge request"),
    QStringLiteral("Markdown"),   QStringLiteral("Docs"),      QStringLiteral("Holidays"),
    QStringLiteral("Flights"),    QStringLiteral("https://airline.example.com/"),
    QStringLiteral("Upgrade Go"), QStringLiteral("Notes"),     QStringLiteral("Go notes"),
    QStringLiteral("Clean up"),   QStringLiteral("Untitled tab group"),
};

Item webItem(const QString &id, const QString &title, const QString &url)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = title;
    item.config = QJsonObject{{QStringLiteral("url"), url}};
    return item;
}

Item noteItem(const QString &id, const QString &title)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("markdown");
    item.title = title;
    return item;
}

TabGroup tabGroup(const QString &id, const QString &name, std::vector<Item> items = {},
                  const QString &colour = QStringLiteral("blue"))
{
    TabGroup g;
    g.id = id;
    g.name = name;
    g.colour = colour;
    g.items = std::move(items);
    return g;
}

Task task(const QString &id, const QString &projectId, const QString &title, int order,
          std::vector<TabGroup> tabGroups = {}, TaskState state = TaskState::Active)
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
    data.groups = {group(personal, QStringLiteral("Personal"), 1), group(work, QStringLiteral("Work"), 0)};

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
                     project(home, personal, QStringLiteral("Home"), 0)};

    Task trashed = task(trashedTask, backend, QStringLiteral("Trashed"), 3,
                        {tabGroup(QStringLiteral("tg-trashed"), QStringLiteral("Trashed tabs"))});
    trashed.trashedAt = QStringLiteral("2026-11-02T00:00:00Z");
    data.tasks = {
        // The done task comes first by order: the sidebar's order puts it
        // before Fix login, and an empty query after.
        task(upgradeGo, backend, QStringLiteral("Upgrade Go"), 0,
             {tabGroup(notes, QStringLiteral("Notes"), {noteItem(goNotes, QStringLiteral("Go notes"))})},
             TaskState::Done),
        task(fixLogin, backend, QStringLiteral("Fix login"), 1,
             {tabGroup(reviewMr, QStringLiteral("Review MR"),
                       {webItem(mergeRequest, QStringLiteral("Merge request"),
                                QStringLiteral("https://gitlab.example.com/mr/42")),
                        noteItem(sketch, QString())}),
              tabGroup(docs, QStringLiteral("Docs"))}),
        trashed,
        task(ghost, oldProject, QStringLiteral("Ghost"), 0,
             {tabGroup(QStringLiteral("tg-ghost"), QStringLiteral("Ghost tabs"))}),
        task(holidays, home, QStringLiteral("Holidays"), 0,
             {tabGroup(flights, QStringLiteral("Flights"),
                       {webItem(airline, QString(), QStringLiteral("https://airline.example.com/"))},
                       QStringLiteral("green"))}),
        task(cleanUp, home, QStringLiteral("Clean up"), 1, {tabGroup(chores, QString())}, TaskState::Archived),
    };

    InboxEntry inboxEntry;
    inboxEntry.id = QStringLiteral("in-1");
    inboxEntry.item =
        webItem(QStringLiteral("i-inbox"), QStringLiteral("Inbox page"), QStringLiteral("https://inbox.example.com/"));
    data.inbox = {inboxEntry};
    return data;
}

SwitcherEntry entry(SwitcherEntry::Kind kind, const QString &label, const QString &detail = QString(),
                    bool closed = false, const QString &address = QString())
{
    SwitcherEntry e;
    e.kind = kind;
    e.id = label + QLatin1Char('|') + detail;
    e.label = label;
    e.detail = detail;
    e.closed = closed;
    e.address = address;
    return e;
}

QStringList labels(const std::vector<SwitcherEntry> &entries)
{
    QStringList result;
    for (const SwitcherEntry &e : entries)
        result.append(e.label);
    return result;
}

QStringList ids(const std::vector<SwitcherEntry> &entries)
{
    QStringList result;
    for (const SwitcherEntry &e : entries)
        result.append(e.id);
    return result;
}

QStringList details(const std::vector<SwitcherEntry> &entries)
{
    QStringList result;
    for (const SwitcherEntry &e : entries)
        result.append(e.detail);
    return result;
}

// A window to show the switcher over, with a line edit that can take the focus.
struct Window {
    QWidget widget;
    QLineEdit *other = nullptr;

    Window()
    {
        auto *layout = new QVBoxLayout(&widget);
        other = new QLineEdit(&widget);
        layout->addWidget(other);
        layout->addStretch();
        widget.resize(800, 600);
    }

    bool showActive()
    {
        widget.show();
        widget.activateWindow();
        return QTest::qWaitForWindowActive(&widget);
    }
};

} // namespace

class TestSwitcher : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void candidates();
    void rankByLabel();
    void rankByAddress();
    void addressPenalty();
    void tieOrder();
    void emptyQueryPutsClosedLast();
    void focusGroups();

    void popupListsEverything();
    void atMost200Rows();
    void queryFilters();
    void keysMoveAndEnterChooses();
    void clickChooses();
    void activateRow();
    void escapeHides();
    void focusOutHides();
    void popupMovesToAnotherWindow();

private:
    Model model;
    KindRegistry kinds;
};

void TestSwitcher::initTestCase() { registerLightKinds(kinds); }

void TestSwitcher::init() { model.reset(sampleData()); }

void TestSwitcher::candidates()
{
    const std::vector<SwitcherEntry> entries = Switcher::candidates(model, kinds);
    // The sidebar's order, each task before its tab groups; nothing in the
    // trash and nothing of the Inbox. Entries without a name or title take
    // their display names.
    QCOMPARE(labels(entries),
             QStringList({QStringLiteral("Upgrade Go"), QStringLiteral("Notes"), QStringLiteral("Go notes"),
                          QStringLiteral("Fix login"), QStringLiteral("Review MR"), QStringLiteral("Merge request"),
                          QStringLiteral("Markdown"), QStringLiteral("Docs"), QStringLiteral("Holidays"),
                          QStringLiteral("Flights"), QStringLiteral("https://airline.example.com/"),
                          QStringLiteral("Clean up"), QStringLiteral("Untitled tab group")}));
    QCOMPARE(ids(entries), QStringList({upgradeGo, notes, goNotes, fixLogin, reviewMr, mergeRequest, sketch, docs,
                                        holidays, flights, airline, cleanUp, chores}));
    // A task's detail is "Group › Project"; a tab group's is
    // "Group › Project › Task"; an item's is "Project › Task › Tab group".
    QCOMPARE(details(entries),
             QStringList({QStringLiteral("Work › Backend"), QStringLiteral("Work › Backend › Upgrade Go"),
                          QStringLiteral("Backend › Upgrade Go › Notes"), QStringLiteral("Work › Backend"),
                          QStringLiteral("Work › Backend › Fix login"),
                          QStringLiteral("Backend › Fix login › Review MR"),
                          QStringLiteral("Backend › Fix login › Review MR"),
                          QStringLiteral("Work › Backend › Fix login"), QStringLiteral("Personal › Home"),
                          QStringLiteral("Personal › Home › Holidays"), QStringLiteral("Home › Holidays › Flights"),
                          QStringLiteral("Personal › Home"), QStringLiteral("Personal › Home › Clean up")}));

    // A task opens no tab group.
    const SwitcherEntry &taskEntry = entries[3];
    QCOMPARE(taskEntry.kind, SwitcherEntry::Kind::Task);
    QVERIFY(taskEntry.tabGroupId.isEmpty());
    QVERIFY(taskEntry.address.isEmpty());

    const SwitcherEntry &group = entries[4];
    QCOMPARE(group.kind, SwitcherEntry::Kind::TabGroup);
    QCOMPARE(group.tabGroupId, reviewMr);
    QVERIFY(group.address.isEmpty());

    const SwitcherEntry &page = entries[5];
    QCOMPARE(page.kind, SwitcherEntry::Kind::Item);
    QCOMPARE(page.tabGroupId, reviewMr);
    QCOMPARE(page.address, QStringLiteral("https://gitlab.example.com/mr/42"));
    // A note has no address.
    QCOMPARE(entries[6].kind, SwitcherEntry::Kind::Item);
    QVERIFY(entries[6].address.isEmpty());

    // Done and archived tasks, and their entries, are closed.
    QStringList closed;
    for (const SwitcherEntry &e : entries) {
        if (e.closed)
            closed.append(e.id);
    }
    QCOMPARE(closed, QStringList({upgradeGo, notes, goNotes, cleanUp, chores}));
}

// Focus tab groups come first, in their order, by name, with "Focus" as
// their place; a name match ranks them with the tab groups, after tasks and
// before items.
// Items keep their homes, also when a focus tab group shows them.
void TestSwitcher::focusGroups()
{
    const auto focusGroup = [](const QString &id, const QString &name, int order, const QString &colour,
                               const QStringList &items) {
        FocusGroup g;
        g.id = id;
        g.name = name;
        g.order = order;
        g.colour = colour;
        g.items = items;
        return g;
    };
    model.setFocusGroup(focusGroup(QStringLiteral("f-later"), QStringLiteral("Later"), 1, QStringLiteral("red"), {}));
    model.setFocusGroup(
        focusGroup(QStringLiteral("f-today"), QStringLiteral("Today notes"), 0, QStringLiteral("blue"), {goNotes}));
    model.setFocusGroup(focusGroup(QStringLiteral("f-unnamed"), QString(), 2, QStringLiteral("grey"), {}));
    const std::vector<SwitcherEntry> entries = Switcher::candidates(model, kinds);
    QCOMPARE(labels(entries).mid(0, 3), QStringList({QStringLiteral("Today notes"), QStringLiteral("Later"),
                                                     QStringLiteral("Untitled focus tab group")}));
    QCOMPARE(details(entries).mid(0, 3), QStringList(3, QStringLiteral("Focus")));
    QCOMPARE(entries[0].kind, SwitcherEntry::Kind::FocusGroup);
    QCOMPARE(entries[0].id, QStringLiteral("f-today"));
    QVERIFY(entries[0].tabGroupId.isEmpty());
    QVERIFY(!entries[0].closed);
    QCOMPARE(entries.size(), std::size_t(16));
    for (const SwitcherEntry &e : entries) {
        if (e.id == goNotes)
            QCOMPARE(e.tabGroupId, notes);
    }

    QCOMPARE(labels(Switcher::rank(entries, QStringLiteral("today"))), QStringList({QStringLiteral("Today notes")}));
    // At equal scores, before items.
    const std::vector<SwitcherEntry> tied = {
        entry(SwitcherEntry::Kind::Item, QStringLiteral("alpha"), QStringLiteral("item")),
        entry(SwitcherEntry::Kind::FocusGroup, QStringLiteral("alpha"), QStringLiteral("Focus")),
        entry(SwitcherEntry::Kind::Task, QStringLiteral("alpha"), QStringLiteral("task")),
    };
    QCOMPARE(details(Switcher::rank(tied, QStringLiteral("alpha"))),
             QStringList({QStringLiteral("task"), QStringLiteral("Focus"), QStringLiteral("item")}));

    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.popup(&window.widget);
    switcher.setQuery(QStringLiteral("later"));
    QCOMPARE(switcher.shownLabels(), QStringList({QStringLiteral("Later")}));
    switcher.activateRow(0);
    QCOMPARE(chosen.size(), std::size_t(1));
    QCOMPARE(chosen[0].kind, SwitcherEntry::Kind::FocusGroup);
    QCOMPARE(chosen[0].id, QStringLiteral("f-later"));
}

void TestSwitcher::rankByLabel()
{
    const std::vector<SwitcherEntry> entries = Switcher::candidates(model, kinds);
    QCOMPARE(labels(Switcher::rank(entries, QStringLiteral("flig"))), QStringList({QStringLiteral("Flights")}));
    // Ignoring case; a shorter label wins.
    QCOMPARE(labels(Switcher::rank(entries, QStringLiteral("NOTES"))),
             QStringList({QStringLiteral("Notes"), QStringLiteral("Go notes")}));
    QVERIFY(Switcher::rank(entries, QStringLiteral("nothing like this")).empty());
    // Tasks match by their title.
    QCOMPARE(ids(Switcher::rank(entries, QStringLiteral("holid"))), QStringList({holidays}));
}

void TestSwitcher::rankByAddress()
{
    // The page's title does not match, its address does.
    const std::vector<SwitcherEntry> entries = Switcher::candidates(model, kinds);
    QCOMPARE(ids(Switcher::rank(entries, QStringLiteral("gitlab"))), QStringList({mergeRequest}));
    // Tab groups have no address.
    std::vector<SwitcherEntry> withAddress = {
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("Zeta"), QString(), false, QStringLiteral("alpha")),
        entry(SwitcherEntry::Kind::Item, QStringLiteral("Zeta page"), QString(), false, QStringLiteral("alpha")),
    };
    QCOMPARE(labels(Switcher::rank(withAddress, QStringLiteral("alpha"))), QStringList({QStringLiteral("Zeta page")}));
}

void TestSwitcher::addressPenalty()
{
    // "alpha" scores higher on "alpha" than on "alpha one", but a match on
    // the address scores 32 less, so the label "alpha one" wins.
    const std::vector<SwitcherEntry> entries = {
        entry(SwitcherEntry::Kind::Item, QStringLiteral("Zeta"), QString(), false, QStringLiteral("alpha")),
        entry(SwitcherEntry::Kind::Item, QStringLiteral("alpha one")),
    };
    QCOMPARE(labels(Switcher::rank(entries, QStringLiteral("alpha"))),
             QStringList({QStringLiteral("alpha one"), QStringLiteral("Zeta")}));

    // An item that matches by both keeps the better: its label, with no
    // penalty, ties with a tab group of the same label, which comes first.
    const std::vector<SwitcherEntry> both = {
        entry(SwitcherEntry::Kind::Item, QStringLiteral("alpha"), QStringLiteral("item"), false,
              QStringLiteral("alpha")),
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("alpha"), QStringLiteral("group")),
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("alphas"), QStringLiteral("longer")),
    };
    QCOMPARE(details(Switcher::rank(both, QStringLiteral("alpha"))),
             QStringList({QStringLiteral("group"), QStringLiteral("item"), QStringLiteral("longer")}));
}

void TestSwitcher::tieOrder()
{
    // Equal scores: open before closed, tasks before tab groups, tab groups
    // before items, then by label and detail, ignoring case.
    const std::vector<SwitcherEntry> entries = {
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("xa"), QStringLiteral("closed"), true),
        entry(SwitcherEntry::Kind::Item, QStringLiteral("xa"), QStringLiteral("item")),
        entry(SwitcherEntry::Kind::Task, QStringLiteral("xa"), QStringLiteral("task")),
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("Xb"), QStringLiteral("b")),
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("xa"), QStringLiteral("B")),
        entry(SwitcherEntry::Kind::TabGroup, QStringLiteral("xa"), QStringLiteral("a")),
    };
    QCOMPARE(details(Switcher::rank(entries, QStringLiteral("x"))),
             QStringList({QStringLiteral("task"), QStringLiteral("a"), QStringLiteral("B"), QStringLiteral("b"),
                          QStringLiteral("item"), QStringLiteral("closed")}));
}

void TestSwitcher::emptyQueryPutsClosedLast()
{
    const std::vector<SwitcherEntry> entries = Switcher::candidates(model, kinds);
    QCOMPARE(labels(Switcher::rank(entries, QString())), allLabels);
}

void TestSwitcher::popupListsEverything()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    switcher.popup(&window.widget);
    QCOMPARE(switcher.parentWidget(), &window.widget);
    QVERIFY(switcher.isVisible());
    QCOMPARE(switcher.shownLabels(), allLabels);

    auto *edit = switcher.findChild<QLineEdit *>();
    QVERIFY(edit);
    QCOMPARE(edit->placeholderText(), QStringLiteral("Go to a task, a tab group or a page…"));
    QTRY_VERIFY(edit->hasFocus());
    // Centred near the top of the window.
    QCOMPARE(switcher.width(), 560);
    QCOMPARE(switcher.x(), (800 - 560) / 2);
    QCOMPARE(switcher.y(), 600 / 8);

    // A second popup clears the query.
    switcher.setQuery(QStringLiteral("flig"));
    QCOMPARE(switcher.shownLabels(), QStringList({QStringLiteral("Flights")}));
    switcher.popup(&window.widget);
    QVERIFY(edit->text().isEmpty());
    QCOMPARE(switcher.shownLabels(), allLabels);
}

void TestSwitcher::atMost200Rows()
{
    ModelData data = sampleData();
    std::vector<TabGroup> many;
    for (int i = 0; i < 250; ++i)
        many.push_back(tabGroup(QStringLiteral("tg-many-%1").arg(i), QStringLiteral("Many %1").arg(i)));
    data.tasks.push_back(task(QStringLiteral("t-many"), home, QStringLiteral("Many"), 2, std::move(many)));
    model.reset(std::move(data));
    QCOMPARE(Switcher::rank(Switcher::candidates(model, kinds), QString()).size(), std::size_t(264));

    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    switcher.popup(&window.widget);
    QCOMPARE(switcher.shownLabels().size(), 200);
    QCOMPARE(switcher.findChild<QListWidget *>()->count(), 200);
}

void TestSwitcher::queryFilters()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    switcher.popup(&window.widget);
    QTest::keyClicks(switcher.findChild<QLineEdit *>(), QStringLiteral("gitlab"));
    QCOMPARE(switcher.shownLabels(), QStringList({QStringLiteral("Merge request")}));

    // Nothing matches: the list hides, and Enter does nothing.
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.setQuery(QStringLiteral("nothing like this"));
    QVERIFY(switcher.shownLabels().isEmpty());
    QVERIFY(!switcher.findChild<QListWidget *>()->isVisible());
    QTest::keyClick(switcher.findChild<QLineEdit *>(), Qt::Key_Return);
    QVERIFY(chosen.empty());
    QVERIFY(switcher.isVisible());
}

void TestSwitcher::keysMoveAndEnterChooses()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.popup(&window.widget);
    auto *edit = switcher.findChild<QLineEdit *>();
    auto *list = switcher.findChild<QListWidget *>();
    QCOMPARE(list->currentRow(), 0);

    QTest::keyClick(edit, Qt::Key_Down);
    QCOMPARE(list->currentRow(), 1);
    QTest::keyClick(edit, Qt::Key_Up);
    QTest::keyClick(edit, Qt::Key_Up);
    QCOMPARE(list->currentRow(), 0);
    QTest::keyClick(edit, Qt::Key_PageDown);
    // A page is ten rows.
    QCOMPARE(list->currentRow(), 10);
    QTest::keyClick(edit, Qt::Key_PageDown);
    QCOMPARE(list->currentRow(), int(allLabels.size()) - 1);
    QTest::keyClick(edit, Qt::Key_PageUp);
    QCOMPARE(list->currentRow(), int(allLabels.size()) - 11);
    QTest::keyClick(edit, Qt::Key_PageUp);
    QCOMPARE(list->currentRow(), 0);
    QTest::keyClick(edit, Qt::Key_Down);
    QTest::keyClick(edit, Qt::Key_Down);
    // The keys stay with the switcher: the query is unchanged.
    QVERIFY(edit->text().isEmpty());

    QTest::keyClick(edit, Qt::Key_Return);
    QCOMPARE(chosen.size(), std::size_t(1));
    QCOMPARE(chosen[0].id, mergeRequest);
    QCOMPARE(chosen[0].tabGroupId, reviewMr);
    QVERIFY(!switcher.isVisible());
}

void TestSwitcher::clickChooses()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.popup(&window.widget);
    auto *list = switcher.findChild<QListWidget *>();
    const QRect rect = list->visualItemRect(list->item(6));
    QVERIFY(rect.isValid());
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
    QCOMPARE(chosen.size(), std::size_t(1));
    QCOMPARE(chosen[0].id, flights);
    QCOMPARE(chosen[0].kind, SwitcherEntry::Kind::TabGroup);
    QVERIFY(!switcher.isVisible());
}

void TestSwitcher::activateRow()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.popup(&window.widget);
    switcher.activateRow(99);
    QVERIFY(chosen.empty());
    switcher.activateRow(9);
    QCOMPARE(chosen.size(), std::size_t(1));
    QCOMPARE(chosen[0].id, notes);
    QVERIFY(chosen[0].closed);
    // A task.
    switcher.popup(&window.widget);
    switcher.activateRow(0);
    QCOMPARE(chosen.size(), std::size_t(2));
    QCOMPARE(chosen[1].id, fixLogin);
    QCOMPARE(chosen[1].kind, SwitcherEntry::Kind::Task);
}

void TestSwitcher::escapeHides()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    std::vector<SwitcherEntry> chosen;
    connect(&switcher, &Switcher::activated, this, [&chosen](const SwitcherEntry &e) { chosen.push_back(e); });
    switcher.popup(&window.widget);
    QTest::keyClick(switcher.findChild<QLineEdit *>(), Qt::Key_Escape);
    QVERIFY(!switcher.isVisible());
    QVERIFY(chosen.empty());
}

void TestSwitcher::focusOutHides()
{
    Window window;
    QVERIFY(window.showActive());
    Switcher switcher(model, kinds);
    switcher.popup(&window.widget);
    auto *edit = switcher.findChild<QLineEdit *>();
    QTRY_VERIFY(edit->hasFocus());
    QVERIFY(switcher.isVisible());
    window.other->setFocus();
    QTRY_VERIFY(!switcher.isVisible());
}

void TestSwitcher::popupMovesToAnotherWindow()
{
    Window first;
    QVERIFY(first.showActive());
    Switcher switcher(model, kinds, &first.widget);
    switcher.popup(&first.widget);
    QCOMPARE(switcher.parentWidget(), &first.widget);
    switcher.hide();

    {
        Window second;
        second.widget.resize(400, 300);
        QVERIFY(second.showActive());
        switcher.popup(&second.widget);
        QCOMPARE(switcher.parentWidget(), &second.widget);
        QVERIFY(switcher.isVisible());
        QCOMPARE(switcher.width(), 400 - 2 * 16);

        // It follows the size of the window it is in, not the first one's.
        second.widget.resize(500, 300);
        QTRY_COMPARE(switcher.width(), 500 - 2 * 16);
        first.widget.resize(300, 300);
        QCoreApplication::processEvents();
        QCOMPARE(switcher.width(), 500 - 2 * 16);

        // Back to the first window before the second one goes, as MainWindow
        // keeps one switcher for every window.
        switcher.popup(&first.widget);
        QCOMPARE(switcher.parentWidget(), &first.widget);
        QCOMPARE(switcher.width(), 300 - 2 * 16);
    }
}

QTEST_MAIN(TestSwitcher)
#include "tst_switcher.moc"
