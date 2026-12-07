// Tests TabGroupView and ItemPlaceholder on a model built by hand: tabs match
// the items by id, views are kept across reorders and additions, the header's
// tint follows the group colour and the palette, the view reports the tab
// group's changes and removal, a moved tab group keeps its view, items moved
// in and out gain and lose tabs, and a tab group of a trashed task closes.
// A tab group gone from every task closes on the next turn of the event loop,
// so a move that arrives source first keeps its view.
#include "core/Model.h"
#include "core/DeviceSettings.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/PageServices.h"
#include "ui/ItemPlaceholder.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace mirantepages;

namespace {

const QString groupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString projectId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString tabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString otherTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString webId = QStringLiteral("e0000000-0000-4000-8000-000000000001");
const QString noteId = QStringLiteral("e0000000-0000-4000-8000-000000000002");
const QString pdfId = QStringLiteral("e0000000-0000-4000-8000-000000000003");
const QString newId = QStringLiteral("e0000000-0000-4000-8000-000000000004");
const QString farItemId = QStringLiteral("e0000000-0000-4000-8000-000000000005");
// A second task in the same project, and a group with a project and a task.
const QString siblingTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000003");
const QString homeGroupId = QStringLiteral("a0000000-0000-4000-8000-000000000002");
const QString homeProjectId = QStringLiteral("b0000000-0000-4000-8000-000000000002");
const QString homeTaskId = QStringLiteral("c0000000-0000-4000-8000-000000000004");
const QString farTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000003");
const QString trashedAt = QStringLiteral("2026-12-07T10:00:00Z");

Item makeItem(const QString &id, const QString &kind, const QString &title, const QJsonObject &config = {})
{
    Item item;
    item.id = id;
    item.kind = kind;
    item.title = title;
    item.config = config;
    return item;
}

Group group(const QString &colour)
{
    Group group;
    group.id = groupId;
    group.name = QStringLiteral("Work");
    group.colour = colour;
    return group;
}

TabGroup tabGroup()
{
    TabGroup tabGroup;
    tabGroup.id = tabGroupId;
    tabGroup.name = QStringLiteral("Review MR 13500");
    tabGroup.colour = QStringLiteral("blue");
    tabGroup.items = {
        makeItem(webId, QStringLiteral("web"), QStringLiteral("MR !13500"),
                 {{QStringLiteral("url"), QStringLiteral("https://gitlab.com/mr/13500")}}),
        makeItem(noteId, QStringLiteral("markdown"), QStringLiteral("Notes"),
                 {{QStringLiteral("text"), QStringLiteral("# Notes")}}),
        makeItem(pdfId, QStringLiteral("pdf"), QStringLiteral("Spec"),
                 {{QStringLiteral("path"), QStringLiteral("files/spec.pdf")}}),
    };
    return tabGroup;
}

Task task(std::vector<TabGroup> tabGroups)
{
    Task task;
    task.id = taskId;
    task.projectId = projectId;
    task.title = QStringLiteral("Release 2.4");
    task.tabGroups = std::move(tabGroups);
    return task;
}

ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.groups = {group(QStringLiteral("#3366cc"))};
    Project project;
    project.id = projectId;
    project.groupId = groupId;
    project.name = QStringLiteral("Backend");
    data.projects = {project};
    TabGroup other;
    other.id = otherTabGroupId;
    other.name = QStringLiteral("Release notes");
    data.tasks = {task({tabGroup(), other})};
    return data;
}

// Adds a sibling task, and a green group Home with a project and a task that
// holds one tab group with one web page.
void addOtherPlaces(Model &model)
{
    Task sibling;
    sibling.id = siblingTaskId;
    sibling.projectId = projectId;
    sibling.title = QStringLiteral("Release 2.5");
    sibling.order = 1;
    model.setTask(sibling);

    Group home;
    home.id = homeGroupId;
    home.name = QStringLiteral("Home");
    home.colour = QStringLiteral("#22c55e");
    home.order = 1;
    model.setGroup(home);
    Project project;
    project.id = homeProjectId;
    project.groupId = homeGroupId;
    project.name = QStringLiteral("House");
    model.setProject(project);
    TabGroup far;
    far.id = farTabGroupId;
    far.name = QStringLiteral("Shopping");
    far.items = {makeItem(farItemId, QStringLiteral("web"), QStringLiteral("Lamps"),
                          {{QStringLiteral("url"), QStringLiteral("https://shop.example.com/lamps")}})};
    Task task;
    task.id = homeTaskId;
    task.projectId = homeProjectId;
    task.title = QStringLiteral("New lamp");
    task.tabGroups = {far};
    model.setTask(task);
}

QStringList tabItems(const TabStrip *strip)
{
    QStringList ids;
    for (int i = 0; i < strip->count(); ++i)
        ids << strip->itemAt(i);
    return ids;
}

QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0x1e, 0x1e, 0x1e));
    palette.setColor(QPalette::WindowText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Base, QColor(0x28, 0x28, 0x28));
    palette.setColor(QPalette::Text, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Button, QColor(0x32, 0x32, 0x32));
    palette.setColor(QPalette::ButtonText, QColor(0xe6, 0xe6, 0xe6));
    palette.setColor(QPalette::Highlight, QColor(0x2f, 0x6f, 0xd0));
    palette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    return palette;
}

QString labelText(const QWidget *view, const QString &name)
{
    const auto *label = view->findChild<QLabel *>(name);
    return label ? label->text() : QStringLiteral("<no label %1>").arg(name);
}

QColor expectedHeader(const QColor &colour)
{
    return tints::mix(QApplication::palette().color(QPalette::Window), colour, tints::itemStripStrength);
}

} // namespace

class TestTabGroupView : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;
    QPalette originalPalette;
    QTemporaryDir dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    std::unique_ptr<PageServices> services;

private slots:
    void initTestCase()
    {
        registerKinds(kinds);
        originalPalette = QApplication::palette();
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        services = std::make_unique<PageServices>(PageServices{model, kinds, *actions, *settings, {}});
    }

    void init() { model.reset(modelData()); }

    void cleanup() { QApplication::setPalette(originalPalette); }

    void tabsMatchItemsInOrder()
    {
        TabGroupView view(*services, tabGroupId);
        QCOMPARE(view.tabGroupId(), tabGroupId);
        TabStrip *strip = view.strip();
        QVERIFY(strip);
        QCOMPARE(tabItems(strip), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(strip->tabText(0), QStringLiteral("MR !13500"));
        QCOMPARE(strip->tabText(1), QStringLiteral("Notes"));
        QCOMPARE(strip->tabText(2), QStringLiteral("Spec"));
        for (int i = 0; i < strip->count(); ++i)
            QVERIFY2(!strip->tabIcon(i).isNull(), qPrintable(QString::number(i)));
        QCOMPARE(strip->indexOfItem(noteId), 1);
        QCOMPARE(strip->indexOfItem(QStringLiteral("nope")), -1);
        QCOMPARE(strip->indexOfItem(QString()), -1);
        QVERIFY(!strip->tabsClosable());
        QVERIFY(!strip->isMovable());
    }

    void onePlaceholderPerItem()
    {
        TabGroupView view(*services, tabGroupId);
        auto *stack = view.findChild<QStackedWidget *>();
        QVERIFY(stack);
        QCOMPARE(stack->count(), 3);
        for (const QString &id : {webId, noteId, pdfId}) {
            QWidget *placeholder = view.viewOf(id);
            QVERIFY(placeholder);
            QVERIFY(qobject_cast<ItemPlaceholder *>(placeholder));
            QVERIFY(stack->indexOf(placeholder) >= 0);
        }
        QCOMPARE(view.viewOf(QStringLiteral("nope")), nullptr);
    }

    void placeholderText()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);
        QCOMPARE(labelText(web, QStringLiteral("title")), QStringLiteral("MR !13500"));
        QCOMPARE(labelText(web, QStringLiteral("kind")), QStringLiteral("Web page"));
        QCOMPARE(labelText(web, QStringLiteral("address")), QStringLiteral("https://gitlab.com/mr/13500"));
        QWidget *note = view.viewOf(noteId);
        QCOMPARE(labelText(note, QStringLiteral("kind")), QStringLiteral("Markdown"));
        QVERIFY(note->findChild<QLabel *>(QStringLiteral("address"))->isHidden());
        QWidget *pdf = view.viewOf(pdfId);
        QCOMPARE(labelText(pdf, QStringLiteral("title")), QStringLiteral("Spec"));
        QCOMPARE(labelText(pdf, QStringLiteral("kind")),
                 QStringLiteral("This item is of the kind 'pdf', which this version of Mirante Pages cannot show."));
        // The item keeps its kind and config.
        QCOMPARE(model.item(pdfId)->kind, QStringLiteral("pdf"));
        QCOMPARE(model.item(pdfId)->config.value(QStringLiteral("path")).toString(), QStringLiteral("files/spec.pdf"));
    }

    void currentItem()
    {
        TabGroupView view(*services, tabGroupId);
        QCOMPARE(view.currentItemId(), webId);
        auto *stack = view.findChild<QStackedWidget *>();
        QCOMPARE(stack->currentWidget(), view.viewOf(webId));

        QSignalSpy spy(&view, &TabGroupView::currentItemChanged);
        view.setCurrentItem(pdfId);
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(view.strip()->currentIndex(), 2);
        QCOMPARE(stack->currentWidget(), view.viewOf(pdfId));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), pdfId);

        // An unknown item changes nothing.
        view.setCurrentItem(QStringLiteral("nope"));
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(spy.count(), 1);

        // A click on a tab makes its item current.
        view.strip()->setCurrentIndex(1);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(stack->currentWidget(), view.viewOf(noteId));
        QCOMPARE(spy.count(), 2);
    }

    void reorderKeepsViews()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QWidget *pdf = view.viewOf(pdfId);

        TabGroup changed = tabGroup();
        std::reverse(changed.items.begin(), changed.items.end());
        model.setTabGroup(taskId, changed);

        QCOMPARE(tabItems(view.strip()), (QStringList{pdfId, noteId, webId}));
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Spec"));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.viewOf(pdfId), pdf);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(view.strip()->currentIndex(), 1);
    }

    void newItemKeepsViews()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QWidget *pdf = view.viewOf(pdfId);

        model.setItem(tabGroupId, makeItem(newId, QStringLiteral("web"), QStringLiteral("Jira SW-1234"),
                                           {{QStringLiteral("url"), QStringLiteral("https://jira.example.com")}}));

        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId, newId}));
        QCOMPARE(view.strip()->tabText(3), QStringLiteral("Jira SW-1234"));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.viewOf(pdfId), pdf);
        QVERIFY(view.viewOf(newId));
        QCOMPARE(view.findChild<QStackedWidget *>()->count(), 4);
        QCOMPARE(view.currentItemId(), webId);
    }

    void renamedItemUpdatesTab()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *note = view.viewOf(noteId);
        Item item = *model.item(noteId);
        item.title = QStringLiteral("Meeting notes");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(1), QStringLiteral("Meeting notes"));
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(labelText(note, QStringLiteral("title")), QStringLiteral("Meeting notes"));
    }

    void removedItemDropsView()
    {
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QPointer<QWidget> note = view.viewOf(noteId);
        QWidget *web = view.viewOf(webId);
        QSignalSpy spy(&view, &TabGroupView::currentItemChanged);

        TabGroup changed = tabGroup();
        changed.items.erase(changed.items.begin() + 1);
        model.setTabGroup(taskId, changed);

        QCOMPARE(tabItems(view.strip()), (QStringList{webId, pdfId}));
        QCOMPARE(view.viewOf(noteId), nullptr);
        QVERIFY(note.isNull());
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.findChild<QStackedWidget *>()->count(), 2);
        // The current item was removed, so another one is current.
        QVERIFY(!view.currentItemId().isEmpty());
        QVERIFY(view.currentItemId() != noteId);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(view.findChild<QStackedWidget *>()->currentWidget(), view.viewOf(view.currentItemId()));
    }

    void otherTaskChangesAreIgnored()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        Task other;
        other.id = QStringLiteral("c0000000-0000-4000-8000-000000000002");
        other.projectId = projectId;
        other.title = QStringLiteral("Other");
        model.setTask(other);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(view.strip()->count(), 3);
    }

    void headerTint()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *header = view.header();
        QVERIFY(header);
        QVERIFY(view.strip()->parentWidget() == header);
        QVERIFY(header->autoFillBackground());
        QCOMPARE(header->palette().color(QPalette::Window), expectedHeader(QColor(QStringLiteral("#3366cc"))));
    }

    void headerFollowsGroupColour()
    {
        TabGroupView view(*services, tabGroupId);
        model.setGroup(group(QStringLiteral("#22c55e")));
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));
    }

    void headerFollowsDarkPalette()
    {
        // Qt sends the palette change to child widgets; the window holds the
        // view as one.
        QWidget window;
        TabGroupView &view = *new TabGroupView(*services, tabGroupId, &window);
        const QColor light = view.header()->palette().color(QPalette::Window);
        // Qt 6.10 delivers the change from the event loop.
        QApplication::setPalette(darkPalette());
        const QColor dark = tints::mix(QColor(0x1e, 0x1e, 0x1e), QColor(QStringLiteral("#3366cc")),
                                       tints::itemStripStrength);
        QTRY_COMPARE(view.header()->palette().color(QPalette::Window), dark);
        QVERIFY(dark != light);
    }

    void tabGroupChanged()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupChanged);

        // An item's change is not the tab group's.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Renamed page");
        model.setItem(tabGroupId, item);
        QCOMPARE(spy.count(), 0);

        TabGroup renamed = *model.tabGroup(tabGroupId);
        renamed.name = QStringLiteral("Review MR 13501");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 1);

        renamed.colour = QStringLiteral("red");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 2);

        // The names above it are in the top tab's tooltip.
        Group work = *model.group(groupId);
        work.name = QStringLiteral("Office");
        model.setGroup(work);
        QCOMPARE(spy.count(), 3);
    }

    void removedWithItsTask()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.removeTask(taskId);
        // Checked again on the next turn of the event loop.
        QCOMPARE(spy.count(), 0);
        QTRY_COMPARE(spy.count(), 1);
        // Later changes do not report it again.
        model.reset(modelData());
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
    }

    void removedFromItsTask()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Task changed = *model.task(taskId);
        changed.tabGroups.erase(changed.tabGroups.begin());
        model.setTask(changed);
        QTRY_COMPARE(spy.count(), 1);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
    }

    void removedWithItsGroup()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.removeGroup(groupId);
        QTRY_COMPARE(spy.count(), 1);
    }

    // A move made elsewhere reloads two task files, the source first: the
    // tab group is gone from every task until the destination arrives.
    void movedSourceFirstKeepsView()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        QSignalSpy current(&view, &TabGroupView::currentItemChanged);

        Task source = *model.task(taskId);
        const TabGroup moved = source.tabGroups.front();
        source.tabGroups.erase(source.tabGroups.begin());
        Task destination = *model.task(homeTaskId);
        destination.tabGroups.push_back(moved);
        model.setTask(source);
        model.setTask(destination);
        QCoreApplication::processEvents();
        QCoreApplication::processEvents();

        QCOMPARE(removed.count(), 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.currentItemId(), noteId);
        QCOMPARE(current.count(), 0);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));

        // The new task's changes reach it; a later removal still closes it.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Moved page");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Moved page"));
        model.removeTask(homeTaskId);
        QTRY_COMPARE(removed.count(), 1);
    }

    void movedToTaskOfOtherGroupKeepsView()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        view.setCurrentItem(noteId);
        QWidget *web = view.viewOf(webId);
        QWidget *note = view.viewOf(noteId);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);

        model.moveTabGroup(tabGroupId, homeTaskId, -1);

        QCOMPARE(removed.count(), 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, noteId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.viewOf(noteId), note);
        QCOMPARE(view.currentItemId(), noteId);
        // The names above it changed, and the tint is the new group's.
        QCOMPARE(changed.count(), 1);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));

        // The new task's changes reach it; the old task's no longer do.
        Item item = *model.item(webId);
        item.title = QStringLiteral("Moved page");
        model.setItem(tabGroupId, item);
        QCOMPARE(view.strip()->tabText(0), QStringLiteral("Moved page"));
        Task old = *model.task(taskId);
        old.title = QStringLiteral("Release 2.4.1");
        model.setTask(old);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(removed.count(), 0);
        model.removeTask(taskId);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(view.strip()->count(), 3);
    }

    void movedInItsGroupKeepsTint()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        const QColor tint = view.header()->palette().color(QPalette::Window);
        QSignalSpy changed(&view, &TabGroupView::tabGroupChanged);
        QSignalSpy removed(&view, &TabGroupView::tabGroupRemoved);
        model.moveTabGroup(tabGroupId, siblingTaskId, 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(changed.count(), 1);   // the task's title is in the tooltip
        QCOMPARE(view.header()->palette().color(QPalette::Window), tint);
        QCOMPARE(view.strip()->count(), 3);
    }

    void projectMovedToOtherGroupRetints()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        Project project = *model.project(projectId);
        project.groupId = homeGroupId;
        model.setProject(project);
        QCOMPARE(view.header()->palette().color(QPalette::Window),
                 expectedHeader(QColor(QStringLiteral("#22c55e"))));
    }

    void itemsMovedOutAndIn()
    {
        addOtherPlaces(model);
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);

        // To the other tab group of the task.
        model.moveItem(noteId, otherTabGroupId, -1);
        QCOMPARE(tabItems(view.strip()), (QStringList{webId, pdfId}));
        QCOMPARE(view.viewOf(noteId), nullptr);

        // Back, first.
        model.moveItem(noteId, tabGroupId, 0);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, pdfId}));
        QVERIFY(view.viewOf(noteId));

        // From a task of another group, and back there.
        model.moveItem(farItemId, tabGroupId, 2);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, farItemId, pdfId}));
        QCOMPARE(view.strip()->tabText(2), QStringLiteral("Lamps"));
        model.moveItem(farItemId, farTabGroupId, -1);
        QCOMPARE(tabItems(view.strip()), (QStringList{noteId, webId, pdfId}));
        QCOMPARE(view.viewOf(webId), web);
        QCOMPARE(view.findChild<QStackedWidget *>()->count(), 3);
    }

    void removedCurrentSelectsNextElsePrevious()
    {
        TabGroupView view(*services, tabGroupId);
        auto *stack = view.findChild<QStackedWidget *>();

        view.setCurrentItem(noteId);
        model.removeItem(noteId);
        QCOMPARE(view.currentItemId(), pdfId);
        QCOMPARE(stack->currentWidget(), view.viewOf(pdfId));

        // The last tab: the one before it.
        model.removeItem(pdfId);
        QCOMPARE(view.currentItemId(), webId);
        QCOMPARE(stack->currentWidget(), view.viewOf(webId));

        // The only tab: none.
        model.removeItem(webId);
        QCOMPARE(view.strip()->count(), 0);
        QCOMPARE(view.currentItemId(), QString());
    }

    void removedCurrentSkipsRemovedNeighbours()
    {
        TabGroupView view(*services, tabGroupId);
        // The current and the next go at once: the first left after them.
        view.setCurrentItem(webId);
        TabGroup changed = tabGroup();
        changed.items.erase(changed.items.begin(), changed.items.begin() + 2);
        model.setTabGroup(taskId, changed);
        QCOMPARE(view.currentItemId(), pdfId);

        // The current and the one before it go, with none after: the one
        // before them.
        model.reset(modelData());
        view.setCurrentItem(pdfId);
        changed = tabGroup();
        changed.items.erase(changed.items.begin() + 1, changed.items.end());
        model.setTabGroup(taskId, changed);
        QCOMPARE(view.currentItemId(), webId);
    }

    void removedWhenTaskTrashed()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Task task = *model.task(taskId);
        task.trashedAt = trashedAt;
        model.setTask(task);
        QCOMPARE(spy.count(), 1);
        // The tab group is still in the model; only its view closes.
        QVERIFY(model.tabGroup(tabGroupId));
    }

    void removedWhenProjectTrashed()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        Project project = *model.project(projectId);
        project.trashedAt = trashedAt;
        model.setProject(project);
        QCOMPARE(spy.count(), 1);
    }

    void removedWhenMovedToTrashedTask()
    {
        addOtherPlaces(model);
        Task sibling = *model.task(siblingTaskId);
        sibling.trashedAt = trashedAt;
        model.setTask(sibling);
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.moveTabGroup(tabGroupId, siblingTaskId, -1);
        QCOMPARE(spy.count(), 1);
    }

    void removedByReset()
    {
        TabGroupView view(*services, tabGroupId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        ModelData data = modelData();
        data.tasks.front().tabGroups.erase(data.tasks.front().tabGroups.begin());
        model.reset(data);
        QTRY_COMPARE(spy.count(), 1);
    }

    void keptByReset()
    {
        TabGroupView view(*services, tabGroupId);
        QWidget *web = view.viewOf(webId);
        QSignalSpy spy(&view, &TabGroupView::tabGroupRemoved);
        model.reset(modelData());
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 0);
        QCOMPARE(view.viewOf(webId), web);
    }
};

QTEST_MAIN(TestTabGroupView)
#include "tst_tab_group_view.moc"
