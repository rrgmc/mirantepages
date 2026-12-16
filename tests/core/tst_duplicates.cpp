// Tests duplicates::find(): web items of tab groups and the Inbox whose
// addresses are the same page, in sets in the order of their first copy;
// closed tasks counted, trashed ones and other kinds left out; and the
// group filter. See docs/ui.md#duplicate-pages and decision 0100.
#include "core/Duplicates.h"

#include "core/GroupFilter.h"
#include "core/Model.h"

#include <QTest>

using namespace mirantepages;

namespace {

Item makeItem(const QString &id, const QString &url, const QString &kind = QStringLiteral("web"))
{
    Item item;
    item.id = id;
    item.kind = kind;
    item.title = id;
    item.config = QJsonObject{{QStringLiteral("url"), url}};
    return item;
}

TabGroup makeTabGroup(const QString &id, std::vector<Item> items)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = id;
    tabGroup.items = std::move(items);
    return tabGroup;
}

Task makeTask(const QString &id, const QString &projectId, int order, std::vector<TabGroup> tabGroups)
{
    Task task;
    task.id = id;
    task.projectId = projectId;
    task.title = id;
    task.order = order;
    task.tabGroups = std::move(tabGroups);
    return task;
}

InboxEntry makeEntry(const QString &id, const QString &itemId, const QString &url, const QString &addedAt,
                     const QString &group = {})
{
    InboxEntry entry;
    entry.id = id;
    entry.item = makeItem(itemId, url);
    entry.item.addedAt = addedAt;
    entry.group = group;
    return entry;
}

// Home is listed before Work, by order. Work's backend has Fix login, with
// Review and Logs; Deploy, in the trash; and Old, done. Home's house has
// Roof. The Inbox holds a Home entry and one of no group.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    Group work;
    work.id = QStringLiteral("work");
    work.name = QStringLiteral("Work");
    work.order = 1;
    Group home;
    home.id = QStringLiteral("home");
    home.name = QStringLiteral("Home");
    home.order = 0;
    data.groups = {work, home};

    Project backend;
    backend.id = QStringLiteral("backend");
    backend.groupId = work.id;
    backend.name = backend.id;
    Project house;
    house.id = QStringLiteral("house");
    house.groupId = home.id;
    house.name = house.id;
    data.projects = {backend, house};

    Task login = makeTask(
        QStringLiteral("login"), backend.id, 0,
        {makeTabGroup(QStringLiteral("review"),
                      {makeItem(QStringLiteral("mr"), QStringLiteral("https://gitlab.example/mr/1")),
                       makeItem(QStringLiteral("grafana"), QStringLiteral("https://grafana.example/"))}),
         // The same pages: another host case and no trailing slash; an
         // empty fragment.
         makeTabGroup(QStringLiteral("logs"),
                      {makeItem(QStringLiteral("grafana2"), QStringLiteral("https://GRAFANA.example")),
                       makeItem(QStringLiteral("mr2"), QStringLiteral("https://gitlab.example/mr/1#")),
                       // Another query is another page.
                       makeItem(QStringLiteral("mrQuery"), QStringLiteral("https://gitlab.example/mr/1?tab=diff")),
                       // Not http or https: never a copy.
                       makeItem(QStringLiteral("ftp"), QStringLiteral("ftp://files.example/")),
                       makeItem(QStringLiteral("ftp2"), QStringLiteral("ftp://files.example/"))})});
    Task deploy = makeTask(QStringLiteral("deploy"), backend.id, 1,
                           {makeTabGroup(QStringLiteral("ci"), {makeItem(QStringLiteral("grafanaTrashed"),
                                                                         QStringLiteral("https://grafana.example/"))})});
    deploy.trashedAt = QStringLiteral("2026-12-05T14:30:00Z");
    Task old = makeTask(QStringLiteral("old"), backend.id, 2,
                        {makeTabGroup(QStringLiteral("before"), {makeItem(QStringLiteral("grafanaDone"),
                                                                          QStringLiteral("https://grafana.example/#"))})});
    old.state = TaskState::Done;
    Task roof = makeTask(
        QStringLiteral("roof"), house.id, 0,
        {makeTabGroup(QStringLiteral("roofGroup"),
                      {makeItem(QStringLiteral("tiles"), QStringLiteral("https://tiles.example/")),
                       // Only web pages count.
                       makeItem(QStringLiteral("note"), QStringLiteral("https://tiles.example/"),
                                QStringLiteral("markdown"))})});
    data.tasks = {login, deploy, old, roof};

    data.inbox = {
        makeEntry(QStringLiteral("entryGrafana"), QStringLiteral("inboxGrafana"), QStringLiteral("https://grafana.example/"),
                  QStringLiteral("2026-12-02T00:00:00Z")),
        makeEntry(QStringLiteral("entryTiles"), QStringLiteral("inboxTiles"), QStringLiteral("https://tiles.example"),
                  QStringLiteral("2026-12-01T00:00:00Z"), home.id),
    };
    return data;
}

// The item ids of each set.
QList<QStringList> idsOf(const std::vector<duplicates::Set> &sets)
{
    QList<QStringList> result;
    for (const duplicates::Set &set : sets) {
        QStringList ids;
        for (const duplicates::Copy &copy : set.copies)
            ids << copy.itemId;
        result << ids;
    }
    return result;
}

} // namespace

class TestDuplicates : public QObject {
    Q_OBJECT

private:
    Model model;

private slots:
    void init() { model.reset(modelData()); }

    void findsSetsInSidebarOrder()
    {
        const std::vector<duplicates::Set> sets = duplicates::find(model);
        // Home's tiles first; then Work's pages by their first copy. The
        // trashed copy and the note are left out; the done one counts; the
        // Inbox's copies come last in each set.
        QCOMPARE(idsOf(sets), (QList<QStringList>{
                                  {QStringLiteral("tiles"), QStringLiteral("inboxTiles")},
                                  {QStringLiteral("mr"), QStringLiteral("mr2")},
                                  {QStringLiteral("grafana"), QStringLiteral("grafana2"),
                                   QStringLiteral("grafanaDone"), QStringLiteral("inboxGrafana")},
                              }));
        QCOMPARE(sets.at(0).key, QStringLiteral("https://tiles.example"));

        // A copy names its tab group, or its Inbox entry.
        const duplicates::Copy &tiles = sets.at(0).copies.at(0);
        QCOMPARE(tiles.tabGroupId, QStringLiteral("roofGroup"));
        QVERIFY(tiles.entryId.isEmpty());
        QVERIFY(!tiles.isInbox());
        const duplicates::Copy &inbox = sets.at(0).copies.at(1);
        QVERIFY(inbox.tabGroupId.isEmpty());
        QCOMPARE(inbox.entryId, QStringLiteral("entryTiles"));
        QVERIFY(inbox.isInbox());
    }

    void inboxCopiesByAddedAt()
    {
        ModelData data = modelData();
        data.inbox.push_back(makeEntry(QStringLiteral("early"), QStringLiteral("inboxEarly"),
                                       QStringLiteral("https://new.example/"), QStringLiteral("2026-11-01T00:00:00Z")));
        data.inbox.push_back(makeEntry(QStringLiteral("late"), QStringLiteral("inboxLate"),
                                       QStringLiteral("https://new.example"), QStringLiteral("2026-12-09T00:00:00Z")));
        model.reset(data);
        // A page saved twice in the Inbox only is a set too.
        QCOMPARE(idsOf(duplicates::find(model)).last(),
                 (QStringList{QStringLiteral("inboxEarly"), QStringLiteral("inboxLate")}));
    }

    void noSetsWithoutCopies()
    {
        ModelData data = modelData();
        data.tasks.clear();
        data.inbox.clear();
        model.reset(data);
        QVERIFY(duplicates::find(model).empty());
    }

    void groupFilter()
    {
        GroupFilter filter(model);
        filter.setGroupId(QStringLiteral("work"));
        // Home's tiles and its Inbox entry are hidden, as is the entry of no
        // group.
        QCOMPARE(idsOf(duplicates::find(model, &filter)),
                 (QList<QStringList>{
                     {QStringLiteral("mr"), QStringLiteral("mr2")},
                     {QStringLiteral("grafana"), QStringLiteral("grafana2"), QStringLiteral("grafanaDone")},
                 }));
        filter.setGroupId(QStringLiteral("home"));
        QCOMPARE(idsOf(duplicates::find(model, &filter)),
                 (QList<QStringList>{{QStringLiteral("tiles"), QStringLiteral("inboxTiles")}}));
    }
};

QTEST_GUILESS_MAIN(TestDuplicates)
#include "tst_duplicates.moc"
