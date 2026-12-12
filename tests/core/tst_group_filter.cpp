// Tests GroupFilter: all groups by default, choosing a group, unknown and
// removed groups, what belongs to a group (projects, tasks, tab groups,
// items, Inbox entries and focus tab groups), the filtered lists, the
// checks without a filter, and the group field of Inbox entries and focus
// tab groups in JSON. See docs/ui.md#group-filter.
#include "core/GroupFilter.h"

#include "core/Model.h"

#include <QSignalSpy>
#include <QTest>

using namespace mirantepages;

namespace {

Group makeGroup(const QString &id)
{
    Group group;
    group.id = id;
    group.name = id;
    return group;
}

Project makeProject(const QString &id, const QString &groupId)
{
    Project project;
    project.id = id;
    project.groupId = groupId;
    project.name = id;
    return project;
}

Item makeItem(const QString &id)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = id;
    return item;
}

Task makeTask(const QString &id, const QString &projectId, const QString &tabGroupId, const QString &itemId)
{
    TabGroup tabGroup;
    tabGroup.id = tabGroupId;
    tabGroup.name = tabGroupId;
    tabGroup.items.push_back(makeItem(itemId));
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = id;
    task.tabGroups.push_back(tabGroup);
    return task;
}

InboxEntry makeEntry(const QString &id, const QString &itemId, const QString &group)
{
    InboxEntry entry;
    entry.id = id;
    entry.item = makeItem(itemId);
    entry.group = group;
    return entry;
}

FocusGroup makeFocus(const QString &id, const QString &group)
{
    FocusGroup focus;
    focus.id = id;
    focus.name = id;
    focus.group = group;
    return focus;
}

// Two groups, each with a project, a task, a tab group and an item; an
// Inbox entry and a focus tab group per group and one of no group.
ModelData sample()
{
    ModelData data;
    data.groups = {makeGroup(QStringLiteral("g1")), makeGroup(QStringLiteral("g2"))};
    data.projects = {makeProject(QStringLiteral("p1"), QStringLiteral("g1")),
                     makeProject(QStringLiteral("p2"), QStringLiteral("g2"))};
    data.tasks = {makeTask(QStringLiteral("t1"), QStringLiteral("p1"), QStringLiteral("tg1"), QStringLiteral("i1")),
                  makeTask(QStringLiteral("t2"), QStringLiteral("p2"), QStringLiteral("tg2"), QStringLiteral("i2"))};
    data.inbox = {makeEntry(QStringLiteral("e1"), QStringLiteral("ie1"), QStringLiteral("g1")),
                  makeEntry(QStringLiteral("e2"), QStringLiteral("ie2"), QStringLiteral("g2")),
                  makeEntry(QStringLiteral("e0"), QStringLiteral("ie0"), QString())};
    data.focusGroups = {makeFocus(QStringLiteral("f1"), QStringLiteral("g1")),
                        makeFocus(QStringLiteral("f0"), QString())};
    return data;
}

QStringList idsOf(const auto &list)
{
    QStringList ids;
    for (const auto *entity : list)
        ids << entity->id;
    ids.sort();
    return ids;
}

} // namespace

class TestGroupFilter : public QObject {
    Q_OBJECT

private slots:
    void allGroupsByDefault()
    {
        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        QVERIFY(filter.isAll());
        QVERIFY(filter.groupId().isEmpty());
        QVERIFY(filter.showsGroup(QStringLiteral("g2")));
        QVERIFY(filter.showsItem(QStringLiteral("i2")));
        QVERIFY(filter.showsItem(QStringLiteral("ie0")));
        QCOMPARE(filter.inboxEntries().size(), std::size_t(3));
        QCOMPARE(filter.focusGroups().size(), std::size_t(2));
    }

    void oneGroupShowsOnlyItsOwn()
    {
        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        QSignalSpy changed(&filter, &GroupFilter::changed);
        filter.setGroupId(QStringLiteral("g1"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(filter.groupId(), QStringLiteral("g1"));

        QVERIFY(filter.showsGroup(QStringLiteral("g1")));
        QVERIFY(!filter.showsGroup(QStringLiteral("g2")));
        QVERIFY(filter.showsProject(QStringLiteral("p1")));
        QVERIFY(!filter.showsProject(QStringLiteral("p2")));
        QVERIFY(filter.showsTask(QStringLiteral("t1")));
        QVERIFY(!filter.showsTask(QStringLiteral("t2")));
        QVERIFY(filter.showsTabGroup(QStringLiteral("tg1")));
        QVERIFY(!filter.showsTabGroup(QStringLiteral("tg2")));
        QVERIFY(filter.showsItem(QStringLiteral("i1")));
        QVERIFY(!filter.showsItem(QStringLiteral("i2")));
        // Inbox items by their entry's group; an entry of no group is hidden.
        QVERIFY(filter.showsItem(QStringLiteral("ie1")));
        QVERIFY(!filter.showsItem(QStringLiteral("ie2")));
        QVERIFY(!filter.showsItem(QStringLiteral("ie0")));
        QVERIFY(!filter.showsItem(QStringLiteral("unknown")));

        QCOMPARE(idsOf(filter.groups()), QStringList{QStringLiteral("g1")});
        QCOMPARE(idsOf(filter.inboxEntries()), QStringList{QStringLiteral("e1")});
        QCOMPARE(idsOf(filter.focusGroups()), QStringList{QStringLiteral("f1")});

        // The same choice again changes nothing.
        filter.setGroupId(QStringLiteral("g1"));
        QCOMPARE(changed.count(), 1);
    }

    void unknownGroupChoosesAll()
    {
        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        filter.setGroupId(QStringLiteral("g1"));
        QSignalSpy changed(&filter, &GroupFilter::changed);
        filter.setGroupId(QStringLiteral("nope"));
        QVERIFY(filter.isAll());
        QCOMPARE(changed.count(), 1);
    }

    void removedGroupChoosesAll()
    {
        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        filter.setGroupId(QStringLiteral("g2"));
        QSignalSpy changed(&filter, &GroupFilter::changed);
        // Another group's removal keeps the choice.
        model.removeGroup(QStringLiteral("g1"));
        QCOMPARE(filter.groupId(), QStringLiteral("g2"));
        QCOMPARE(changed.count(), 0);
        model.removeGroup(QStringLiteral("g2"));
        QVERIFY(filter.isAll());
        QCOMPARE(changed.count(), 1);
    }

    void resetWithoutTheGroupChoosesAll()
    {
        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        filter.setGroupId(QStringLiteral("g1"));
        model.reset(ModelData{});
        QVERIFY(filter.isAll());
    }

    void checksWithoutAFilterShowEverything()
    {
        const InboxEntry entry = makeEntry(QStringLiteral("e"), QStringLiteral("i"), QStringLiteral("g"));
        const FocusGroup focus = makeFocus(QStringLiteral("f"), QStringLiteral("g"));
        QVERIFY(groupfilter::showsGroup(nullptr, QStringLiteral("g")));
        QVERIFY(groupfilter::showsTask(nullptr, QStringLiteral("t")));
        QVERIFY(groupfilter::showsTabGroup(nullptr, QStringLiteral("tg")));
        QVERIFY(groupfilter::showsItem(nullptr, QStringLiteral("i")));
        QVERIFY(groupfilter::showsInboxEntry(nullptr, entry));
        QVERIFY(groupfilter::showsFocusGroup(nullptr, focus));
        QVERIFY(groupfilter::groupOfNew(nullptr).isEmpty());

        Model model;
        model.reset(sample());
        GroupFilter filter(model);
        QVERIFY(groupfilter::groupOfNew(&filter).isEmpty());
        filter.setGroupId(QStringLiteral("g2"));
        QCOMPARE(groupfilter::groupOfNew(&filter), QStringLiteral("g2"));
    }

    void groupFieldInJson()
    {
        InboxEntry entry = makeEntry(QStringLiteral("e"), QStringLiteral("i"), QStringLiteral("g1"));
        QCOMPARE(entry.toJson().value(QStringLiteral("group")).toString(), QStringLiteral("g1"));
        const auto readEntry = InboxEntry::fromJson(entry.toJson());
        QVERIFY(readEntry);
        QCOMPARE(readEntry->group, QStringLiteral("g1"));
        QVERIFY(readEntry->extra.isEmpty());
        entry.group.clear();
        QVERIFY(!entry.toJson().contains(QStringLiteral("group")));

        FocusGroup focus = makeFocus(QStringLiteral("f"), QStringLiteral("g1"));
        QCOMPARE(focus.toJson().value(QStringLiteral("group")).toString(), QStringLiteral("g1"));
        const auto readFocus = FocusGroup::fromJson(focus.toJson());
        QVERIFY(readFocus);
        QCOMPARE(readFocus->group, QStringLiteral("g1"));
        QVERIFY(readFocus->extra.isEmpty());
        focus.group.clear();
        QVERIFY(!focus.toJson().contains(QStringLiteral("group")));
    }
};

QTEST_GUILESS_MAIN(TestGroupFilter)
#include "tst_group_filter.moc"
