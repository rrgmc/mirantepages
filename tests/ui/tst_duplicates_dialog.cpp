// Tests DuplicatesDialog on a model built by hand: a row per set with its
// copies under it, where each copy is, dimmed closed copies, the empty
// state, the list following the model and the group filter, Go To, Remove
// and Keep Only This, and EntityActions::removeCopies() with its question
// and one Undo for items and Inbox entries. See docs/ui.md#duplicate-pages.
#include "core/DeviceSettings.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/DuplicatesDialog.h"
#include "ui/EntityActions.h"

#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <memory>

using namespace mirantepages;

namespace {

Item makeItem(const QString &id, const QString &title, const QString &url)
{
    Item item;
    item.id = id;
    item.kind = QStringLiteral("web");
    item.title = title;
    item.config = QJsonObject{{QStringLiteral("url"), url}};
    return item;
}

TabGroup makeTabGroup(const QString &id, const QString &name, std::vector<Item> items)
{
    TabGroup tabGroup;
    tabGroup.id = id;
    tabGroup.name = name;
    tabGroup.items = std::move(items);
    return tabGroup;
}

// Work › backend holds Fix login, with Review (MR, Grafana) and Logs
// (Grafana again, Jira), and Old, done, with Grafana a third time. The Inbox
// holds MR again. Home › house › Roof holds Tiles, saved once.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    Group work;
    work.id = QStringLiteral("work");
    work.name = QStringLiteral("Work");
    work.order = 0;
    Group home;
    home.id = QStringLiteral("home");
    home.name = QStringLiteral("Home");
    home.order = 1;
    data.groups = {work, home};

    Project backend;
    backend.id = QStringLiteral("backend");
    backend.groupId = work.id;
    backend.name = QStringLiteral("backend");
    Project house;
    house.id = QStringLiteral("house");
    house.groupId = home.id;
    house.name = QStringLiteral("house");
    data.projects = {backend, house};

    Task login;
    login.id = QStringLiteral("login");
    login.projectId = backend.id;
    login.title = QStringLiteral("Fix login");
    login.order = 0;
    login.tabGroups = {
        makeTabGroup(QStringLiteral("review"), QStringLiteral("Review"),
                     {makeItem(QStringLiteral("mr"), QStringLiteral("MR"), QStringLiteral("https://gitlab.example/mr/1")),
                      makeItem(QStringLiteral("grafana"), QStringLiteral("Grafana"),
                               QStringLiteral("https://grafana.example/"))}),
        makeTabGroup(QStringLiteral("logs"), QStringLiteral("Logs"),
                     {makeItem(QStringLiteral("jira"), QStringLiteral("Jira"), QStringLiteral("https://jira.example/")),
                      makeItem(QStringLiteral("grafana2"), QStringLiteral("Grafana logs"),
                               QStringLiteral("https://grafana.example"))}),
    };
    Task old;
    old.id = QStringLiteral("old");
    old.projectId = backend.id;
    old.title = QStringLiteral("Old");
    old.order = 1;
    old.state = TaskState::Done;
    old.tabGroups = {makeTabGroup(QStringLiteral("before"), QStringLiteral("Before"),
                                  {makeItem(QStringLiteral("grafana3"), QStringLiteral("Grafana old"),
                                            QStringLiteral("https://grafana.example/#"))})};
    Task roof;
    roof.id = QStringLiteral("roof");
    roof.projectId = house.id;
    roof.title = QStringLiteral("Roof");
    roof.tabGroups = {makeTabGroup(QStringLiteral("roofGroup"), QStringLiteral("Tiles"),
                                   {makeItem(QStringLiteral("tiles"), QStringLiteral("Tiles"),
                                             QStringLiteral("https://tiles.example/"))})};
    data.tasks = {login, old, roof};

    InboxEntry entry;
    entry.id = QStringLiteral("entry");
    entry.item = makeItem(QStringLiteral("inboxMr"), QStringLiteral("MR from Chrome"),
                          QStringLiteral("https://gitlab.example/mr/1/"));
    entry.item.addedAt = QStringLiteral("2026-12-01T00:00:00Z");
    data.inbox = {entry};
    return data;
}

QTreeWidget *listOf(const DuplicatesDialog &dialog)
{
    return dialog.findChild<QTreeWidget *>(QStringLiteral("duplicatesList"));
}

QTreeWidgetItem *rowOf(const DuplicatesDialog &dialog, const QString &itemId)
{
    const QTreeWidget *list = listOf(dialog);
    for (int i = 0; i < list->topLevelItemCount(); ++i) {
        QTreeWidgetItem *setRow = list->topLevelItem(i);
        for (int j = 0; j < setRow->childCount(); ++j) {
            if (setRow->child(j)->data(0, Qt::UserRole).toString() == itemId)
                return setRow->child(j);
        }
    }
    return nullptr;
}

QPushButton *button(const DuplicatesDialog &dialog, const char *name)
{
    return dialog.findChild<QPushButton *>(QString::fromLatin1(name));
}

const QList<QStringList> allSets{
    {QStringLiteral("mr"), QStringLiteral("inboxMr")},
    {QStringLiteral("grafana"), QStringLiteral("grafana2"), QStringLiteral("grafana3")},
};

} // namespace

class TestDuplicatesDialog : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir;
    Model model;
    KindRegistry kinds;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    QStringList questions;
    QStringList undoTexts;
    bool answer = true;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;

private slots:
    void initTestCase()
    {
        QVERIFY(dir.isValid());
        registerKinds(kinds);
    }

    void init()
    {
        model.reset(modelData());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        questions.clear();
        undoTexts.clear();
        answer = true;
        modifiers = Qt::NoModifier;
        actions->setConfirm([this](const QString &question) {
            questions << question;
            return answer;
        });
        actions->setModifiers([this] { return modifiers; });
        connect(actions.get(), &EntityActions::undoOffered, this, [this](const QString &text) { undoTexts << text; });
    }

    void cleanup()
    {
        actions.reset();
        settings.reset();
    }

    void listsSetsAndCopies()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        QCOMPARE(dialog.windowTitle(), QStringLiteral("Duplicate Pages"));
        QVERIFY(!dialog.isModal());
        QCOMPARE(dialog.shownSets(), allSets);

        const QTreeWidget *list = listOf(dialog);
        QCOMPARE(list->columnCount(), 3);
        QCOMPARE(list->headerItem()->text(0), QStringLiteral("Title"));
        QCOMPARE(list->headerItem()->text(1), QStringLiteral("Where"));
        QCOMPARE(list->headerItem()->text(2), QStringLiteral("Address"));
        // A set row names its first copy and the count, and cannot be
        // selected.
        const QTreeWidgetItem *grafanaSet = list->topLevelItem(1);
        QCOMPARE(grafanaSet->text(0), QStringLiteral("Grafana (3 copies)"));
        QVERIFY(!(grafanaSet->flags() & Qt::ItemIsSelectable));
        QVERIFY(grafanaSet->isExpanded());

        const QTreeWidgetItem *logs = rowOf(dialog, QStringLiteral("grafana2"));
        QCOMPARE(logs->text(0), QStringLiteral("Grafana logs"));
        QCOMPARE(logs->text(1), QStringLiteral("Work › backend › Fix login › Logs"));
        QCOMPARE(logs->text(2), QStringLiteral("https://grafana.example"));
        QVERIFY(!logs->icon(0).isNull());
        QCOMPARE(rowOf(dialog, QStringLiteral("inboxMr"))->text(1), QStringLiteral("Inbox"));
        // The done task's copy is dimmed.
        QCOMPARE(rowOf(dialog, QStringLiteral("grafana3"))->foreground(0).color(),
                 dialog.palette().color(QPalette::Disabled, QPalette::Text));
        QVERIFY(dialog.findChild<QLabel *>(QStringLiteral("duplicatesEmpty"))->isHidden());
    }

    void emptyState()
    {
        ModelData data = modelData();
        data.tasks.clear();
        data.inbox.clear();
        model.reset(data);
        DuplicatesDialog dialog(model, kinds, *actions);
        QVERIFY(dialog.shownSets().isEmpty());
        QVERIFY(!dialog.findChild<QLabel *>(QStringLiteral("duplicatesEmpty"))->isHidden());
        QVERIFY(listOf(dialog)->isHidden());
        // A copy made later shows at once.
        model.reset(modelData());
        QCOMPARE(dialog.shownSets(), allSets);
        QVERIFY(dialog.findChild<QLabel *>(QStringLiteral("duplicatesEmpty"))->isHidden());
    }

    void followsChangesAndFilter()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        dialog.select({QStringLiteral("grafana2")});

        // A new address makes the third copy another page.
        Item moved = *model.item(QStringLiteral("grafana3"));
        moved.config = QJsonObject{{QStringLiteral("url"), QStringLiteral("https://grafana.example/d/2")}};
        model.setItem(QStringLiteral("before"), moved);
        QCOMPARE(dialog.shownSets().at(1), (QStringList{QStringLiteral("grafana"), QStringLiteral("grafana2")}));
        // The selection stays on the copies still listed.
        QCOMPARE(dialog.selectedIds(), QStringList{QStringLiteral("grafana2")});

        // Removing the Inbox entry leaves one MR: no longer a set.
        model.removeInboxEntry(QStringLiteral("entry"));
        QCOMPARE(dialog.shownSets(), (QList<QStringList>{{QStringLiteral("grafana"), QStringLiteral("grafana2")}}));

        // With Home chosen, Work's copies are hidden.
        GroupFilter filter(model);
        dialog.setGroupFilter(&filter);
        QCOMPARE(dialog.shownSets().size(), 1);
        filter.setGroupId(QStringLiteral("home"));
        QVERIFY(dialog.shownSets().isEmpty());
        filter.setGroupId(QString());
        QCOMPARE(dialog.shownSets().size(), 1);
    }

    void goTo()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        QSignalSpy opened(&dialog, &DuplicatesDialog::openRequested);
        QSignalSpy inbox(&dialog, &DuplicatesDialog::openInboxRequested);

        dialog.goTo(QStringLiteral("grafana2"));
        QCOMPARE(opened.size(), 1);
        QCOMPARE(opened.at(0).at(0).toString(), QStringLiteral("logs"));
        QCOMPARE(opened.at(0).at(1).toString(), QStringLiteral("grafana2"));

        // A copy in the Inbox opens the Inbox at its entry.
        dialog.goTo(QStringLiteral("inboxMr"));
        QCOMPARE(inbox.size(), 1);
        QCOMPARE(inbox.at(0).at(0).toString(), QStringLiteral("entry"));

        // Enter on a copy, through the list's activation.
        QTreeWidget *list = listOf(dialog);
        emit list->itemActivated(rowOf(dialog, QStringLiteral("mr")), 0);
        QCOMPARE(opened.size(), 2);
        QCOMPARE(opened.at(1).at(1).toString(), QStringLiteral("mr"));
        // A set row opens nothing.
        emit list->itemActivated(list->topLevelItem(0), 0);
        QCOMPARE(opened.size(), 2);
        QCOMPARE(inbox.size(), 1);
    }

    void buttonsFollowSelection()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        QPushButton *goToButton = button(dialog, "duplicatesGoTo");
        QPushButton *keep = button(dialog, "duplicatesKeep");
        QPushButton *remove = button(dialog, "duplicatesRemove");
        QVERIFY(!goToButton->isEnabled());
        QVERIFY(!keep->isEnabled());
        QVERIFY(!remove->isEnabled());

        dialog.select({QStringLiteral("grafana")});
        QVERIFY(goToButton->isEnabled());
        QVERIFY(keep->isEnabled());
        QVERIFY(remove->isEnabled());
        // No button is the default, so Enter shows the copy.
        QVERIFY(!goToButton->autoDefault());

        dialog.select({QStringLiteral("grafana"), QStringLiteral("inboxMr")});
        QVERIFY(!goToButton->isEnabled());
        QVERIFY(!keep->isEnabled());
        QVERIFY(remove->isEnabled());

        QSignalSpy opened(&dialog, &DuplicatesDialog::openRequested);
        dialog.select({QStringLiteral("grafana")});
        goToButton->click();
        QCOMPARE(opened.size(), 1);
    }

    void removeItemsAndEntriesWithOneUndo()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        dialog.select({QStringLiteral("grafana2"), QStringLiteral("inboxMr")});
        button(dialog, "duplicatesRemove")->click();
        QCOMPARE(questions, QStringList{QStringLiteral("Remove 2 items?")});
        QCOMPARE(undoTexts, QStringList{QStringLiteral("Removed 2 items.")});
        QVERIFY(!model.item(QStringLiteral("grafana2")));
        QVERIFY(!model.inboxEntry(QStringLiteral("entry")));
        QCOMPARE(dialog.shownSets(),
                 (QList<QStringList>{{QStringLiteral("grafana"), QStringLiteral("grafana3")}}));

        // One Undo brings both back, the item at its place.
        actions->undo();
        QVERIFY(model.inboxEntry(QStringLiteral("entry")));
        const TabGroup *logs = model.tabGroup(QStringLiteral("logs"));
        QCOMPARE(logs->items.size(), std::size_t(2));
        QCOMPARE(logs->items.at(1).id, QStringLiteral("grafana2"));
        QCOMPARE(dialog.shownSets(), allSets);
    }

    void removeOneNamesIt()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        dialog.select({QStringLiteral("inboxMr")});
        dialog.removeSelected();
        QCOMPARE(questions, QStringList{QStringLiteral("Remove MR from Chrome?")});
        QCOMPARE(undoTexts, QStringList{QStringLiteral("Removed 'MR from Chrome'.")});
        QVERIFY(!model.inboxEntry(QStringLiteral("entry")));
    }

    void removeAsksUnlessShift()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        // A no keeps everything.
        answer = false;
        dialog.select({QStringLiteral("grafana")});
        dialog.removeSelected();
        QCOMPARE(questions.size(), 1);
        QVERIFY(model.item(QStringLiteral("grafana")));
        QVERIFY(undoTexts.isEmpty());

        // Shift removes without a question.
        modifiers = Qt::ShiftModifier;
        dialog.removeSelected();
        QCOMPARE(questions.size(), 1);
        QVERIFY(!model.item(QStringLiteral("grafana")));
    }

    void keepOnlyThis()
    {
        DuplicatesDialog dialog(model, kinds, *actions);
        dialog.select({QStringLiteral("grafana2")});
        button(dialog, "duplicatesKeep")->click();
        QCOMPARE(questions, QStringList{QStringLiteral("Remove 2 items?")});
        QVERIFY(!model.item(QStringLiteral("grafana")));
        QVERIFY(model.item(QStringLiteral("grafana2")));
        QVERIFY(!model.item(QStringLiteral("grafana3")));
        // The other set stays.
        QCOMPARE(dialog.shownSets(), (QList<QStringList>{{QStringLiteral("mr"), QStringLiteral("inboxMr")}}));

        // Keeping the Inbox's copy removes the tab group's.
        dialog.keepOnly(QStringLiteral("inboxMr"));
        QVERIFY(!model.item(QStringLiteral("mr")));
        QVERIFY(model.inboxEntry(QStringLiteral("entry")));
        QVERIFY(dialog.shownSets().isEmpty());
    }
};

QTEST_MAIN(TestDuplicatesDialog)
#include "tst_duplicates_dialog.moc"
