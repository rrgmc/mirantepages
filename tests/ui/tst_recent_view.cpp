// Tests recent::changed(), recent::opened(), RecentlyOpened and RecentView on
// a model built by hand: the items changed last, newest first, without those
// in the trash, with done tasks' dimmed; the items opened on this computer in
// their order; the two tabs, Changed first; the lists following changes;
// opening a row; and Remove from Recent on Opened.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/Recent.h"
#include "ui/RecentView.h"

#include <QAction>
#include <QSignalSpy>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <cstddef>
#include <memory>

using namespace mirantepages;

namespace {

const QString workId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString backendId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString loginId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString deployId = QStringLiteral("c0000000-0000-4000-8000-000000000002");
const QString oldId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString reviewId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString logsId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString deployGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString oldGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000004");
const QString mrId = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString jiraId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString grafanaId = QStringLiteral("e0000000-0000-4000-8000-000000000003");
const QString pipelineId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
const QString archivedId = QStringLiteral("e0000000-0000-4000-8000-000000000005");

Item item(const QString &id, const QString &title, const QString &addedAt, const QString &changedAt = {})
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = title;
    item.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://%1.example/").arg(title.toLower())}};
    item.addedAt = addedAt;
    item.changedAt = changedAt;
    return item;
}

TabGroup tabGroup(const QString &id, const QString &name, std::vector<Item> items)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = name;
    tabGroup.items = std::move(items);
    return tabGroup;
}

// Work › backend holds Fix login (Review: MR, changed on 10 December, and
// Jira, added on 5 December; Logs: Grafana, added on 2 December), Deploy in
// the trash (CI: Pipeline, changed on 11 December) and Old, done (Before:
// Archived, changed on 8 December).
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    Group work;
    work.id = workId;
    work.name = QStringLiteral("Work");
    data.groups = {work};
    Project backend;
    backend.id = backendId;
    backend.groupId = workId;
    backend.name = QStringLiteral("backend");
    data.projects = {backend};

    Task login;
    login.id = loginId;
    login.projectId = backendId;
    login.title = QStringLiteral("Fix login");
    login.tabGroups = {
        tabGroup(reviewId, QStringLiteral("Review"),
                 {item(mrId, QStringLiteral("MR"), QStringLiteral("2026-12-01T10:00:00Z"),
                       QStringLiteral("2026-12-10T10:00:00Z")),
                  item(jiraId, QStringLiteral("Jira"), QStringLiteral("2026-12-05T10:00:00Z"))}),
        tabGroup(logsId, QStringLiteral("Logs"),
                 {item(grafanaId, QStringLiteral("Grafana"), QStringLiteral("2026-12-02T10:00:00Z"))}),
    };
    Task deploy;
    deploy.id = deployId;
    deploy.projectId = backendId;
    deploy.title = QStringLiteral("Deploy");
    deploy.trashedAt = QStringLiteral("2026-12-11T12:00:00Z");
    deploy.tabGroups = {tabGroup(deployGroupId, QStringLiteral("CI"),
                                 {item(pipelineId, QStringLiteral("Pipeline"), QStringLiteral("2026-12-01T10:00:00Z"),
                                       QStringLiteral("2026-12-11T10:00:00Z"))})};
    Task old;
    old.id = oldId;
    old.projectId = backendId;
    old.title = QStringLiteral("Old");
    old.state = TaskState::Done;
    old.tabGroups = {tabGroup(oldGroupId, QStringLiteral("Before"),
                              {item(archivedId, QStringLiteral("Archived"), QStringLiteral("2026-12-01T10:00:00Z"),
                                    QStringLiteral("2026-12-08T10:00:00Z"))})};
    data.tasks = {login, deploy, old};
    return data;
}

QStringList idsOf(const std::vector<recent::Entry> &entries)
{
    QStringList ids;
    for (const recent::Entry &entry : entries)
        ids << entry.itemId;
    return ids;
}

QTreeWidget *listOf(const RecentView &view, const char *name)
{
    return view.findChild<QTreeWidget *>(QString::fromLatin1(name));
}

QTreeWidgetItem *rowOf(QTreeWidget *list, const QString &id)
{
    for (QTreeWidgetItemIterator it(list); *it; ++it) {
        if ((*it)->data(0, Qt::UserRole).toString() == id)
            return *it;
    }
    return nullptr;
}

} // namespace

class TestRecentView : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir;
    Model model;
    KindRegistry kinds;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    std::unique_ptr<RecentlyOpened> opened;

    QString workspaceDir() const { return dir.filePath(QStringLiteral("workspace")); }

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        registerKinds(kinds);
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
    }

    void cleanupTestCase()
    {
        opened.reset();
        actions.reset();
        settings.reset();
    }

    void init()
    {
        model.reset(modelData());
        model.setClock([] { return QStringLiteral("2026-12-11T15:00:00Z"); });
        opened = std::make_unique<RecentlyOpened>(*settings);
        opened->setWorkspace(workspaceDir());
        opened->remove({mrId, jiraId, grafanaId, pipelineId, archivedId, QStringLiteral("gone")});
    }

    void changedNewestFirst()
    {
        const std::vector<recent::Entry> list = recent::changed(model, kinds);
        // The trashed task's Pipeline is left out; the done task's Archived
        // is kept, closed; Jira and Grafana count by when they were added.
        QCOMPARE(idsOf(list), (QStringList{mrId, archivedId, jiraId, grafanaId}));
        const recent::Entry &mr = list.at(0);
        QCOMPARE(mr.tabGroupId, reviewId);
        QCOMPARE(mr.title, QStringLiteral("MR"));
        QCOMPARE(mr.address, QStringLiteral("https://mr.example/"));
        QCOMPARE(mr.where, QStringLiteral("Work › backend › Fix login › Review"));
        QCOMPARE(mr.when, QDateTime(QDate(2026, 12, 10), QTime(10, 0), QTimeZone::UTC));
        QVERIFY(!mr.closed);
        QVERIFY(list.at(1).closed);
    }

    void changedFollowsEdits()
    {
        RecentView view(model, kinds, *actions, *opened);
        QCOMPARE(view.currentTab(), RecentView::Tab::Changed);
        Item grafana = *model.item(grafanaId);
        grafana.title = QStringLiteral("Dashboards");
        model.setItem(logsId, grafana);
        QCOMPARE(view.shownIds(RecentView::Tab::Changed), (QStringList{grafanaId, mrId, archivedId, jiraId}));
        QCOMPARE(rowOf(listOf(view, "recentChangedList"), grafanaId)->text(0), QStringLiteral("Dashboards"));
    }

    void openedInTheirOrder()
    {
        opened->record(jiraId);
        opened->record(pipelineId);
        opened->record(grafanaId);
        opened->record(QStringLiteral("gone"));
        // Pipeline's task is in the trash, and the unknown id has no item.
        QCOMPARE(idsOf(recent::opened(model, kinds, opened->items())), (QStringList{grafanaId, jiraId}));

        RecentView view(model, kinds, *actions, *opened);
        QCOMPARE(view.shownIds(RecentView::Tab::Opened), (QStringList{grafanaId, jiraId}));
        opened->record(jiraId);
        QCOMPARE(view.shownIds(RecentView::Tab::Opened), (QStringList{jiraId, grafanaId}));
        QVERIFY(!rowOf(listOf(view, "recentOpenedList"), jiraId)->text(3).isEmpty());

        // Without a workspace nothing is recorded.
        RecentlyOpened none(*settings);
        none.record(mrId);
        QVERIFY(none.items().empty());
    }

    void tabsAndColumns()
    {
        RecentView view(model, kinds, *actions, *opened);
        // The lists fill when shown, or when read.
        view.show();
        QVERIFY(rowOf(listOf(view, "recentChangedList"), archivedId));
        auto *tabs = view.findChild<QTabWidget *>(QStringLiteral("recentTabs"));
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->tabText(0), QStringLiteral("Changed"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Opened"));
        QTreeWidget *changed = listOf(view, "recentChangedList");
        QCOMPARE(changed->columnCount(), 4);
        QCOMPARE(changed->headerItem()->text(3), QStringLiteral("Changed"));
        QCOMPARE(listOf(view, "recentOpenedList")->headerItem()->text(3), QStringLiteral("Opened"));
        QCOMPARE(rowOf(changed, archivedId)->foreground(0).color(),
                 view.palette().color(QPalette::Disabled, QPalette::Text));
        view.setCurrentTab(RecentView::Tab::Opened);
        QCOMPARE(tabs->currentIndex(), 1);
    }

    void openEmitsTheTabGroup()
    {
        RecentView view(model, kinds, *actions, *opened);
        QSignalSpy requested(&view, &RecentView::openRequested);
        view.open(jiraId);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), reviewId);
        QCOMPARE(requested.at(0).at(1).toString(), jiraId);
    }

    void removeFromOpened()
    {
        opened->record(jiraId);
        opened->record(grafanaId);
        RecentView view(model, kinds, *actions, *opened);
        view.setCurrentTab(RecentView::Tab::Opened);
        view.select({grafanaId});
        QCOMPARE(view.selectedIds(), QStringList{grafanaId});
        auto *remove = view.findChild<QAction *>(QStringLiteral("recentRemove"));
        QVERIFY(remove);
        remove->trigger();
        QCOMPARE(view.shownIds(RecentView::Tab::Opened), QStringList{jiraId});
        QCOMPARE(settings->openedItems(workspaceDir()).size(), std::size_t(1));
        // The item itself stays.
        QVERIFY(model.item(grafanaId));
    }
};

QTEST_MAIN(TestRecentView)
#include "tst_recent_view.moc"
