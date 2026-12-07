// Tests TabArea, the TopTabBar's events and DetachedWindow on a model built by
// hand, with fake kinds whose views make no pages: opening, closing and taking
// tabs, tab groups in the trash, a queued removal, the current tab,
// tabsChanged, the top tab's text, dot and tooltip,
// the tab menu and its commands, item drops, dragging a tab out of the bar,
// the window shortcuts, and a detached window's title, emptying and closing.
#include "../support/WebTestMain.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/DetachedWindow.h"
#include "ui/DragData.h"
#include "ui/EntityActions.h"
#include "ui/PageServices.h"
#include "ui/SidebarModel.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/TopTabBar.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QPointer>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

class FakeView : public ItemView {
    Q_OBJECT
public:
    explicit FakeView(ItemContext &context) : url(context.config().value(QStringLiteral("url")).toString()) {}
    QUrl currentUrl() const override { return url; }
    QUrl url;
};

class FakeWebKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("web"); }
    QString name() const override { return QStringLiteral("Web page"); }
    QString iconName() const override { return QStringLiteral("page"); }
    QString address(const QJsonObject &config) const override
    {
        return config.value(QStringLiteral("url")).toString();
    }
    bool acceptsUrl(const QUrl &url) const override { return url.scheme().startsWith(QStringLiteral("http")); }
    QJsonObject configFromUrl(const QUrl &url) const override { return {{QStringLiteral("url"), url.toString()}}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &config) const override { return QUrl(address(config)).host(); }
    bool usesProfile() const override { return true; }
    QStringList viewKeys() const override { return {QStringLiteral("url")}; }
    ItemView *createView(ItemContext &context) const override { return new FakeView(context); }
};

class FakeNoteKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("markdown"); }
    QString name() const override { return QStringLiteral("Markdown"); }
    QString iconName() const override { return QStringLiteral("note"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Notes"); }
    ItemView *createView(ItemContext &context) const override { return new FakeView(context); }
};

const QString groupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString projectId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString firstId = QStringLiteral("d0000000-0000-4000-8000-000000000001");    // Review, three pages
const QString secondId = QStringLiteral("d0000000-0000-4000-8000-000000000002");   // Release notes, one page
const QString thirdId = QStringLiteral("d0000000-0000-4000-8000-000000000003");    // Mockups, empty

QString pageId(int n) { return QStringLiteral("e0000000-0000-4000-8000-00000000000%1").arg(n); }

Item page(int n)
{
    Item item;
    item.id = pageId(n);
    item.kind = QStringLiteral("web");
    item.title = QStringLiteral("Page %1").arg(n);
    item.config = {{QStringLiteral("url"), QStringLiteral("https://example.com/%1").arg(n)}};
    return item;
}

ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    Group group;
    group.id = groupId;
    group.name = QStringLiteral("Work");
    data.groups = {group};
    Project project;
    project.id = projectId;
    project.groupId = groupId;
    project.name = QStringLiteral("Backend");
    data.projects = {project};
    TabGroup first;
    first.id = firstId;
    first.name = QStringLiteral("Review");
    first.colour = QStringLiteral("blue");
    first.items = {page(1), page(2), page(3)};
    TabGroup second;
    second.id = secondId;
    second.name = QStringLiteral("Release notes");
    second.items = {page(4)};
    TabGroup third;
    third.id = thirdId;
    third.name = QStringLiteral("Mockups");
    Task task;
    task.id = taskId;
    task.projectId = projectId;
    task.title = QStringLiteral("Release 2.4");
    task.tabGroups = {first, second, third};
    data.tasks = {task};
    return data;
}

QStringList itemIds(const Model &model, const QString &tabGroupId)
{
    QStringList ids;
    if (const TabGroup *tabGroup = model.tabGroup(tabGroupId)) {
        for (const Item &item : tabGroup->items)
            ids << item.id;
    }
    return ids;
}

QAction *actionOf(const QWidget &widget, const QString &name)
{
    return widget.findChild<QAction *>(name, Qt::FindDirectChildrenOnly);
}

// Opens the top tab menu of index and reads its entries ("-" for a
// separator), triggers the entry named trigger if any, and deletes the menu.
QStringList menuTexts(TabArea &area, int index, const QString &trigger = {})
{
    emit area.tabBar()->menuRequested(index, QPoint(10, 10));
    auto *menu = area.findChild<QMenu *>(QStringLiteral("topTabMenu"));
    if (!menu)
        return {QStringLiteral("<no menu>")};
    QStringList texts;
    QAction *chosen = nullptr;
    for (QAction *action : menu->actions()) {
        texts << (action->isSeparator() ? QStringLiteral("-") : action->text());
        if (!action->isSeparator() && action->text() == trigger)
            chosen = action;
    }
    if (chosen)
        chosen->trigger();
    delete menu;
    return texts;
}

} // namespace

class TestTabArea : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;
    QTemporaryDir dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    std::unique_ptr<PageServices> services;
    QStringList questions;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;

private slots:
    void initTestCase()
    {
        kinds.add(std::make_unique<FakeWebKind>());
        kinds.add(std::make_unique<FakeNoteKind>());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        actions->setConfirm([this](const QString &question) {
            questions << question;
            return true;
        });
        actions->setModifiers([this] { return modifiers; });
        actions->setInform([](const QString &) {});
        actions->setExec([](QDialog &) { return false; });
        services = std::make_unique<PageServices>(PageServices{model, kinds, *actions, *settings, {}});
    }

    void init()
    {
        model.reset(modelData());
        questions.clear();
        modifiers = Qt::NoModifier;
    }

    void startsEmpty()
    {
        TabArea area(*services, true);
        QVERIFY(area.openTabs().isEmpty());
        QCOMPARE(area.currentTab(), QString());
        QCOMPARE(area.currentTabGroupView(), nullptr);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        QVERIFY(pages);
        auto *label = qobject_cast<QLabel *>(pages->currentWidget());
        QVERIFY(label);
        QCOMPARE(label->text(), QStringLiteral("Open a tab group from the sidebar."));
        QCOMPARE(area.tabBar()->objectName(), QStringLiteral("topTabBar"));

        // A detached window's area shows no text.
        TabArea detached(*services, false);
        auto *detachedLabel = qobject_cast<QLabel *>(
            detached.findChild<QStackedWidget *>(QStringLiteral("pages"))->currentWidget());
        QVERIFY(detachedLabel);
        QCOMPARE(detachedLabel->text(), QString());
    }

    void openAfterCurrentAndSelectAgain()
    {
        TabArea area(*services, true);
        TabGroupView *first = area.openTabGroup(firstId);
        QVERIFY(first);
        QCOMPARE(first->tabGroupId(), firstId);
        TabGroupView *second = area.openTabGroup(secondId);
        QCOMPARE(area.openTabs(), (QStringList{firstId, secondId}));
        QCOMPARE(area.currentTab(), secondId);
        QCOMPARE(area.currentTabGroupView(), second);

        area.setCurrentTab(firstId);
        QCOMPARE(area.currentTabGroupView(), first);
        area.openTabGroup(thirdId);
        QCOMPARE(area.openTabs(), (QStringList{firstId, thirdId, secondId}));

        // Opening again selects it, at the item given.
        QCOMPARE(area.openTabGroup(firstId, pageId(3)), first);
        QCOMPARE(area.openTabs(), (QStringList{firstId, thirdId, secondId}));
        QCOMPARE(area.currentTab(), firstId);
        QCOMPARE(first->currentItemId(), pageId(3));
        QCOMPARE(area.view(firstId), first);
        QCOMPARE(area.tabGroupView(secondId), second);

        // An unknown tab group opens nothing.
        QCOMPARE(area.openTabGroup(QStringLiteral("d0000000-0000-4000-8000-000000000099")), nullptr);
        QCOMPARE(area.openTabs().size(), 3);
    }

    void openAtItem()
    {
        TabArea area(*services, true);
        TabGroupView *view = area.openTabGroup(firstId, pageId(2));
        QCOMPARE(view->currentItemId(), pageId(2));
        QCOMPARE(view->strip()->currentIndex(), 1);
    }

    void topTabShowsDotNameAndPath()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        TopTabBar *bar = area.tabBar();
        QCOMPARE(bar->idAt(0), firstId);
        QCOMPARE(bar->tabText(0), QStringLiteral("Review"));
        QVERIFY(isColourDot(bar->tabIcon(0)));
        QCOMPARE(bar->tabToolTip(0), QStringLiteral("Work / Backend / Release 2.4"));
        QCOMPARE(area.windowTitle(), QStringLiteral("Review"));

        // The tab follows the tab group.
        TabGroup renamed = *model.tabGroup(firstId);
        renamed.name = QStringLiteral("Review MR");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(bar->tabText(0), QStringLiteral("Review MR"));
        QCOMPARE(area.windowTitle(), QStringLiteral("Review MR"));
        Task task = *model.task(taskId);
        task.title = QStringLiteral("Release 2.5");
        model.setTask(task);
        QCOMPARE(bar->tabToolTip(0), QStringLiteral("Work / Backend / Release 2.5"));
    }

    void otherViewsKeepTheirText()
    {
        TabArea area(*services, true);
        auto *label = new QLabel(QStringLiteral("inbox"));
        area.addTab(kInboxId, label, QIcon(), QStringLiteral("Inbox"));
        QCOMPARE(area.openTabs(), QStringList{kInboxId});
        QCOMPARE(area.tabBar()->tabText(0), QStringLiteral("Inbox"));
        QCOMPARE(area.view(kInboxId), label);
        QCOMPARE(area.tabGroupView(kInboxId), nullptr);
        QCOMPARE(area.currentTabGroupView(), nullptr);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        QCOMPARE(pages->currentWidget(), label);
        // The same id is not added twice.
        auto *other = new QLabel;
        area.addTab(kInboxId, other, QIcon(), QStringLiteral("Other"));
        QCOMPARE(area.openTabs(), QStringList{kInboxId});
        delete other;
    }

    void closeDropsView()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        QPointer<TabGroupView> view = area.tabGroupView(secondId);
        QSignalSpy emptied(&area, &TabArea::emptied);
        area.closeTab(secondId);
        QCOMPARE(area.openTabs(), QStringList{firstId});
        QCOMPARE(area.tabGroupView(secondId), nullptr);
        QTRY_VERIFY(view.isNull());
        QCOMPARE(area.currentTab(), firstId);
        QCOMPARE(emptied.count(), 0);
        // Nothing in the workspace changes.
        QVERIFY(model.tabGroup(secondId));

        area.closeTab(firstId);
        QVERIFY(area.openTabs().isEmpty());
        QCOMPARE(emptied.count(), 1);
        // An id that is not open changes nothing.
        area.closeTab(firstId);
        QCOMPARE(emptied.count(), 1);
    }

    void closeButtonAndMiddleClick()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        area.openTabGroup(thirdId);
        area.resize(800, 600);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        TopTabBar *bar = area.tabBar();
        emit bar->tabCloseRequested(bar->indexOfTab(secondId));
        QCOMPARE(area.openTabs(), (QStringList{firstId, thirdId}));
        QTest::mouseClick(bar, Qt::MiddleButton, {}, bar->tabRect(bar->indexOfTab(firstId)).center());
        QCOMPARE(area.openTabs(), QStringList{thirdId});
    }

    void closeAll()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        QSignalSpy emptied(&area, &TabArea::emptied);
        area.closeAll();
        QVERIFY(area.openTabs().isEmpty());
        QCOMPARE(emptied.count(), 1);
    }

    void takeKeepsView()
    {
        TabArea area(*services, true);
        TabGroupView *first = area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        QSignalSpy emptied(&area, &TabArea::emptied);
        QCOMPARE(area.takeTab(QStringLiteral("nope")), nullptr);

        QWidget *taken = area.takeTab(firstId);
        QCOMPARE(taken, first);
        QCOMPARE(taken->parent(), nullptr);
        QCOMPARE(area.openTabs(), QStringList{secondId});
        QCOMPARE(emptied.count(), 0);

        // Another area takes it, with its signals.
        TabArea other(*services, false);
        other.addTab(firstId, taken);
        QCOMPARE(other.openTabs(), QStringList{firstId});
        QCOMPARE(other.tabGroupView(firstId), first);
        QCOMPARE(other.tabBar()->tabText(0), QStringLiteral("Review"));
        QVERIFY(isColourDot(other.tabBar()->tabIcon(0)));
        TabGroup renamed = *model.tabGroup(firstId);
        renamed.name = QStringLiteral("Moved");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(other.tabBar()->tabText(0), QStringLiteral("Moved"));

        QWidget *last = area.takeTab(secondId);
        QVERIFY(last);
        QCOMPARE(emptied.count(), 1);
        delete last;
    }

    void removedTabGroupClosesTab()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        Task task = *model.task(taskId);
        task.tabGroups.erase(task.tabGroups.begin() + 1);
        model.setTask(task);
        QTRY_COMPARE(area.openTabs(), QStringList{firstId});
    }

    // A tab group view may say its tab group is gone in a queued call, made
    // before its tab was added or before it moved to another area. The area
    // that has it then closes its tab.
    void queuedRemovalClosesTab()
    {
        TabArea area(*services, true);
        auto *view = new TabGroupView(*services, firstId);
        QMetaObject::invokeMethod(view, [view] { emit view->tabGroupRemoved(); }, Qt::QueuedConnection);
        area.addTab(firstId, view);
        QCOMPARE(area.openTabs(), QStringList{firstId});
        QTRY_VERIFY(area.openTabs().isEmpty());

        TabArea other(*services, false);
        area.openTabGroup(firstId);
        TabGroupView *moving = area.openTabGroup(secondId);
        QMetaObject::invokeMethod(moving, [moving] { emit moving->tabGroupRemoved(); }, Qt::QueuedConnection);
        other.addTab(secondId, area.takeTab(secondId));
        QCOMPARE(other.openTabs(), QStringList{secondId});
        QTRY_VERIFY(other.openTabs().isEmpty());
        QCOMPARE(area.openTabs(), QStringList{firstId});
    }

    void trashedTaskDoesNotOpen()
    {
        Task task = *model.task(taskId);
        task.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
        model.setTask(task);
        TabArea area(*services, true);
        QCOMPARE(area.openTabGroup(firstId), nullptr);
        QVERIFY(area.openTabs().isEmpty());
    }

    void tabsChangedOnEveryChange()
    {
        TabArea area(*services, true);
        QSignalSpy spy(&area, &TabArea::tabsChanged);
        area.openTabGroup(firstId);
        QVERIFY(spy.count() >= 1);
        spy.clear();
        area.openTabGroup(secondId);
        QVERIFY(spy.count() >= 1);
        spy.clear();
        area.setCurrentTab(firstId);
        QVERIFY(spy.count() >= 1);
        spy.clear();
        area.tabGroupView(firstId)->setCurrentItem(pageId(2));
        QVERIFY(spy.count() >= 1);
        spy.clear();
        area.tabBar()->moveTab(0, 1);
        QVERIFY(spy.count() >= 1);
        QCOMPARE(area.openTabs(), (QStringList{secondId, firstId}));
        spy.clear();
        area.closeTab(secondId);
        QVERIFY(spy.count() >= 1);
        spy.clear();
        // A rename is not saved.
        TabGroup renamed = *model.tabGroup(firstId);
        renamed.name = QStringLiteral("Renamed");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 0);
    }

    void menuOfMainArea()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        const QStringList expected{QStringLiteral("Close"), QStringLiteral("Move to New Window"), QStringLiteral("-"),
                                   QStringLiteral("Copy All Addresses"), QStringLiteral("-"),
                                   QStringLiteral("Edit Tab Group…")};
        QCOMPARE(menuTexts(area, area.tabBar()->indexOfTab(firstId)), expected);
        // The Inbox can only close.
        QCOMPARE(menuTexts(area, area.tabBar()->indexOfTab(kInboxId)), QStringList{QStringLiteral("Close")});

        QSignalSpy detach(&area, &TabArea::detachRequested);
        menuTexts(area, area.tabBar()->indexOfTab(firstId), QStringLiteral("Move to New Window"));
        QCOMPARE(detach.count(), 1);
        QCOMPARE(detach.at(0).at(0).toString(), firstId);

        menuTexts(area, area.tabBar()->indexOfTab(kInboxId), QStringLiteral("Close"));
        QCOMPARE(area.openTabs(), QStringList{firstId});
    }

    void menuOfDetachedArea()
    {
        TabArea area(*services, false);
        area.openTabGroup(firstId);
        QCOMPARE(menuTexts(area, 0),
                 (QStringList{QStringLiteral("Close"), QStringLiteral("Move to Main Window"), QStringLiteral("-"),
                              QStringLiteral("Copy All Addresses"), QStringLiteral("-"),
                              QStringLiteral("Edit Tab Group…")}));
        // With two tabs, one can move to another new window.
        area.openTabGroup(secondId);
        QVERIFY(menuTexts(area, 0).contains(QStringLiteral("Move to New Window")));

        QSignalSpy toMain(&area, &TabArea::moveToMainRequested);
        menuTexts(area, area.tabBar()->indexOfTab(secondId), QStringLiteral("Move to Main Window"));
        QCOMPARE(toMain.count(), 1);
        QCOMPARE(toMain.at(0).at(0).toString(), secondId);
    }

    void menuOpenInBrowser()
    {
        BrowserOpener opener;
        QList<QUrl> opened;
        opener.setUrlHandler([&opened](const QUrl &url) {
            opened << url;
            return true;
        });
        PageServices withOpener{model, kinds, *actions, *settings, WebServices{nullptr, nullptr, nullptr, &opener}};
        actions->setBrowserOpener(&opener);
        TabArea area(withOpener, true);
        area.openTabGroup(secondId);
        const QStringList texts = menuTexts(area, 0, opener.actionText());
        QCOMPARE(texts.mid(0, 4), (QStringList{QStringLiteral("Close"), QStringLiteral("Move to New Window"),
                                               QStringLiteral("-"), opener.actionText()}));
        QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral("https://example.com/4"))});
        actions->setBrowserOpener(nullptr);
    }

    void menuCopiesAddresses()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        QApplication::clipboard();
        menuTexts(area, 0, QStringLiteral("Copy All Addresses"));
        QCOMPARE(QApplication::clipboard()->text(),
                 QStringLiteral("https://example.com/1\nhttps://example.com/2\nhttps://example.com/3"));
    }

    void itemDropMovesItemToEnd()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        emit area.tabBar()->itemDropped(area.tabBar()->indexOfTab(secondId), pageId(1));
        QCOMPARE(itemIds(model, firstId), (QStringList{pageId(2), pageId(3)}));
        QCOMPARE(itemIds(model, secondId), (QStringList{pageId(4), pageId(1)}));
    }

    void dropEventsOnTopTabs()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.openTabGroup(thirdId);
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        area.resize(800, 600);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        TopTabBar *bar = area.tabBar();
        QVERIFY(bar->acceptDrops());
        QSignalSpy dropped(bar, &TopTabBar::itemDropped);
        const std::unique_ptr<QMimeData> item(dragdata::makeRow({SidebarModel::Kind::Item, pageId(2)}));
        const std::unique_ptr<QMimeData> tabGroup(dragdata::makeRow({SidebarModel::Kind::TabGroup, secondId}));
        const QPointF onThird = bar->tabRect(bar->indexOfTab(thirdId)).center();
        const QPointF onInbox = bar->tabRect(bar->indexOfTab(kInboxId)).center();

        // Qt delivers moves and drops to the widget that accepted the
        // drag's entry. Only an item enters.
        const auto enter = [bar](const QMimeData *data, const QPointF &at) {
            QDragEnterEvent event(at.toPoint(), Qt::MoveAction, data, Qt::LeftButton, {});
            QApplication::sendEvent(bar, &event);
            return event.isAccepted();
        };
        const auto over = [bar, &enter](const QMimeData *data, const QPointF &at) {
            enter(data, at);
            QDragMoveEvent event(at.toPoint(), Qt::MoveAction, data, Qt::LeftButton, {});
            QApplication::sendEvent(bar, &event);
            return event.isAccepted();
        };
        const auto dropAt = [bar, &over](const QMimeData *data, const QPointF &at) {
            over(data, at);
            QDropEvent event(at, Qt::MoveAction, data, Qt::LeftButton, {});
            QApplication::sendEvent(bar, &event);
            return event.isAccepted();
        };
        QVERIFY(enter(item.get(), onInbox));
        QVERIFY(!enter(tabGroup.get(), onThird));

        // Only on a tab group's tab.
        QVERIFY(over(item.get(), onThird));
        QVERIFY(!over(item.get(), onInbox));
        QVERIFY(!over(tabGroup.get(), onThird));

        QVERIFY(!dropAt(item.get(), onInbox));
        QCOMPARE(dropped.count(), 0);
        QVERIFY(dropAt(item.get(), onThird));
        QCOMPARE(dropped.count(), 1);
        QCOMPARE(dropped.at(0).at(1).toString(), pageId(2));
        QCOMPARE(itemIds(model, thirdId), QStringList{pageId(2)});
    }

    void tabDraggedOutAsksForWindow()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        area.resize(800, 600);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        TopTabBar *bar = area.tabBar();
        QSignalSpy barSpy(bar, &TopTabBar::detachRequested);
        QSignalSpy areaSpy(&area, &TabArea::detachRequested);

        // A release on the bar is a click.
        const QPoint first = bar->tabRect(bar->indexOfTab(firstId)).center();
        QTest::mouseClick(bar, Qt::LeftButton, {}, first);
        QCOMPARE(barSpy.count(), 0);

        // Released well below the bar.
        QTest::mousePress(bar, Qt::LeftButton, {}, first);
        QTest::mouseRelease(bar, Qt::LeftButton, {}, QPoint(first.x(), bar->height() + 200));
        QCOMPARE(barSpy.count(), 1);
        QCOMPARE(areaSpy.count(), 1);
        QCOMPARE(areaSpy.at(0).at(0).toString(), firstId);

        // The Inbox does not leave.
        const QPoint inbox = bar->tabRect(bar->indexOfTab(kInboxId)).center();
        QTest::mousePress(bar, Qt::LeftButton, {}, inbox);
        QTest::mouseRelease(bar, Qt::LeftButton, {}, QPoint(inbox.x(), bar->height() + 200));
        QCOMPARE(barSpy.count(), 1);
    }

    void contextMenuEventAsksForMenu()
    {
        TabArea area(*services, true);
        area.openTabGroup(firstId);
        area.resize(800, 600);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        TopTabBar *bar = area.tabBar();
        QSignalSpy spy(bar, &TopTabBar::menuRequested);
        const QPoint at = bar->tabRect(0).center();
        QContextMenuEvent event(QContextMenuEvent::Mouse, at, bar->mapToGlobal(at));
        QApplication::sendEvent(bar, &event);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 0);
        delete area.findChild<QMenu *>(QStringLiteral("topTabMenu"));
    }

    void shortcutKeys()
    {
        TabArea area(*services, true);
        const auto keys = [&area](const QString &name) {
            QAction *action = actionOf(area, name);
            return action ? action->shortcuts() : QList<QKeySequence>();
        };
        for (const QString &name :
             {QStringLiteral("newPageAction"), QStringLiteral("closeTabAction"), QStringLiteral("closeTabNowAction"),
              QStringLiteral("keepAction"), QStringLiteral("nextTabAction"), QStringLiteral("previousTabAction")}) {
            QAction *action = actionOf(area, name);
            QVERIFY2(action, qPrintable(name));
            QCOMPARE(action->shortcutContext(), Qt::WindowShortcut);
        }
        QCOMPARE(keys(QStringLiteral("newPageAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_T)});
        QCOMPARE(keys(QStringLiteral("closeTabAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_W)});
        QCOMPARE(keys(QStringLiteral("closeTabNowAction")),
                 QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W)});
        QCOMPARE(keys(QStringLiteral("keepAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_S)});
#ifdef Q_OS_MACOS
        QVERIFY(keys(QStringLiteral("nextTabAction")).contains(QKeySequence(Qt::META | Qt::Key_Tab)));
        QVERIFY(keys(QStringLiteral("nextTabAction")).contains(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)));
        QVERIFY(keys(QStringLiteral("previousTabAction")).contains(QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab)));
        QVERIFY(keys(QStringLiteral("previousTabAction")).contains(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)));
#else
        QVERIFY(keys(QStringLiteral("nextTabAction")).contains(QKeySequence(Qt::CTRL | Qt::Key_Tab)));
        QVERIFY(keys(QStringLiteral("nextTabAction")).contains(QKeySequence(Qt::CTRL | Qt::Key_PageDown)));
        QVERIFY(keys(QStringLiteral("previousTabAction")).contains(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab)));
        QVERIFY(keys(QStringLiteral("previousTabAction")).contains(QKeySequence(Qt::CTRL | Qt::Key_PageUp)));
#endif
        for (int n = 1; n <= 9; ++n)
            QCOMPARE(keys(QStringLiteral("selectTab%1Action").arg(n)),
                     QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_0 + n))});
    }

    void shortcutsSelectTabs()
    {
        TabArea area(*services, true);
        TabGroupView *view = area.openTabGroup(firstId);
        const auto trigger = [&area](const QString &name) { actionOf(area, name)->trigger(); };
        QCOMPARE(view->strip()->currentIndex(), 0);
        trigger(QStringLiteral("nextTabAction"));
        QCOMPARE(view->currentItemId(), pageId(2));
        trigger(QStringLiteral("previousTabAction"));
        trigger(QStringLiteral("previousTabAction"));
        QCOMPARE(view->currentItemId(), pageId(3));   // wraps
        trigger(QStringLiteral("selectTab1Action"));
        QCOMPARE(view->currentItemId(), pageId(1));
        trigger(QStringLiteral("selectTab2Action"));
        QCOMPARE(view->currentItemId(), pageId(2));
        trigger(QStringLiteral("selectTab9Action"));
        QCOMPARE(view->currentItemId(), pageId(3));
        trigger(QStringLiteral("selectTab1Action"));
        trigger(QStringLiteral("selectTab8Action"));   // no eighth tab
        QCOMPARE(view->currentItemId(), pageId(1));
    }

    void shortcutsAddCloseAndKeep()
    {
        TabArea area(*services, true);
        TabGroupView *view = area.openTabGroup(firstId);
        const auto trigger = [&area](const QString &name) { actionOf(area, name)->trigger(); };

        // Ctrl+T: a page without address, made current.
        trigger(QStringLiteral("newPageAction"));
        const QStringList withNew = itemIds(model, firstId);
        QCOMPARE(withNew.size(), 4);
        const QString newId = view->currentItemId();
        QVERIFY(withNew.contains(newId));
        QVERIFY(!QStringList({pageId(1), pageId(2), pageId(3)}).contains(newId));

        // Ctrl+W asks; with Shift it does not.
        trigger(QStringLiteral("closeTabAction"));
        QCOMPARE(questions.size(), 1);
        QCOMPARE(itemIds(model, firstId), (QStringList{pageId(1), pageId(2), pageId(3)}));
        modifiers = Qt::ShiftModifier;
        view->setCurrentItem(pageId(2));
        trigger(QStringLiteral("closeTabNowAction"));
        QCOMPARE(questions.size(), 1);
        QCOMPARE(itemIds(model, firstId), (QStringList{pageId(1), pageId(3)}));

        // Ctrl+S keeps a temporary tab.
        view->openTemporaryTab(QUrl(QStringLiteral("https://example.com/temporary")));
        QCOMPARE(view->temporaryCount(), 1);
        trigger(QStringLiteral("keepAction"));
        QCOMPARE(view->temporaryCount(), 0);
        QCOMPARE(itemIds(model, firstId).size(), 3);
    }

    void shortcutsNeedATabGroup()
    {
        TabArea area(*services, true);
        // Nothing open: nothing happens.
        for (QAction *action : area.actions())
            action->trigger();
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        actionOf(area, QStringLiteral("newPageAction"))->trigger();
        QCOMPARE(itemIds(model, firstId).size(), 3);
    }

    void detachedWindowFollowsItsArea()
    {
        auto *window = new DetachedWindow(*services);
        QPointer<DetachedWindow> guard(window);
        TabArea *area = window->tabArea();
        QVERIFY(area);
        QCOMPARE(window->centralWidget(), area);
        area->openTabGroup(firstId);
        QCOMPARE(window->windowTitle(), QStringLiteral("Review - Mirante Pages"));
        area->openTabGroup(secondId);
        QCOMPARE(window->windowTitle(), QStringLiteral("Release notes - Mirante Pages"));
        TabGroup renamed = *model.tabGroup(secondId);
        renamed.name = QStringLiteral("Notes");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(window->windowTitle(), QStringLiteral("Notes - Mirante Pages"));
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        // It closes when its last tab goes.
        QSignalSpy closed(window, &DetachedWindow::closed);
        area->closeTab(firstId);
        QVERIFY(window->isVisible());
        QWidget *taken = area->takeTab(secondId);
        QTRY_COMPARE(closed.count(), 1);
        QVERIFY(!window->isVisible());
        delete taken;
        delete window;
    }

    void closingDetachedWindowClosesItsTabGroups()
    {
        DetachedWindow window(*services);
        window.tabArea()->openTabGroup(firstId);
        window.tabArea()->openTabGroup(secondId);
        QPointer<TabGroupView> first = window.tabArea()->tabGroupView(firstId);
        QSignalSpy closed(&window, &DetachedWindow::closed);
        QSignalSpy tabsChanged(window.tabArea(), &TabArea::tabsChanged);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(window.close());
        QCOMPARE(closed.count(), 1);
        // Saved once, on closed().
        QCOMPARE(tabsChanged.count(), 0);
        QVERIFY(window.tabArea()->openTabs().isEmpty());
        QTRY_VERIFY(first.isNull());
        // Nothing in the workspace changes.
        QVERIFY(model.tabGroup(firstId));
    }
};

MP_WEB_TEST_MAIN(TestTabArea)
#include "tst_tab_area.moc"
