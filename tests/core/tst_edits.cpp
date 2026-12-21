// Tests the pure functions of Edits: new entities, nextOrder, the three
// move functions with hidden siblings and clamping, inserting and removing
// tab groups and items, the references of focus tab groups, and
// suggestedName.
#include "core/Edits.h"

#include <QDateTime>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTest>
#include <QUuid>

#include <cstddef>
#include <functional>
#include <utility>

using namespace mirantepages;

namespace {

Group makeGroup(const QString &id, int order)
{
    Group group;
    group.id = id;
    group.name = id;
    group.order = order;
    return group;
}

Project makeProject(const QString &id, int order, bool trashed = false)
{
    Project project;
    project.id = id;
    project.groupId = QStringLiteral("g");
    project.name = id;
    project.order = order;
    if (trashed)
        project.trashedAt = QStringLiteral("2026-01-01T00:00:00Z");
    return project;
}

Task makeTask(const QString &id, int order, TaskState state = TaskState::Active, bool trashed = false)
{
    Task task;
    task.id = id;
    task.projectId = QStringLiteral("p");
    task.title = id;
    task.order = order;
    task.state = state;
    if (trashed)
        task.trashedAt = QStringLiteral("2026-01-01T00:00:00Z");
    return task;
}

Item makeItem(const QString &id)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = id;
    return item;
}

TabGroup makeTabGroup(const QString &id, const QStringList &items = {})
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = id;
    for (const QString &item : items)
        tabGroup.items.push_back(makeItem(item));
    return tabGroup;
}

// tg1 holds i1 and i2, tg2 holds i3, tg3 is empty.
Task sampleTask()
{
    Task task = makeTask(QStringLiteral("t"), 0);
    task.tabGroups = {makeTabGroup(QStringLiteral("tg1"), {QStringLiteral("i1"), QStringLiteral("i2")}),
                      makeTabGroup(QStringLiteral("tg2"), {QStringLiteral("i3")}),
                      makeTabGroup(QStringLiteral("tg3"))};
    return task;
}

template <typename T>
QStringList ids(const std::vector<T> &list)
{
    QStringList result;
    for (const T &entry : list)
        result.append(entry.id);
    return result;
}

QStringList tabGroupIds(const Task &task) { return ids(task.tabGroups); }

QStringList itemIds(const Task &task, std::size_t tabGroup) { return ids(task.tabGroups.at(tabGroup).items); }

// "id:order" for each entry, to check the result of a move at a glance.
template <typename T>
QStringList orders(const std::vector<T> &list)
{
    QStringList result;
    for (const T &entry : list)
        result.append(QStringLiteral("%1:%2").arg(entry.id).arg(entry.order));
    return result;
}

FocusGroup makeFocusGroup(const QString &id, int order, const QStringList &items = {})
{
    FocusGroup group;
    group.id = id;
    group.name = id;
    group.order = order;
    group.items = items;
    return group;
}

QStringList split(const char *ids)
{
    return QString::fromLatin1(ids).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

InboxEntry makeEntry(const QString &id, const QString &suggestedName)
{
    InboxEntry entry;
    entry.id = id;
    entry.item = makeItem(QStringLiteral("item-") + id);
    entry.suggestedName = suggestedName;
    return entry;
}

} // namespace

class TestEdits : public QObject {
    Q_OBJECT
private slots:
    void newIdIsAUuidWithoutBraces()
    {
        const QString a = edits::newId();
        const QString b = edits::newId();
        QVERIFY(!QUuid::fromString(a).isNull());
        QVERIFY(!a.startsWith(QLatin1Char('{')));
        QCOMPARE(a.size(), 36);
        QVERIFY(a != b);
    }

    void nowUtcHasSecondsAndZ()
    {
        const QDateTime before = QDateTime::currentDateTimeUtc().addSecs(-1);
        const QString now = edits::nowUtc();
        const QDateTime after = QDateTime::currentDateTimeUtc().addSecs(1);
        static const QRegularExpression pattern(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}Z$"));
        QVERIFY2(pattern.match(now).hasMatch(), qPrintable(now));
        const QDateTime parsed = QDateTime::fromString(now, Qt::ISODate);
        QVERIFY(parsed.isValid());
        QCOMPARE(parsed.offsetFromUtc(), 0);
        QVERIFY(parsed >= before);
        QVERIFY(parsed <= after);
    }

    void newEntities()
    {
        const Group group = edits::newGroup(QStringLiteral("Work"));
        QVERIFY(!group.id.isEmpty());
        QCOMPARE(group.name, QStringLiteral("Work"));
        QCOMPARE(group.order, 0);
        QVERIFY(group.colour.isEmpty());
        QVERIFY(group.profile.isEmpty());

        const Project project = edits::newProject(QStringLiteral("g1"), QStringLiteral("Site"));
        QVERIFY(!project.id.isEmpty());
        QCOMPARE(project.groupId, QStringLiteral("g1"));
        QCOMPARE(project.name, QStringLiteral("Site"));
        QCOMPARE(project.order, 0);
        QVERIFY(!project.isTrashed());

        const Task task = edits::newTask(QStringLiteral("p1"), QStringLiteral("Fix it"));
        QVERIFY(!task.id.isEmpty());
        QCOMPARE(task.projectId, QStringLiteral("p1"));
        QCOMPARE(task.title, QStringLiteral("Fix it"));
        QCOMPARE(task.state, TaskState::Active);
        QCOMPARE(task.order, 0);
        QVERIFY(task.tabGroups.empty());
        QVERIFY(!task.isTrashed());

        const TabGroup grey = edits::newTabGroup(QStringLiteral("Docs"));
        QVERIFY(!grey.id.isEmpty());
        QCOMPARE(grey.name, QStringLiteral("Docs"));
        QCOMPARE(grey.colour, QStringLiteral("grey"));
        QVERIFY(grey.items.empty());
        QCOMPARE(edits::newTabGroup(QStringLiteral("Docs"), QStringLiteral("blue")).colour, QStringLiteral("blue"));

        const QJsonObject config{{QStringLiteral("url"), QStringLiteral("https://example.com")}};
        const Item item = edits::newItem(QStringLiteral("web"), QStringLiteral("Example"), config);
        QVERIFY(!item.id.isEmpty());
        QCOMPARE(item.kind, QStringLiteral("web"));
        QCOMPARE(item.title, QStringLiteral("Example"));
        QCOMPARE(item.config, config);
        QVERIFY(!item.titleFromPage);
        QVERIFY(item.source.isEmpty());
        QVERIFY(QDateTime::fromString(item.addedAt, Qt::ISODate).isValid());

        const FocusGroup focus = edits::newFocusGroup(QStringLiteral("Release"));
        QVERIFY(!focus.id.isEmpty());
        QCOMPARE(focus.name, QStringLiteral("Release"));
        QCOMPARE(focus.colour, QStringLiteral("grey"));
        QCOMPARE(focus.order, 0);
        QVERIFY(focus.items.isEmpty());
        QCOMPARE(edits::newFocusGroup(QStringLiteral("R"), QStringLiteral("red")).colour, QStringLiteral("red"));

        // Each one gets its own id.
        QVERIFY(edits::newGroup(QString()).id != group.id);
    }

    // What counts as a change of an item for Recent.
    void changesContent()
    {
        Item before = edits::newItem(QStringLiteral("web"), QStringLiteral("Docs"),
                                     QJsonObject{{QStringLiteral("url"), QStringLiteral("https://a.example/")}});
        QVERIFY(!edits::changesContent(before, before));
        const auto changed = [&before](const std::function<void(Item &)> &change) {
            Item after = before;
            change(after);
            return edits::changesContent(before, after);
        };
        QVERIFY(changed([](Item &item) { item.title = QStringLiteral("Other"); }));
        QVERIFY(changed([](Item &item) { item.kind = QStringLiteral("markdown"); }));
        QVERIFY(changed([](Item &item) { item.profile = QStringLiteral("work"); }));
        QVERIFY(changed([](Item &item) { item.icon = QStringLiteral("logo:jira"); }));
        QVERIFY(changed([](Item &item) { item.titlePrefix = QStringLiteral("REVIEW"); }));
        QVERIFY(changed([](Item &item) { item.config.insert(QStringLiteral("url"), QStringLiteral("https://b.example/")); }));
        QVERIFY(changed([](Item &item) { item.config.insert(QStringLiteral("text"), QStringLiteral("note")); }));
        QVERIFY(!changed([](Item &item) { item.config.insert(QStringLiteral("zoom"), 1.25); }));
        QVERIFY(!changed([](Item &item) { item.favorite = true; }));
        QVERIFY(!changed([](Item &item) { item.shortcut = QStringLiteral("Ctrl+Alt+J"); }));
        // A prefix leaves a title that follows the page alone.
        QVERIFY(changed([](Item &item) {
            item.titleFromPage = true;
            item.titlePrefix = QStringLiteral("TESTING");
        }));
        QVERIFY(!changed([](Item &item) { item.changedAt = QStringLiteral("2026-12-11T10:00:00Z"); }));
        QVERIFY(!changed([](Item &item) {
            item.titleFromPage = true;
            item.title = QStringLiteral("Page title");
        }));
    }

    void lastChanged()
    {
        Item item;
        item.addedAt = QStringLiteral("2026-12-01T10:00:00Z");
        QCOMPARE(edits::lastChanged(item), QStringLiteral("2026-12-01T10:00:00Z"));
        item.changedAt = QStringLiteral("2026-12-11T10:00:00Z");
        QCOMPARE(edits::lastChanged(item), QStringLiteral("2026-12-11T10:00:00Z"));
    }

    void nextOrder()
    {
        QCOMPARE(edits::nextOrder({}), 0);
        QCOMPARE(edits::nextOrder({0}), 1);
        QCOMPARE(edits::nextOrder({3, 7, 1}), 8);
        QCOMPARE(edits::nextOrder({-4, -2}), -1);
    }

    // Groups sort by order, then name, then id. b moves to the front.
    void moveGroupRenumbersAndReturnsTheChanged()
    {
        const std::vector<Group> groups{makeGroup(QStringLiteral("a"), 0), makeGroup(QStringLiteral("b"), 1),
                                        makeGroup(QStringLiteral("c"), 2)};
        const std::vector<Group> changed = edits::moveGroup(groups, QStringLiteral("b"), 0);
        QCOMPARE(orders(changed), (QStringList{QStringLiteral("b:0"), QStringLiteral("a:1")}));

        // c moves between a and b.
        QCOMPARE(orders(edits::moveGroup(groups, QStringLiteral("c"), 1)),
                 (QStringList{QStringLiteral("c:1"), QStringLiteral("b:2")}));
    }

    // Orders with gaps and ties are renumbered from 0, so every entry whose
    // number changes comes back.
    void moveGroupRenumbersGapsAndTies()
    {
        std::vector<Group> groups{makeGroup(QStringLiteral("a"), 5), makeGroup(QStringLiteral("b"), 5),
                                  makeGroup(QStringLiteral("c"), 9)};
        groups[1].name = QStringLiteral("A second");   // sorts after "a" by name
        const std::vector<Group> changed = edits::moveGroup(groups, QStringLiteral("c"), 1);
        QCOMPARE(orders(changed), (QStringList{QStringLiteral("a:0"), QStringLiteral("c:1"), QStringLiteral("b:2")}));
    }

    // index counts the others and is clamped at both ends.
    void moveClampsTheIndex()
    {
        const std::vector<Group> groups{makeGroup(QStringLiteral("a"), 0), makeGroup(QStringLiteral("b"), 1),
                                        makeGroup(QStringLiteral("c"), 2)};
        QCOMPARE(orders(edits::moveGroup(groups, QStringLiteral("a"), 99)),
                 (QStringList{QStringLiteral("b:0"), QStringLiteral("c:1"), QStringLiteral("a:2")}));
        QCOMPARE(orders(edits::moveGroup(groups, QStringLiteral("c"), -5)),
                 (QStringList{QStringLiteral("c:0"), QStringLiteral("a:1"), QStringLiteral("b:2")}));
    }

    // The moved entity always comes back, even when its order stays: the
    // caller may have changed its parent. The others come back only when
    // their order changed.
    void movedOneAlwaysReturned()
    {
        const std::vector<Group> groups{makeGroup(QStringLiteral("a"), 0), makeGroup(QStringLiteral("b"), 1)};
        QCOMPARE(orders(edits::moveGroup(groups, QStringLiteral("b"), 1)), QStringList{QStringLiteral("b:1")});

        // A project from another group, its groupId already set and its
        // order already 2, goes last: only it comes back.
        std::vector<Project> siblings{makeProject(QStringLiteral("p1"), 0), makeProject(QStringLiteral("p2"), 1)};
        Project incoming = makeProject(QStringLiteral("new"), 2);
        incoming.groupId = QStringLiteral("g");
        siblings.push_back(incoming);
        const std::vector<Project> changed = edits::moveProject(siblings, QStringLiteral("new"), 2);
        QCOMPARE(orders(changed), QStringList{QStringLiteral("new:2")});
        QCOMPARE(changed.at(0).groupId, QStringLiteral("g"));

        // Placed first, the others move down. A negative index is clamped
        // to 0; it does not mean the end.
        QCOMPARE(orders(edits::moveProject(siblings, QStringLiteral("new"), -1)),
                 (QStringList{QStringLiteral("new:0"), QStringLiteral("p1:1"), QStringLiteral("p2:2")}));
    }

    void moveUnknownIdReturnsNothing()
    {
        const std::vector<Group> groups{makeGroup(QStringLiteral("a"), 3)};
        QVERIFY(edits::moveGroup(groups, QStringLiteral("nope"), 0).empty());
        QVERIFY(edits::moveProject({}, QStringLiteral("nope"), 0).empty());
        QVERIFY(edits::moveTask({}, QStringLiteral("nope"), 0).empty());
    }

    // Trashed projects count among the siblings: index counts them too.
    void moveProjectWithTrashedSiblings()
    {
        const std::vector<Project> siblings{makeProject(QStringLiteral("a"), 0),
                                            makeProject(QStringLiteral("hidden"), 1, true),
                                            makeProject(QStringLiteral("b"), 2), makeProject(QStringLiteral("c"), 3)};
        const std::vector<Project> changed = edits::moveProject(siblings, QStringLiteral("c"), 1);
        QCOMPARE(orders(changed), (QStringList{QStringLiteral("c:1"), QStringLiteral("hidden:2"),
                                               QStringLiteral("b:3")}));
        // The trashed one keeps its trashedAt.
        QVERIFY(changed.at(1).isTrashed());
    }

    // Closed and trashed tasks count among the siblings.
    void moveTaskWithHiddenSiblings()
    {
        const std::vector<Task> siblings{makeTask(QStringLiteral("a"), 0),
                                         makeTask(QStringLiteral("done"), 1, TaskState::Done),
                                         makeTask(QStringLiteral("gone"), 2, TaskState::Active, true),
                                         makeTask(QStringLiteral("b"), 3)};
        QCOMPARE(orders(edits::moveTask(siblings, QStringLiteral("a"), 2)),
                 (QStringList{QStringLiteral("done:0"), QStringLiteral("gone:1"), QStringLiteral("a:2")}));
        QCOMPARE(orders(edits::moveTask(siblings, QStringLiteral("b"), 0)),
                 (QStringList{QStringLiteral("b:0"), QStringLiteral("a:1"), QStringLiteral("done:2"),
                              QStringLiteral("gone:3")}));
    }

    // Siblings given in any order are sorted first.
    void moveSortsTheSiblings()
    {
        const std::vector<Task> siblings{makeTask(QStringLiteral("c"), 2), makeTask(QStringLiteral("a"), 0),
                                         makeTask(QStringLiteral("b"), 1)};
        QCOMPARE(orders(edits::moveTask(siblings, QStringLiteral("c"), 0)),
                 (QStringList{QStringLiteral("c:0"), QStringLiteral("a:1"), QStringLiteral("b:2")}));
    }

    void insertTabGroup()
    {
        const Task task = sampleTask();
        QCOMPARE(tabGroupIds(edits::insertTabGroup(task, makeTabGroup(QStringLiteral("new")), 1)),
                 (QStringList{QStringLiteral("tg1"), QStringLiteral("new"), QStringLiteral("tg2"),
                              QStringLiteral("tg3")}));
        QCOMPARE(tabGroupIds(edits::insertTabGroup(task, makeTabGroup(QStringLiteral("new")), -1)).last(),
                 QStringLiteral("new"));
        QCOMPARE(tabGroupIds(edits::insertTabGroup(task, makeTabGroup(QStringLiteral("new")), 99)).last(),
                 QStringLiteral("new"));
        QCOMPARE(tabGroupIds(edits::insertTabGroup(task, makeTabGroup(QStringLiteral("new")), 0)).first(),
                 QStringLiteral("new"));
    }

    // A tab group the task holds moves; index counts the list without it.
    void insertTabGroupAlreadyThereMovesIt()
    {
        const Task task = sampleTask();
        TabGroup tg1 = task.tabGroups.at(0);
        tg1.name = QStringLiteral("Renamed");
        const Task moved = edits::insertTabGroup(task, tg1, 1);
        QCOMPARE(tabGroupIds(moved),
                 (QStringList{QStringLiteral("tg2"), QStringLiteral("tg1"), QStringLiteral("tg3")}));
        QCOMPARE(moved.tabGroups.at(1).name, QStringLiteral("Renamed"));
        QCOMPARE(itemIds(moved, 1), (QStringList{QStringLiteral("i1"), QStringLiteral("i2")}));
        QCOMPARE(tabGroupIds(edits::insertTabGroup(task, task.tabGroups.at(2), 0)),
                 (QStringList{QStringLiteral("tg3"), QStringLiteral("tg1"), QStringLiteral("tg2")}));
    }

    void removeTabGroup()
    {
        const Task task = sampleTask();
        QCOMPARE(tabGroupIds(edits::removeTabGroup(task, QStringLiteral("tg2"))),
                 (QStringList{QStringLiteral("tg1"), QStringLiteral("tg3")}));
        QCOMPARE(edits::removeTabGroup(task, QStringLiteral("nope")), task);
    }

    void insertItem()
    {
        const Task task = sampleTask();
        QCOMPARE(itemIds(edits::insertItem(task, QStringLiteral("tg1"), makeItem(QStringLiteral("n")), 1), 0),
                 (QStringList{QStringLiteral("i1"), QStringLiteral("n"), QStringLiteral("i2")}));
        QCOMPARE(itemIds(edits::insertItem(task, QStringLiteral("tg1"), makeItem(QStringLiteral("n")), -1), 0),
                 (QStringList{QStringLiteral("i1"), QStringLiteral("i2"), QStringLiteral("n")}));
        QCOMPARE(itemIds(edits::insertItem(task, QStringLiteral("tg1"), makeItem(QStringLiteral("n")), 50), 0),
                 (QStringList{QStringLiteral("i1"), QStringLiteral("i2"), QStringLiteral("n")}));
        QCOMPARE(itemIds(edits::insertItem(task, QStringLiteral("tg3"), makeItem(QStringLiteral("n")), 0), 2),
                 QStringList{QStringLiteral("n")});
        // An unknown tab group changes nothing.
        QCOMPARE(edits::insertItem(task, QStringLiteral("nope"), makeItem(QStringLiteral("n")), 0), task);
    }

    // An item the task holds moves, within its tab group or to another.
    void insertItemAlreadyThereMovesIt()
    {
        const Task task = sampleTask();
        const Item i1 = task.tabGroups.at(0).items.at(0);
        const Task within = edits::insertItem(task, QStringLiteral("tg1"), i1, 1);
        QCOMPARE(itemIds(within, 0), (QStringList{QStringLiteral("i2"), QStringLiteral("i1")}));

        const Task across = edits::insertItem(task, QStringLiteral("tg2"), i1, 0);
        QCOMPARE(itemIds(across, 0), QStringList{QStringLiteral("i2")});
        QCOMPARE(itemIds(across, 1), (QStringList{QStringLiteral("i1"), QStringLiteral("i3")}));

        // To an unknown tab group: the item stays where it was.
        QCOMPARE(edits::insertItem(task, QStringLiteral("nope"), i1, 0), task);
    }

    void removeItem()
    {
        const Task task = sampleTask();
        const Task removed = edits::removeItem(task, QStringLiteral("i2"));
        QCOMPARE(itemIds(removed, 0), QStringList{QStringLiteral("i1")});
        QCOMPARE(itemIds(removed, 1), QStringList{QStringLiteral("i3")});
        QCOMPARE(edits::removeItem(task, QStringLiteral("nope")), task);
    }

    // Focus tab groups sort by order, then id, not by name.
    void moveFocusGroup()
    {
        std::vector<FocusGroup> all{makeFocusGroup(QStringLiteral("b"), 0), makeFocusGroup(QStringLiteral("a"), 0),
                                    makeFocusGroup(QStringLiteral("c"), 4)};
        all[0].name = QStringLiteral("A first by name");
        // Sorted: a, b, c. c moves to the front.
        QCOMPARE(orders(edits::moveFocusGroup(all, QStringLiteral("c"), 0)),
                 (QStringList{QStringLiteral("c:0"), QStringLiteral("a:1"), QStringLiteral("b:2")}));
        // b keeps 0, so only the others come back.
        QCOMPARE(orders(edits::moveFocusGroup(all, QStringLiteral("a"), 99)),
                 (QStringList{QStringLiteral("c:1"), QStringLiteral("a:2")}));
        QVERIFY(edits::moveFocusGroup(all, QStringLiteral("nope"), 0).empty());
    }

    void insertFocusItemsAtTheEnd()
    {
        const FocusGroup group = makeFocusGroup(QStringLiteral("f"), 0, split("a b"));
        QCOMPARE(edits::insertFocusItems(group, split("x y"), QString()).items, split("a b x y"));
        // An id the group does not hold means the end too.
        QCOMPARE(edits::insertFocusItems(group, split("x"), QStringLiteral("nope")).items, split("a b x"));
        QCOMPARE(edits::insertFocusItems(makeFocusGroup(QStringLiteral("f"), 0), split("x"), QString()).items,
                 split("x"));
        // Nothing to add changes nothing.
        QCOMPARE(edits::insertFocusItems(group, {}, QString()), group);
        QCOMPARE(edits::insertFocusItems(group, QStringList{QString()}, QString()), group);
    }

    void insertFocusItemsBeforeAnId()
    {
        const FocusGroup group = makeFocusGroup(QStringLiteral("f"), 0, split("a b c"));
        QCOMPARE(edits::insertFocusItems(group, split("x y"), QStringLiteral("a")).items, split("x y a b c"));
        QCOMPARE(edits::insertFocusItems(group, split("x"), QStringLiteral("c")).items, split("a b x c"));
        // Repeats in the given ids are added once.
        QCOMPARE(edits::insertFocusItems(group, split("x x y"), QStringLiteral("b")).items, split("a x y b c"));
    }

    // Ids already there move, in the given order.
    void insertFocusItemsAlreadyThereMoves()
    {
        const FocusGroup group = makeFocusGroup(QStringLiteral("f"), 0, split("a b c d"));
        QCOMPARE(edits::insertFocusItems(group, split("d a"), QStringLiteral("c")).items, split("b d a c"));
        QCOMPARE(edits::insertFocusItems(group, split("a"), QString()).items, split("b c d a"));
        QCOMPARE(edits::insertFocusItems(group, split("c x"), QStringLiteral("a")).items, split("c x a b d"));
        // Before one of the moved ids: before the next id that stays.
        QCOMPARE(edits::insertFocusItems(group, split("c b"), QStringLiteral("b")).items, split("a c b d"));
        QCOMPARE(edits::insertFocusItems(group, split("d c"), QStringLiteral("c")).items, split("a b d c"));
        // The same place and order: unchanged.
        QCOMPARE(edits::insertFocusItems(group, split("b c"), QStringLiteral("d")), group);
    }

    void removeFocusItems()
    {
        const FocusGroup group = makeFocusGroup(QStringLiteral("f"), 0, split("a b c"));
        QCOMPARE(edits::removeFocusItems(group, split("c a")).items, split("b"));
        QCOMPARE(edits::removeFocusItems(group, split("a b c")).items, QStringList());
        QCOMPARE(edits::removeFocusItems(group, split("nope")), group);
        QCOMPARE(edits::removeFocusItems(group, {}), group);
    }

    // A stored items array kept in extra goes once the list changes; a
    // change that changes nothing keeps it.
    void focusItemsReplaceAStoredArray()
    {
        FocusGroup group = makeFocusGroup(QStringLiteral("f"), 0, split("a b"));
        const QJsonArray stored{QStringLiteral("a"), 7, QStringLiteral("b")};
        group.extra.insert(QStringLiteral("items"), stored);
        QCOMPARE(group.toJson().value(QStringLiteral("items")).toArray(), stored);

        QCOMPARE(edits::removeFocusItems(group, split("x")), group);
        QCOMPARE(edits::insertFocusItems(group, split("b"), QString()), group);

        const FocusGroup removed = edits::removeFocusItems(group, split("a"));
        QVERIFY(!removed.extra.contains(QStringLiteral("items")));
        QCOMPARE(removed.toJson().value(QStringLiteral("items")).toArray(), QJsonArray{QStringLiteral("b")});
        const FocusGroup inserted = edits::insertFocusItems(group, split("c"), QString());
        QVERIFY(!inserted.extra.contains(QStringLiteral("items")));
        QCOMPARE(inserted.toJson().value(QStringLiteral("items")).toArray(),
                 (QJsonArray{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
    }

    void suggestedName()
    {
        const InboxEntry a = makeEntry(QStringLiteral("a"), QStringLiteral("Reading"));
        const InboxEntry b = makeEntry(QStringLiteral("b"), QStringLiteral("Reading"));
        const InboxEntry other = makeEntry(QStringLiteral("c"), QStringLiteral("Shopping"));
        const InboxEntry none = makeEntry(QStringLiteral("d"), QString());

        QCOMPARE(edits::suggestedName({}), QString());
        QCOMPARE(edits::suggestedName({&a}), QStringLiteral("Reading"));
        QCOMPARE(edits::suggestedName({&a, &b}), QStringLiteral("Reading"));
        QCOMPARE(edits::suggestedName({&a, &other}), QString());
        QCOMPARE(edits::suggestedName({&a, &none}), QString());
        QCOMPARE(edits::suggestedName({&none, &a}), QString());
        QCOMPARE(edits::suggestedName({&none}), QString());
        QCOMPARE(edits::suggestedName({&a, nullptr}), QString());
    }
};

QTEST_GUILESS_MAIN(TestEdits)
#include "tst_edits.moc"
