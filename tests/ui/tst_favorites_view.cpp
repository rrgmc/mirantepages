// Tests favorites::entries() and FavoritesView on a model built by hand: the
// favorite items in the sidebar's order, without those in the trash, with
// done tasks' dimmed; the columns; the list following model changes;
// opening a row; and EntityActions::setFavorite(), its menu entries and
// Remove from Favorites in the list. Then the item shortcuts:
// itemshortcuts::entries() and refusal(), the Shortcuts tab, ItemShortcutKeys
// and EntityActions::removeShortcuts().
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/Favorites.h"
#include "ui/FavoritesView.h"
#include "ui/ItemShortcuts.h"

#include <QAction>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QWidget>

#include <memory>

using namespace mirantepages;

namespace {

const QString workId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString homeId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString backendId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString houseId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString loginId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString deployId = QStringLiteral("c0000000-0000-4000-8000-000000000002");
const QString roofId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString oldId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString reviewId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString logsId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString deployGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString roofGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000004");
const QString oldGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000005");
const QString mrId = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString jiraId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString grafanaId = QStringLiteral("e0000000-0000-4000-8000-000000000003");
const QString pipelineId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
const QString tilesId = QStringLiteral("e0000000-0000-4000-8000-000000000005");
const QString archivedId = QStringLiteral("e0000000-0000-4000-8000-000000000006");
const QString entryItemId = QStringLiteral("e0000000-0000-4000-8000-000000000007");

Item item(const QString &id, const QString &title, const QString &url, bool favorite)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = title;
    item.config = QJsonObject{{QStringLiteral("url"), url}};
    item.favorite = favorite;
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

// Home is listed before Work, by order. Of the favorites, Tiles is in Home's
// house › Roof; MR and Grafana in Work's backend; Pipeline is in a trashed
// task and Archived in a done one. Jira is not a favorite.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");

    Group work;
    work.id = workId;
    work.name = QStringLiteral("Work");
    work.order = 1;
    Group home;
    home.id = homeId;
    home.name = QStringLiteral("Home");
    home.order = 0;
    data.groups = {work, home};

    Project backend;
    backend.id = backendId;
    backend.groupId = workId;
    backend.name = QStringLiteral("backend");
    Project house;
    house.id = houseId;
    house.groupId = homeId;
    house.name = QStringLiteral("house");
    data.projects = {backend, house};

    Task login;
    login.id = loginId;
    login.projectId = backendId;
    login.title = QStringLiteral("Fix login");
    login.order = 0;
    login.tabGroups = {
        tabGroup(reviewId, QStringLiteral("Review"),
                 {item(mrId, QStringLiteral("MR"), QStringLiteral("https://gitlab.example/mr/1"), true),
                  item(jiraId, QStringLiteral("Jira"), QStringLiteral("https://jira.example/SW-1"), false)}),
        tabGroup(logsId, QStringLiteral("Logs"),
                 {item(grafanaId, QStringLiteral("Grafana"), QStringLiteral("https://grafana.example/"), true)}),
    };
    Task deploy;
    deploy.id = deployId;
    deploy.projectId = backendId;
    deploy.title = QStringLiteral("Deploy");
    deploy.order = 1;
    deploy.trashedAt = QStringLiteral("2026-12-05T14:30:00Z");
    deploy.tabGroups = {tabGroup(deployGroupId, QStringLiteral("CI"),
                                 {item(pipelineId, QStringLiteral("Pipeline"),
                                       QStringLiteral("https://ci.example/"), true)})};
    Task old;
    old.id = oldId;
    old.projectId = backendId;
    old.title = QStringLiteral("Old");
    old.order = 2;
    old.state = TaskState::Done;
    old.tabGroups = {tabGroup(oldGroupId, QStringLiteral("Before"),
                              {item(archivedId, QStringLiteral("Archived"),
                                    QStringLiteral("https://old.example/"), true)})};
    Task roof;
    roof.id = roofId;
    roof.projectId = houseId;
    roof.title = QStringLiteral("Roof");
    roof.tabGroups = {tabGroup(roofGroupId, QString(),
                               {item(tilesId, QStringLiteral("Tiles"), QStringLiteral("https://tiles.example/"),
                                     true)})};
    data.tasks = {login, deploy, old, roof};

    InboxEntry entry;
    entry.id = QStringLiteral("f0000000-0000-4000-8000-000000000001");
    entry.item = item(entryItemId, QStringLiteral("Filed later"), QStringLiteral("https://later.example/"), false);
    data.inbox = {entry};
    return data;
}

QTreeWidget *listOf(const FavoritesView &view)
{
    return view.findChild<QTreeWidget *>(QStringLiteral("favoritesList"));
}

QTreeWidgetItem *rowOf(const FavoritesView &view, const QString &id)
{
    for (QTreeWidgetItemIterator it(listOf(view)); *it; ++it) {
        if ((*it)->data(0, Qt::UserRole).toString() == id)
            return *it;
    }
    return nullptr;
}

QTreeWidget *keysListOf(const FavoritesView &view)
{
    return view.findChild<QTreeWidget *>(QStringLiteral("shortcutsList"));
}

QStringList actionTexts(const QMenu &menu)
{
    QStringList texts;
    for (const QAction *action : menu.actions()) {
        if (!action->isSeparator())
            texts << action->text();
    }
    return texts;
}

} // namespace

class TestFavoritesView : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir;
    Model model;
    KindRegistry kinds;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;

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
        actions.reset();
        settings.reset();
    }

    void init() { model.reset(modelData()); }

    void entriesInSidebarOrder()
    {
        const std::vector<favorites::Entry> list = favorites::entries(model, kinds);
        QStringList ids;
        for (const favorites::Entry &entry : list)
            ids << entry.itemId;
        // Home before Work; the trashed task's Pipeline is left out; the done
        // task's Archived is kept, closed.
        QCOMPARE(ids, (QStringList{tilesId, mrId, grafanaId, archivedId}));
        QCOMPARE(favorites::count(model), 4);

        const favorites::Entry &mr = list.at(1);
        QCOMPARE(mr.tabGroupId, reviewId);
        QCOMPARE(mr.title, QStringLiteral("MR"));
        QCOMPARE(mr.address, QStringLiteral("https://gitlab.example/mr/1"));
        QCOMPARE(mr.where, QStringLiteral("Work › backend › Fix login › Review"));
        QVERIFY(!mr.closed);
        // A tab group without a name shows the fallback name.
        QCOMPARE(list.at(0).where, QStringLiteral("Home › house › Roof › Untitled tab group"));
        QVERIFY(list.at(3).closed);
    }

    void columns()
    {
        FavoritesView view(model, kinds, *actions);
        QTreeWidget *list = listOf(view);
        QCOMPARE(view.shownIds(), (QStringList{tilesId, mrId, grafanaId, archivedId}));
        QCOMPARE(list->columnCount(), 3);
        QCOMPARE(list->headerItem()->text(0), QStringLiteral("Title"));
        QCOMPARE(list->headerItem()->text(1), QStringLiteral("Where"));
        QCOMPARE(list->headerItem()->text(2), QStringLiteral("Address"));

        const QTreeWidgetItem *grafana = rowOf(view, grafanaId);
        QCOMPARE(grafana->text(0), QStringLiteral("Grafana"));
        QCOMPARE(grafana->text(1), QStringLiteral("Work › backend › Fix login › Logs"));
        QCOMPARE(grafana->text(2), QStringLiteral("https://grafana.example/"));
        QVERIFY(!grafana->icon(0).isNull());

        // The done task's item is dimmed.
        QCOMPARE(rowOf(view, archivedId)->foreground(0).color(),
                 view.palette().color(QPalette::Disabled, QPalette::Text));
    }

    void followsChanges()
    {
        FavoritesView view(model, kinds, *actions);
        view.select({grafanaId});

        actions->setFavorite({jiraId}, true);
        QCOMPARE(view.shownIds(), (QStringList{tilesId, mrId, jiraId, grafanaId, archivedId}));
        // The selection stays on the rows still listed.
        QCOMPARE(view.selectedIds(), QStringList{grafanaId});

        actions->setFavorite({mrId, grafanaId}, false);
        QCOMPARE(view.shownIds(), (QStringList{tilesId, jiraId, archivedId}));
        QVERIFY(view.selectedIds().isEmpty());

        // A rename shows at once.
        Item renamed = *model.item(tilesId);
        renamed.title = QStringLiteral("Roof tiles");
        model.setItem(roofGroupId, renamed);
        QCOMPARE(rowOf(view, tilesId)->text(0), QStringLiteral("Roof tiles"));

        // A task sent to the trash takes its favorites out of the list.
        Task roof = *model.task(roofId);
        roof.trashedAt = QStringLiteral("2026-12-08T10:00:00Z");
        model.setTask(roof);
        QCOMPARE(view.shownIds(), (QStringList{jiraId, archivedId}));
    }

    void opening()
    {
        FavoritesView view(model, kinds, *actions);
        QSignalSpy opened(&view, &FavoritesView::openRequested);
        view.open(grafanaId);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), logsId);
        QCOMPARE(opened.at(0).at(1).toString(), grafanaId);

        // Enter on the current row opens it too.
        QTreeWidget *list = listOf(view);
        list->setCurrentItem(rowOf(view, tilesId));
        emit list->itemActivated(rowOf(view, tilesId), 0);
        QCOMPARE(opened.size(), 2);
        QCOMPARE(opened.at(1).at(0).toString(), roofGroupId);
        QCOMPARE(opened.at(1).at(1).toString(), tilesId);
    }

    void removeFromList()
    {
        FavoritesView view(model, kinds, *actions);
        view.select({mrId, tilesId});
        auto *remove = view.findChild<QAction *>(QStringLiteral("favoritesRemove"));
        QVERIFY(remove);
        remove->trigger();
        QVERIFY(!model.item(mrId)->favorite);
        QVERIFY(!model.item(tilesId)->favorite);
        QCOMPARE(view.shownIds(), (QStringList{grafanaId, archivedId}));
    }

    void setFavorite()
    {
        // An Inbox item and unknown ids are skipped.
        actions->setFavorite({entryItemId, QStringLiteral("nothing")}, true);
        QVERIFY(!model.anyItem(entryItemId)->favorite);

        actions->setFavorite({jiraId}, true);
        QVERIFY(model.item(jiraId)->favorite);
        // The other fields stay.
        QCOMPARE(model.item(jiraId)->title, QStringLiteral("Jira"));
        actions->setFavorite({jiraId}, false);
        QVERIFY(!model.item(jiraId)->favorite);
    }

    void duplicateIsNotFavorite()
    {
        const QString copyId = actions->duplicateItem(mrId);
        QVERIFY(!copyId.isEmpty());
        QVERIFY(!model.item(copyId)->favorite);
        QVERIFY(model.item(mrId)->favorite);
    }

    void favoriteAction()
    {
        {
            QMenu menu;
            actions->addFavoriteAction(&menu, {jiraId});
            QCOMPARE(actionTexts(menu), QStringList{QStringLiteral("Add to Favorites")});
            menu.actions().first()->trigger();
            QVERIFY(model.item(jiraId)->favorite);
        }
        {
            QMenu menu;
            actions->addFavoriteAction(&menu, {jiraId, mrId});
            QCOMPARE(actionTexts(menu), QStringList{QStringLiteral("Remove from Favorites")});
        }
        {
            // One not a favorite: all of them are added.
            QMenu menu;
            actions->setFavorite({jiraId}, false);
            actions->addFavoriteAction(&menu, {jiraId, mrId});
            QCOMPARE(actionTexts(menu), QStringList{QStringLiteral("Add to Favorites")});
        }
        {
            // An Inbox item offers nothing.
            QMenu menu;
            actions->addFavoriteAction(&menu, {entryItemId});
            QVERIFY(menu.actions().isEmpty());
        }
        {
            // The sidebar's item menu holds it.
            QMenu menu;
            actions->fillMenu(&menu, SidebarModel::Kind::Item, grafanaId);
            QVERIFY(actionTexts(menu).contains(QStringLiteral("Remove from Favorites")));
        }
        {
            QMenu menu;
            actions->fillMenu(&menu, SidebarModel::Kind::Favorites, kFavoritesId);
            QCOMPARE(actionTexts(menu), QStringList{QStringLiteral("Open")});
            QSignalSpy open(actions.get(), &EntityActions::openFavoritesRequested);
            menu.actions().first()->trigger();
            QCOMPARE(open.size(), 1);
        }
    }

    // Archived 1, MR and Grafana 2, Tiles 10; Pipeline's task is in the
    // trash, Jira's value is two combinations, and the Inbox item is not
    // in a tab group.
    void giveShortcuts()
    {
        const auto give = [this](const QString &tabGroupId, const QString &id, const QString &keys) {
            Item changed = *model.item(id);
            changed.shortcut = keys;
            model.setItem(tabGroupId, changed);
        };
        give(oldGroupId, archivedId, QStringLiteral("Ctrl+Alt+1"));
        give(reviewId, mrId, QStringLiteral("Ctrl+Alt+2"));
        give(logsId, grafanaId, QStringLiteral("Ctrl+Alt+2"));
        give(roofGroupId, tilesId, QStringLiteral("Ctrl+Alt+0"));
        give(deployGroupId, pipelineId, QStringLiteral("Ctrl+Alt+3"));
        give(reviewId, jiraId, QStringLiteral("Ctrl+A, Ctrl+B"));
        InboxEntry entry = *model.inboxEntries().front();
        entry.item.shortcut = QStringLiteral("Ctrl+Alt+4");
        model.setInboxEntry(entry);
    }

    void shortcutEntries()
    {
        giveShortcuts();
        const std::vector<itemshortcuts::Entry> list = itemshortcuts::entries(model, kinds);
        QStringList ids;
        for (const itemshortcuts::Entry &entry : list)
            ids << entry.itemId;
        // By keys, then in the sidebar's order.
        QCOMPARE(ids, (QStringList{tilesId, archivedId, mrId, grafanaId}));
        QCOMPARE(list.at(1).keys, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_1));
        QVERIFY(list.at(1).closed);
        QVERIFY(!list.at(1).shared);
        QVERIFY(list.at(2).shared);
        QVERIFY(list.at(3).shared);
        QCOMPARE(list.at(2).tabGroupId, reviewId);
        QCOMPARE(list.at(2).where, QStringLiteral("Work › backend › Fix login › Review"));
        QCOMPARE(itemshortcuts::allKeys(model).size(), 3);
        // The first in the sidebar's order opens.
        QCOMPARE(itemshortcuts::itemsWith(model, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_2)),
                 (QStringList{mrId, grafanaId}));
        QVERIFY(itemshortcuts::itemsWith(model, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_3)).isEmpty());
        QVERIFY(itemshortcuts::itemsWith(model, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_4)).isEmpty());
    }

    void shortcutRefusal()
    {
        QVERIFY(itemshortcuts::refusal(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_J)).isEmpty());
        QVERIFY(itemshortcuts::refusal(QKeySequence(Qt::META | Qt::Key_J)).isEmpty());
        QVERIFY(itemshortcuts::refusal(QKeySequence(Qt::Key_F9)).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence(Qt::Key_J)).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence(Qt::SHIFT | Qt::Key_J)).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence(QKeySequence::Paste)).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence(QKeySequence::Find)).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence::fromString(QStringLiteral("Ctrl+A, Ctrl+B"))).isEmpty());
        QVERIFY(!itemshortcuts::refusal(QKeySequence()).isEmpty());

        Item item;
        item.shortcut = QStringLiteral("Ctrl+Alt+J");
        QCOMPARE(itemshortcuts::keysOf(item), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_J));
        QCOMPARE(itemshortcuts::stored(itemshortcuts::keysOf(item)), QStringLiteral("Ctrl+Alt+J"));
        item.shortcut = QStringLiteral("Ctrl+A, Ctrl+B");
        QVERIFY(itemshortcuts::keysOf(item).isEmpty());
        item.shortcut = QStringLiteral("nonsense+++");
        QVERIFY(itemshortcuts::keysOf(item).isEmpty());
    }

    void shortcutsTab()
    {
        giveShortcuts();
        FavoritesView view(model, kinds, *actions);
        QVERIFY(!view.showsShortcuts());
        QCOMPARE(view.shortcutIds(), (QStringList{tilesId, archivedId, mrId, grafanaId}));
        QTreeWidget *list = keysListOf(view);
        QCOMPARE(list->columnCount(), 3);
        QCOMPARE(list->headerItem()->text(0), QStringLiteral("Shortcut"));
        QCOMPARE(list->headerItem()->text(1), QStringLiteral("Title"));
        QCOMPARE(list->headerItem()->text(2), QStringLiteral("Where"));
        const QString two = QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_2).toString(QKeySequence::NativeText);
        QCOMPARE(list->topLevelItem(2)->text(0), QStringLiteral("%1 (shared)").arg(two));
        QCOMPARE(list->topLevelItem(2)->text(1), QStringLiteral("MR"));
        QCOMPARE(list->topLevelItem(1)->text(0),
                 QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_1).toString(QKeySequence::NativeText));

        // Selection and opening act on the tab shown.
        view.showShortcuts(true);
        QVERIFY(view.showsShortcuts());
        view.select({archivedId, tilesId});
        QCOMPARE(view.selectedIds(), (QStringList{tilesId, archivedId}));
        QSignalSpy opened(&view, &FavoritesView::openRequested);
        view.open(mrId);
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), reviewId);

        // Delete takes the selected rows' keys away; the list follows.
        auto *remove = view.findChild<QAction *>(QStringLiteral("shortcutsRemove"));
        QVERIFY(remove);
        remove->trigger();
        QVERIFY(model.item(tilesId)->shortcut.isEmpty());
        QVERIFY(model.item(archivedId)->shortcut.isEmpty());
        QVERIFY(model.item(tilesId)->favorite);
        QCOMPARE(view.shortcutIds(), (QStringList{mrId, grafanaId}));

        // A title prefix shows in both lists.
        Item prefixed = *model.item(mrId);
        prefixed.titlePrefix = QStringLiteral("REVIEW");
        model.setItem(reviewId, prefixed);
        QCOMPARE(list->topLevelItem(0)->text(1), QStringLiteral("REVIEW MR"));
        QCOMPARE(rowOf(view, mrId)->text(0), QStringLiteral("REVIEW MR"));
    }

    void shortcutKeys()
    {
        giveShortcuts();
        QWidget window;
        auto *keys = new ItemShortcutKeys(model, &window);
        QCOMPARE(keys->keys().size(), 3);
        QSignalSpy opened(keys, &ItemShortcutKeys::openRequested);
        QVERIFY(keys->press(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_2)));
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), reviewId);
        QCOMPARE(opened.at(0).at(1).toString(), mrId);
        QVERIFY(!keys->press(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_3)));

        // The model's changes: the other item with the keys opens.
        actions->removeShortcuts({mrId});
        QVERIFY(keys->press(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_2)));
        QCOMPARE(opened.at(1).at(1).toString(), grafanaId);
        actions->removeShortcuts({grafanaId});
        QCOMPARE(keys->keys().size(), 2);

        // Keys the app uses are left to it.
        keys->setAppUses([](const QKeySequence &k) { return k == QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_1); });
        QCOMPARE(keys->keys(), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_0)});
        const QList<QObject *> children = window.findChildren<QObject *>();
        int itemShortcuts = 0;
        for (const QObject *child : children)
            itemShortcuts += ItemShortcutKeys::isItemShortcut(child) ? 1 : 0;
        QCOMPARE(itemShortcuts, 1);
    }

    void removeShortcuts()
    {
        giveShortcuts();
        // The Inbox item and unknown ids are skipped.
        actions->removeShortcuts({entryItemId, QStringLiteral("nothing")});
        QCOMPARE(model.anyItem(entryItemId)->shortcut, QStringLiteral("Ctrl+Alt+4"));

        QMenu one;
        actions->fillShortcutsMenu(&one, {mrId});
        QCOMPARE(actionTexts(one), (QStringList{QStringLiteral("Edit Item…"), QStringLiteral("Remove Shortcut")}));
        QMenu two;
        actions->fillShortcutsMenu(&two, {mrId, grafanaId});
        QCOMPARE(actionTexts(two), QStringList{QStringLiteral("Remove Shortcuts")});
        two.actions().last()->trigger();
        QVERIFY(model.item(mrId)->shortcut.isEmpty());
        QVERIFY(model.item(grafanaId)->shortcut.isEmpty());
        // The other fields stay.
        QVERIFY(model.item(mrId)->favorite);
    }

    void duplicateHasNoShortcut()
    {
        giveShortcuts();
        const QString copyId = actions->duplicateItem(mrId);
        QVERIFY(!copyId.isEmpty());
        QVERIFY(model.item(copyId)->shortcut.isEmpty());
        QCOMPARE(model.item(mrId)->shortcut, QStringLiteral("Ctrl+Alt+2"));
    }

    void favoritesMenu()
    {
        QMenu one;
        actions->fillFavoritesMenu(&one, {mrId});
        QVERIFY(actionTexts(one).contains(QStringLiteral("Edit Item…")));
        QVERIFY(actionTexts(one).contains(QStringLiteral("Copy Address")));
        QCOMPARE(actionTexts(one).last(), QStringLiteral("Remove from Favorites"));

        QMenu two;
        actions->fillFavoritesMenu(&two, {mrId, grafanaId});
        QVERIFY(!actionTexts(two).contains(QStringLiteral("Edit Item…")));
        two.actions().last()->trigger();
        QVERIFY(!model.item(mrId)->favorite);
        QVERIFY(!model.item(grafanaId)->favorite);
    }
};

QTEST_MAIN(TestFavoritesView)
#include "tst_favorites_view.moc"
