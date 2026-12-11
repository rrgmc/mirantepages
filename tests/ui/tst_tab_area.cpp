// Tests TabArea and its Breadcrumb on a model built by hand, with fake kinds
// whose views make no pages: opening and closing views, the shown view, tab
// groups in the trash, a queued removal, tabsChanged, the breadcrumb's
// segments and dot, its clicks, its menu and the menu's commands, and the
// window shortcuts. Then focus tab groups: their hidden views, loading while
// hidden, their breadcrumb and its menu, Close that only hides, an item
// with a page in its tab group and another in its focus tab group, and the
// area's two PageOwners.
#include "../support/WebTestMain.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/Shortcuts.h"
#include "ui/Breadcrumb.h"
#include "ui/ColourDot.h"
#include "ui/EntityActions.h"
#include "ui/PageServices.h"
#include "ui/SidebarModel.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"
#include "core/GroupColours.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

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

// A page that loads when asked, for the loading of focus tab groups.
class FakeHeavyView : public ItemView {
    Q_OBJECT
public:
    explicit FakeHeavyView(ItemContext &) {}
    bool isHeavy() const override { return true; }
    bool isLoaded() const override { return loaded; }
    void load() override
    {
        loaded = true;
        emit loadedChanged(true);
        emit loadFinished();
    }
    bool loaded = false;
};

class FakeHeavyKind : public ItemKind {
public:
    QString id() const override { return QStringLiteral("heavy"); }
    QString name() const override { return QStringLiteral("Heavy"); }
    QString iconName() const override { return QStringLiteral("page"); }
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }
    QString defaultTitle(const QJsonObject &) const override { return QStringLiteral("Heavy"); }
    ItemView *createView(ItemContext &context) const override { return new FakeHeavyView(context); }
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

const QString focusId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString otherFocusId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString entryId = QStringLiteral("10000000-0000-4000-8000-000000000001");
const QString heavyId = QStringLiteral("e0000000-0000-4000-8000-000000000009");   // in the Inbox

FocusGroup focusGroup(const QString &id, const QStringList &items, int order = 0)
{
    FocusGroup group;
    group.id = id;
    group.name = QStringLiteral("Deep work");
    group.colour = QStringLiteral("red");
    group.order = order;
    group.items = items;
    return group;
}

// An Inbox entry whose item has a page that loads.
InboxEntry heavyEntry()
{
    InboxEntry entry;
    entry.id = entryId;
    entry.item.id = heavyId;
    entry.item.kind = QStringLiteral("heavy");
    entry.item.title = QStringLiteral("Dashboard");
    return entry;
}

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

// Opens the breadcrumb's menu of what is shown and reads its entries ("-"
// for a separator), triggers the entry named trigger if any, and deletes the
// menu.
QStringList menuTexts(TabArea &area, const QString &trigger = {})
{
    emit area.breadcrumb()->menuRequested(QPoint(10, 10));
    auto *menu = area.findChild<QMenu *>(QStringLiteral("breadcrumbMenu"));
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
        kinds.add(std::make_unique<FakeHeavyKind>());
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
        TabArea area(*services);
        QVERIFY(area.openTabs().isEmpty());
        QCOMPARE(area.currentTab(), QString());
        QCOMPARE(area.currentTabGroupView(), nullptr);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        QVERIFY(pages);
        auto *label = qobject_cast<QLabel *>(pages->currentWidget());
        QVERIFY(label);
        QCOMPARE(label->text(), QStringLiteral("Open a tab group from the sidebar."));
        QCOMPARE(area.breadcrumb()->objectName(), QStringLiteral("breadcrumb"));
        QVERIFY(area.breadcrumb()->texts().isEmpty());
        // Nothing shown: no menu.
        QCOMPARE(menuTexts(area), QStringList{QStringLiteral("<no menu>")});
    }

    // One view shows at a time. The others stay open, so showing one again
    // keeps its pages.
    void openShowsOneAndKeepsTheOthers()
    {
        TabArea area(*services);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        TabGroupView *first = area.openTabGroup(firstId);
        QVERIFY(first);
        QCOMPARE(first->tabGroupId(), firstId);
        TabGroupView *second = area.openTabGroup(secondId);
        QCOMPARE(area.openTabs(), (QStringList{firstId, secondId}));
        QCOMPARE(area.currentTab(), secondId);
        QCOMPARE(area.currentTabGroupView(), second);
        QCOMPARE(pages->currentWidget(), second);

        // Opening again shows the same view, at the item given.
        QCOMPARE(area.openTabGroup(firstId, pageId(3)), first);
        QCOMPARE(area.openTabs(), (QStringList{firstId, secondId}));
        QCOMPARE(area.currentTab(), firstId);
        QCOMPARE(pages->currentWidget(), first);
        QCOMPARE(first->currentItemId(), pageId(3));
        QCOMPARE(area.view(firstId), first);
        QCOMPARE(area.tabGroupView(secondId), second);

        area.setCurrentTab(secondId);
        QCOMPARE(area.currentTabGroupView(), second);
        // An id that is not open changes nothing.
        area.setCurrentTab(thirdId);
        QCOMPARE(area.currentTab(), secondId);

        // An unknown tab group opens nothing.
        QCOMPARE(area.openTabGroup(QStringLiteral("d0000000-0000-4000-8000-000000000099")), nullptr);
        QCOMPARE(area.openTabs().size(), 2);
        QCOMPARE(area.currentTab(), secondId);
    }

    void openAtItem()
    {
        TabArea area(*services);
        TabGroupView *view = area.openTabGroup(firstId, pageId(2));
        QCOMPARE(view->currentItemId(), pageId(2));
        QCOMPARE(view->strip()->currentIndex(), 1);
    }

    void breadcrumbShowsPathNameAndDot()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        Breadcrumb *breadcrumb = area.breadcrumb();
        QCOMPARE(breadcrumb->texts(), (QStringList{QStringLiteral("Work"), QStringLiteral("Backend"),
                                                   QStringLiteral("Release 2.4"), QStringLiteral("Review")}));
        const QList<Breadcrumb::Segment> segments = breadcrumb->segments();
        QCOMPARE(segments[0].id, groupId);
        QCOMPARE(segments[1].id, projectId);
        QCOMPARE(segments[2].id, taskId);
        QCOMPARE(segments[3].id, firstId);
        QVERIFY(isColourDot(segments[3].icon));
        QVERIFY(segments[0].icon.isNull());
        QVERIFY(segments[2].icon.isNull());
        QVERIFY(breadcrumb->button(3)->font().bold());
        QVERIFY(!breadcrumb->button(0)->font().bold());
        // Larger than the window's text; the places above the tab group are muted.
        QVERIFY(breadcrumb->button(0)->font().pointSizeF() > area.font().pointSizeF());
        QCOMPARE(breadcrumb->button(3)->palette().color(QPalette::ButtonText),
                 area.palette().color(QPalette::WindowText));
        QVERIFY(breadcrumb->button(0)->palette().color(QPalette::ButtonText)
                != area.palette().color(QPalette::WindowText));
        QCOMPARE(breadcrumb->button(4), nullptr);

        // It follows the tab group, its task, project and group.
        TabGroup renamed = *model.tabGroup(firstId);
        renamed.name = QStringLiteral("Review & merge");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(breadcrumb->texts().last(), QStringLiteral("Review & merge"));
        QCOMPARE(breadcrumb->button(3)->text(), QStringLiteral("Review && merge"));
        Task task = *model.task(taskId);
        task.title = QStringLiteral("Release 2.5");
        model.setTask(task);
        QCOMPARE(breadcrumb->texts().at(2), QStringLiteral("Release 2.5"));
        // A task's colour shows as a square before its title.
        task = *model.task(taskId);
        task.colour = QStringLiteral("#14b8a6");
        model.setTask(task);
        QVERIFY(isColourDot(breadcrumb->segments().at(2).icon));
        QVERIFY(!breadcrumb->button(2)->icon().isNull());
        Project project = *model.project(projectId);
        project.name = QStringLiteral("API");
        model.setProject(project);
        QCOMPARE(breadcrumb->texts().at(1), QStringLiteral("API"));
        Group group = *model.group(groupId);
        group.name = QStringLiteral("Job");
        model.setGroup(group);
        QCOMPARE(breadcrumb->texts().at(0), QStringLiteral("Job"));

        // It shows the view shown.
        area.openTabGroup(secondId);
        QCOMPARE(breadcrumb->texts().last(), QStringLiteral("Release notes"));
        area.setCurrentTab(firstId);
        QCOMPARE(breadcrumb->texts().last(), QStringLiteral("Review & merge"));
    }

    // A tab group's breadcrumb sits on a band of its group's colour and its
    // name on a chip of its own colour. Another view has neither.
    void breadcrumbBandAndChip()
    {
        TabArea area(*services);
        area.resize(800, 400);
        area.openTabGroup(firstId);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        Breadcrumb *breadcrumb = area.breadcrumb();
        const QPalette app = QApplication::palette();
        const QColor groupColour(groupcolours::ofTabGroup(model, firstId));
        QCOMPARE(breadcrumb->bandColour(), groupColour);
        QVERIFY(breadcrumb->autoFillBackground());
        QCOMPARE(breadcrumb->palette().color(QPalette::Window),
                 tints::mix(app.color(QPalette::Window), groupColour, tints::breadcrumbStrength));
        QCOMPARE(breadcrumb->chipColour(), tints::tabGroupColour(QStringLiteral("blue"), app));
        QVERIFY(!breadcrumb->chipRect().isEmpty());
        QVERIFY(breadcrumb->chipRect().contains(breadcrumb->button(3)->geometry().center()));

        // The band follows the group's colour.
        Group group = *model.group(groupId);
        group.colour = QStringLiteral("#14b8a6");
        model.setGroup(group);
        QCOMPARE(breadcrumb->bandColour(), QColor(QStringLiteral("#14b8a6")));

        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        QVERIFY(!breadcrumb->bandColour().isValid());
        QVERIFY(!breadcrumb->chipColour().isValid());
        QVERIFY(!breadcrumb->autoFillBackground());
        QVERIFY(breadcrumb->chipRect().isEmpty());
        area.setCurrentTab(firstId);
        QVERIFY(breadcrumb->autoFillBackground());
    }

    void otherViewsShowTheirName()
    {
        TabArea area(*services);
        auto *label = new QLabel(QStringLiteral("inbox"));
        area.addTab(kInboxId, label, colourDot(Qt::red), QStringLiteral("Inbox"));
        QCOMPARE(area.openTabs(), QStringList{kInboxId});
        QCOMPARE(area.breadcrumb()->texts(), QStringList{QStringLiteral("Inbox")});
        QVERIFY(!area.breadcrumb()->segments().first().icon.isNull());
        QCOMPARE(area.view(kInboxId), label);
        QCOMPARE(area.tabGroupView(kInboxId), nullptr);
        QCOMPARE(area.currentTabGroupView(), nullptr);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        QCOMPARE(pages->currentWidget(), label);
        // The same id is not added twice.
        auto *other = new QLabel;
        area.addTab(kInboxId, other, QIcon(), QStringLiteral("Other"));
        QCOMPARE(area.openTabs(), QStringList{kInboxId});
        QCOMPARE(area.breadcrumb()->texts(), QStringList{QStringLiteral("Inbox")});
        delete other;
    }

    void closeDropsView()
    {
        TabArea area(*services);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        QPointer<TabGroupView> view = area.tabGroupView(secondId);
        area.closeTab(secondId);
        QCOMPARE(area.openTabs(), QStringList{firstId});
        QCOMPARE(area.tabGroupView(secondId), nullptr);
        QTRY_VERIFY(view.isNull());
        // The shown view closed: the empty state shows, not another view.
        QCOMPARE(area.currentTab(), QString());
        QVERIFY(qobject_cast<QLabel *>(pages->currentWidget()));
        QVERIFY(area.breadcrumb()->texts().isEmpty());
        // Nothing in the workspace changes.
        QVERIFY(model.tabGroup(secondId));

        // Closing a view that is not shown keeps the shown one.
        area.openTabGroup(secondId);
        area.closeTab(firstId);
        QCOMPARE(area.openTabs(), QStringList{secondId});
        QCOMPARE(area.currentTab(), secondId);
        // An id that is not open changes nothing.
        QSignalSpy spy(&area, &TabArea::tabsChanged);
        area.closeTab(firstId);
        QCOMPARE(spy.count(), 0);
    }

    void closeAll()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        area.closeAll();
        QVERIFY(area.openTabs().isEmpty());
        QCOMPARE(area.currentTab(), QString());
        QVERIFY(area.breadcrumb()->texts().isEmpty());
    }

    void removedTabGroupClosesView()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        area.openTabGroup(secondId);
        Task task = *model.task(taskId);
        task.tabGroups.erase(task.tabGroups.begin() + 1);
        model.setTask(task);
        QTRY_COMPARE(area.openTabs(), QStringList{firstId});
        QCOMPARE(area.currentTab(), QString());
    }

    // A tab group view may say its tab group is gone in a queued call, made
    // before it was added. The area then closes it.
    void queuedRemovalClosesView()
    {
        TabArea area(*services);
        auto *view = new TabGroupView(*services, firstId);
        QMetaObject::invokeMethod(view, [view] { emit view->tabGroupRemoved(); }, Qt::QueuedConnection);
        area.addTab(firstId, view);
        QCOMPARE(area.openTabs(), QStringList{firstId});
        QTRY_VERIFY(area.openTabs().isEmpty());
    }

    void trashedTaskDoesNotOpen()
    {
        Task task = *model.task(taskId);
        task.trashedAt = QStringLiteral("2026-12-01T00:00:00Z");
        model.setTask(task);
        TabArea area(*services);
        QCOMPARE(area.openTabGroup(firstId), nullptr);
        QVERIFY(area.openTabs().isEmpty());
    }

    void tabsChangedOnEveryChange()
    {
        TabArea area(*services);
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
        // The current item of a view not shown is not saved.
        area.tabGroupView(secondId)->setCurrentItem(pageId(4));
        QCOMPARE(spy.count(), 0);
        area.closeTab(secondId);
        QVERIFY(spy.count() >= 1);
        spy.clear();
        // A rename is not saved.
        TabGroup renamed = *model.tabGroup(firstId);
        renamed.name = QStringLiteral("Renamed");
        model.setTabGroup(taskId, renamed);
        QCOMPARE(spy.count(), 0);
    }

    // Every segment asks to be revealed in the sidebar, the tab group too.
    // A left click opens no menu.
    void segmentClicks()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        QSignalSpy reveal(&area, &TabArea::revealRequested);
        for (int i = 0; i < 3; ++i)
            area.breadcrumb()->button(i)->click();
        QCOMPARE(reveal.count(), 3);
        QCOMPARE(reveal.at(0).at(0).toString(), groupId);
        QCOMPARE(reveal.at(1).at(0).toString(), projectId);
        QCOMPARE(reveal.at(2).at(0).toString(), taskId);

        area.breadcrumb()->button(3)->click();
        QCOMPARE(reveal.count(), 4);
        QCOMPARE(reveal.at(3).at(0).toString(), firstId);
        QCOMPARE(area.findChild<QMenu *>(QStringLiteral("breadcrumbMenu")), nullptr);
    }

    void menuOfTabGroupAndInbox()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        const QStringList expected{QStringLiteral("Show in Sidebar"), QStringLiteral("-"),
                                   QStringLiteral("Copy All Addresses"), QStringLiteral("-"),
                                   QStringLiteral("Edit Tab Group…"), QStringLiteral("-"), QStringLiteral("Close")};
        QCOMPARE(menuTexts(area), expected);

        QSignalSpy reveal(&area, &TabArea::revealRequested);
        menuTexts(area, QStringLiteral("Show in Sidebar"));
        QCOMPARE(reveal.count(), 1);
        QCOMPARE(reveal.at(0).at(0).toString(), firstId);

        // The Inbox can only close.
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        QCOMPARE(menuTexts(area), QStringList{QStringLiteral("Close")});
        menuTexts(area, QStringLiteral("Close"));
        QCOMPARE(area.openTabs(), QStringList{firstId});
        QCOMPARE(area.currentTab(), QString());

        area.setCurrentTab(firstId);
        menuTexts(area, QStringLiteral("Close"));
        QVERIFY(area.openTabs().isEmpty());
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
        TabArea area(withOpener);
        area.openTabGroup(secondId);
        const QStringList texts = menuTexts(area, opener.actionText());
        QCOMPARE(texts.mid(0, 3),
                 (QStringList{QStringLiteral("Show in Sidebar"), QStringLiteral("-"), opener.actionText()}));
        QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral("https://example.com/4"))});
        actions->setBrowserOpener(nullptr);
    }

    // Focus tab groups.

    // Each gets a hidden view that loads its pages; the shown view stays.
    // One added later gets a view too, and a removed one's view closes.
    void openAllFocusGroupsLoadsWithoutShowing()
    {
        model.setInboxEntry(heavyEntry());
        model.setFocusGroup(focusGroup(focusId, {pageId(1), heavyId}));
        TabArea area(*services);
        area.resize(600, 400);
        area.show();
        area.openTabGroup(secondId);
        QSignalSpy changed(&area, &TabArea::tabsChanged);
        area.openAllFocusGroups();
        QCOMPARE(area.currentTab(), secondId);
        QCOMPARE(area.openTabs(), (QStringList{secondId, focusId}));
        TabGroupView *view = area.tabGroupView(focusId);
        QVERIFY(view);
        QCOMPARE(view->source(), TabGroupView::Source::Focus);
        QVERIFY(!view->isVisible());
        auto *dashboard = qobject_cast<FakeHeavyView *>(view->viewOf(heavyId));
        QVERIFY(dashboard);
        QVERIFY(dashboard->loaded);
        QVERIFY(changed.count() > 0);

        // Not twice.
        area.openAllFocusGroups();
        QCOMPARE(area.openTabs(), (QStringList{secondId, focusId}));

        model.setFocusGroup(focusGroup(otherFocusId, {}, 1));
        QVERIFY(area.tabGroupView(otherFocusId));
        QCOMPARE(area.currentTab(), secondId);
        model.removeFocusGroup(focusId);
        QTRY_VERIFY(!area.view(focusId));
        QCOMPARE(area.openTabs(), (QStringList{secondId, otherFocusId}));
    }

    // Before openAllFocusGroups(), an added focus tab group opens nothing.
    void focusGroupsOpenOnlyWhenAsked()
    {
        TabArea area(*services);
        model.setFocusGroup(focusGroup(focusId, {}));
        QVERIFY(area.openTabs().isEmpty());
        TabGroupView *view = area.openFocusGroup(focusId);
        QVERIFY(view);
        QCOMPARE(area.currentTab(), focusId);
        QCOMPARE(area.openFocusGroup(QStringLiteral("f0000000-0000-4000-8000-000000000099")), nullptr);
    }

    // "Focus › Name" with the dot, and its menu.
    void focusBreadcrumbAndMenu()
    {
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2)}));
        TabArea area(*services);
        QSignalSpy reveal(&area, &TabArea::revealRequested);
        TabGroupView *view = area.openFocusGroup(focusId, pageId(2));
        QVERIFY(view);
        QCOMPARE(view->currentItemId(), pageId(2));
        QCOMPARE(area.currentTabGroupView(), view);
        QCOMPARE(area.breadcrumb()->texts(), (QStringList{QStringLiteral("Focus"), QStringLiteral("Deep work")}));
        QCOMPARE(area.breadcrumb()->segments().at(0).id, kFocusId);
        QCOMPARE(area.breadcrumb()->segments().at(1).id, focusId);
        QVERIFY(isColourDot(area.breadcrumb()->button(1)->icon()));
        QVERIFY(area.breadcrumb()->button(0)->icon().isNull());
        // Its band and chip are both in its own colour.
        const QColor red = tints::tabGroupColour(QStringLiteral("red"), QApplication::palette());
        QCOMPARE(area.breadcrumb()->bandColour(), red);
        QCOMPARE(area.breadcrumb()->chipColour(), red);
        area.breadcrumb()->button(0)->click();
        QCOMPARE(reveal.count(), 1);
        QCOMPARE(reveal.at(0).at(0).toString(), kFocusId);

        // A rename reaches the breadcrumb.
        FocusGroup renamed = focusGroup(focusId, {pageId(1), pageId(2)});
        renamed.name = QStringLiteral("Release");
        model.setFocusGroup(renamed);
        QCOMPARE(area.breadcrumb()->texts(), (QStringList{QStringLiteral("Focus"), QStringLiteral("Release")}));

        QCOMPARE(menuTexts(area),
                 (QStringList{QStringLiteral("Show in Sidebar"), QStringLiteral("-"),
                              QStringLiteral("Copy All Addresses"), QStringLiteral("-"),
                              QStringLiteral("Edit Focus Tab Group…"), QStringLiteral("-"), QStringLiteral("Close")}));
        menuTexts(area, QStringLiteral("Show in Sidebar"));
        QCOMPARE(reveal.count(), 2);
        QCOMPARE(reveal.at(1).at(0).toString(), focusId);

        // Show in Sidebar in a tab's menu reveals the item.
        emit view->revealRequested(pageId(1));
        QCOMPARE(reveal.count(), 3);
        QCOMPARE(reveal.at(2).at(0).toString(), pageId(1));
    }

    // Close only hides a focus tab group: the empty state shows, and the
    // view stays open with its pages.
    void focusCloseHidesOnly()
    {
        model.setFocusGroup(focusGroup(focusId, {pageId(1)}));
        TabArea area(*services);
        TabGroupView *view = area.openFocusGroup(focusId);
        QPointer<ItemView> page = view->viewOf(pageId(1));
        QSignalSpy changed(&area, &TabArea::tabsChanged);
        menuTexts(area, QStringLiteral("Close"));
        QCOMPARE(area.currentTab(), QString());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(area.openTabs(), QStringList{focusId});
        QCOMPARE(area.tabGroupView(focusId), view);
        auto *pages = area.findChild<QStackedWidget *>(QStringLiteral("pages"));
        QVERIFY(qobject_cast<QLabel *>(pages->currentWidget()));
        QVERIFY(area.breadcrumb()->texts().isEmpty());
        QCoreApplication::processEvents();
        QVERIFY(page);
        // Opened again: the same view.
        QCOMPARE(area.openFocusGroup(focusId), view);
        QCOMPARE(area.currentTab(), focusId);
    }

    // An item in a focus tab group has a page there and another in its tab
    // group: neither takes the other's.
    void focusAndHomeHaveTheirOwnPages()
    {
        TabArea area(*services);
        TabGroupView *home = area.openTabGroup(firstId, pageId(2));
        QPointer<ItemView> page = home->viewOf(pageId(2));
        QVERIFY(page);
        area.openAllFocusGroups();
        model.setFocusGroup(focusGroup(focusId, {pageId(1), pageId(2)}));
        TabGroupView *focus = area.tabGroupView(focusId);
        QVERIFY(focus);
        QVERIFY(focus->viewOf(pageId(2)));
        QVERIFY(focus->viewOf(pageId(2)) != page.data());
        QCOMPARE(home->viewOf(pageId(2)), page.data());
        QCOMPARE(area.itemView(pageId(2)), page.data());
        QCOMPARE(area.currentTab(), firstId);
        auto *stack = home->findChild<QStackedWidget *>(QStringLiteral("views"));
        QCOMPARE(stack->currentWidget(), page.data());
    }

    // The area puts its two PageOwners in the services while it lives.
    void ownersWhileTheAreaLives()
    {
        QCOMPARE(services->owners, nullptr);
        QCOMPARE(services->focusOwners, nullptr);
        {
            TabArea area(*services);
            QVERIFY(services->owners);
            QVERIFY(services->focusOwners);
            QVERIFY(services->owners != services->focusOwners);
        }
        QCOMPARE(services->owners, nullptr);
        QCOMPARE(services->focusOwners, nullptr);
    }

    void menuCopiesAddresses()
    {
        TabArea area(*services);
        area.openTabGroup(firstId);
        QApplication::clipboard();
        menuTexts(area, QStringLiteral("Copy All Addresses"));
        QCOMPARE(QApplication::clipboard()->text(),
                 QStringLiteral("https://example.com/1\nhttps://example.com/2\nhttps://example.com/3"));
    }

    void contextMenuEventAsksForMenu()
    {
        TabArea area(*services);
        Breadcrumb *breadcrumb = area.breadcrumb();
        QSignalSpy spy(breadcrumb, &Breadcrumb::menuRequested);
        // Nothing shown: no menu.
        QContextMenuEvent empty(QContextMenuEvent::Mouse, QPoint(5, 5), breadcrumb->mapToGlobal(QPoint(5, 5)));
        QApplication::sendEvent(breadcrumb, &empty);
        QCOMPARE(spy.count(), 0);

        area.openTabGroup(firstId);
        area.resize(800, 600);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        // A right click on a segment reaches the bar.
        QToolButton *button = breadcrumb->button(1);
        const QPoint at = button->rect().center();
        QContextMenuEvent event(QContextMenuEvent::Mouse, at, button->mapToGlobal(at));
        QApplication::sendEvent(button, &event);
        QCOMPARE(spy.count(), 1);
        delete area.findChild<QMenu *>(QStringLiteral("breadcrumbMenu"));
    }

    void shortcutKeys()
    {
        TabArea area(*services);
        const auto keys = [&area](const QString &name) {
            QAction *action = actionOf(area, name);
            return action ? action->shortcuts() : QList<QKeySequence>();
        };
        for (const QString &name :
             {QStringLiteral("newPageAction"), QStringLiteral("closeTabAction"), QStringLiteral("keepAction"), QStringLiteral("nextTabAction"), QStringLiteral("previousTabAction")}) {
            QAction *action = actionOf(area, name);
            QVERIFY2(action, qPrintable(name));
            QCOMPARE(action->shortcutContext(), Qt::WindowShortcut);
        }
        QCOMPARE(keys(QStringLiteral("newPageAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_T)});
        QCOMPARE(keys(QStringLiteral("closeTabAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_W)});
        QVERIFY(!actionOf(area, QStringLiteral("closeTabNowAction")));
        QCOMPARE(keys(QStringLiteral("keepAction")), QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key_S)});
        // Each system's keys are tested in tests/platform/tst_shortcuts_<system>.cpp.
        QCOMPARE(keys(QStringLiteral("nextTabAction")), platform::nextTabKeys());
        QCOMPARE(keys(QStringLiteral("previousTabAction")), platform::previousTabKeys());
        for (int n = 1; n <= 9; ++n)
            QCOMPARE(keys(QStringLiteral("selectTab%1Action").arg(n)),
                     QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_0 + n))});
    }

    void shortcutsSelectTabs()
    {
        TabArea area(*services);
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
        TabArea area(*services);
        TabGroupView *view = area.openTabGroup(firstId);
        const auto trigger = [&area](const QString &name) { actionOf(area, name)->trigger(); };

        // Ctrl+T: a page without address, made current.
        trigger(QStringLiteral("newPageAction"));
        const QStringList withNew = itemIds(model, firstId);
        QCOMPARE(withNew.size(), 4);
        const QString newId = view->currentItemId();
        QVERIFY(withNew.contains(newId));
        QVERIFY(!QStringList({pageId(1), pageId(2), pageId(3)}).contains(newId));

        // Ctrl+W leaves an item's tab, and closes a temporary tab.
        trigger(QStringLiteral("closeTabAction"));
        QVERIFY(questions.isEmpty());
        QCOMPARE(itemIds(model, firstId), withNew);
        view->openTemporaryTab(QUrl(QStringLiteral("https://example.com/closed")));
        QCOMPARE(view->temporaryCount(), 1);
        trigger(QStringLiteral("closeTabAction"));
        QCOMPARE(view->temporaryCount(), 0);
        QCOMPARE(itemIds(model, firstId), withNew);

        // Ctrl+S keeps a temporary tab.
        view->openTemporaryTab(QUrl(QStringLiteral("https://example.com/temporary")));
        QCOMPARE(view->temporaryCount(), 1);
        trigger(QStringLiteral("keepAction"));
        QCOMPARE(view->temporaryCount(), 0);
        QCOMPARE(itemIds(model, firstId).size(), 5);
    }

    void shortcutsNeedATabGroup()
    {
        TabArea area(*services);
        // Nothing open: nothing happens.
        for (QAction *action : area.actions())
            action->trigger();
        area.addTab(kInboxId, new QLabel, QIcon(), QStringLiteral("Inbox"));
        actionOf(area, QStringLiteral("newPageAction"))->trigger();
        QCOMPARE(itemIds(model, firstId).size(), 3);
    }
};

MP_WEB_TEST_MAIN(TestTabArea)
#include "tst_tab_area.moc"
