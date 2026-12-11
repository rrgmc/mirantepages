// Tests PageOwners on its own, with fake holders, then with tab group views
// on a model built by hand, whose fake web pages count their loads: an item
// added to a focus tab group gets a second page there, out of the view pool,
// while its home tab group keeps its own, whichever view syncs first; each
// page's context reports to its own view; the focus page goes when the item
// leaves focus, and the home page stays; a page moves from one focus tab
// group to another without a reload; a released page that no view takes is
// deleted on the next turn of the event loop; two tab groups that hold the
// same item id each keep their own page; a move hands the page to the new
// home only once the old home lost the item; and a closing view drops its
// pages.
#include "../support/WebTestMain.h"

#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "kinds/ItemContext.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/EntityActions.h"
#include "ui/PageOwners.h"
#include "ui/PageServices.h"
#include "ui/TabGroupView.h"
#include "ui/TabStrip.h"
#include "web/ViewPool.h"

#include <QPointer>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <utility>

using namespace mirantepages;

namespace {

// The address of each fake page, in the order their load() ran.
QStringList loads;

// A page that loads at once when asked.
class FakePage : public ItemView {
    Q_OBJECT
public:
    explicit FakePage(ItemContext &context)
        : context(context), url(context.config().value(QStringLiteral("url")).toString())
    {
    }
    bool isHeavy() const override { return true; }
    bool isLoaded() const override { return loaded; }
    void load() override
    {
        if (loaded)
            return;
        loaded = true;
        loads << url.toString();
        emit loadedChanged(true);
        emit loadFinished();
    }
    void unload() override
    {
        if (!loaded)
            return;
        loaded = false;
        emit loadedChanged(false);
    }
    QUrl currentUrl() const override { return url; }

    ItemContext &context;
    QUrl url;
    bool loaded = false;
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
    ItemView *createView(ItemContext &context) const override { return new FakePage(context); }
};

// Gives up the view it is given, and counts the times it was asked.
class FakeHolder : public PageHolder {
public:
    ItemView *releaseView(const QString &, const PageHolder *) override
    {
        ++asked;
        return std::exchange(view, nullptr);
    }
    ItemView *view = nullptr;
    int asked = 0;
};

FakePage *page(ItemView *view) { return qobject_cast<FakePage *>(view); }

const QString groupId = QStringLiteral("a0000000-0000-4000-8000-000000000001");
const QString projectId = QStringLiteral("b0000000-0000-4000-8000-000000000001");
const QString taskId = QStringLiteral("c0000000-0000-4000-8000-000000000001");
const QString tabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000001");
const QString otherTabGroupId = QStringLiteral("d0000000-0000-4000-8000-000000000002");
const QString focusId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString otherFocusId = QStringLiteral("f0000000-0000-4000-8000-000000000002");

QString pageId(int n) { return QStringLiteral("e0000000-0000-4000-8000-00000000000%1").arg(n); }
QString pageUrl(int n) { return QStringLiteral("https://example.com/%1").arg(n); }

Item makePage(int n)
{
    Item item;
    item.id = pageId(n);
    item.kind = QStringLiteral("web");
    item.title = QStringLiteral("Page %1").arg(n);
    item.config = {{QStringLiteral("url"), pageUrl(n)}};
    return item;
}

FocusGroup focusGroup(const QString &id, const QStringList &items, int order = 0)
{
    FocusGroup group;
    group.id = id;
    group.name = QStringLiteral("Focus %1").arg(order + 1);
    group.order = order;
    group.items = items;
    return group;
}

// A tab group of three pages, and two empty focus tab groups.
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
    TabGroup tabGroup;
    tabGroup.id = tabGroupId;
    tabGroup.name = QStringLiteral("Review");
    tabGroup.items = {makePage(1), makePage(2), makePage(3)};
    Task task;
    task.id = taskId;
    task.projectId = projectId;
    task.title = QStringLiteral("Release 2.4");
    task.tabGroups = {tabGroup};
    data.tasks = {task};
    data.focusGroups = {focusGroup(focusId, {}), focusGroup(otherFocusId, {}, 1)};
    return data;
}

QStackedWidget *viewStack(const TabGroupView &view)
{
    return view.findChild<QStackedWidget *>(QStringLiteral("views"));
}

} // namespace

class TestPageOwners : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;
    QTemporaryDir dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<EntityActions> actions;
    ViewPool pool;
    std::unique_ptr<PageOwners> owners;
    std::unique_ptr<PageOwners> focusOwners;
    std::unique_ptr<PageServices> services;

    std::unique_ptr<TabGroupView> home(const QString &id = tabGroupId)
    {
        auto view = std::make_unique<TabGroupView>(*services, id);
        view->resize(400, 300);
        view->show();
        return view;
    }

    // Adds a second tab group to the task, with these pages.
    void addOtherTabGroup(const std::vector<Item> &items)
    {
        Task changed = *model.task(taskId);
        TabGroup other;
        other.id = otherTabGroupId;
        other.name = QStringLiteral("Other");
        other.items = items;
        changed.tabGroups.push_back(other);
        model.setTask(changed);
    }

    std::unique_ptr<TabGroupView> focus(const QString &id = focusId)
    {
        auto view = std::make_unique<TabGroupView>(*services, id, TabGroupView::Source::Focus);
        view->startLoading();
        return view;
    }

private slots:
    void initTestCase()
    {
        kinds.add(std::make_unique<FakeWebKind>());
        settings = std::make_unique<DeviceSettings>(dir.filePath(QStringLiteral("settings.ini")));
        actions = std::make_unique<EntityActions>(model, *settings, kinds, nullptr);
        actions->setConfirm([](const QString &) { return true; });
        actions->setInform([](const QString &) {});
    }

    void init()
    {
        model.reset(modelData());
        loads.clear();
        pool.setLimit(12);
        owners = std::make_unique<PageOwners>();
        focusOwners = std::make_unique<PageOwners>();
        services = std::make_unique<PageServices>(PageServices{model, kinds, *actions, *settings,
                                                               {nullptr, &pool, nullptr, nullptr}, nullptr,
                                                               owners.get(), focusOwners.get()});
    }

    void cleanup()
    {
        // Released views not taken go with the owners.
        services.reset();
        owners.reset();
        focusOwners.reset();
    }

    // PageOwners alone.

    void takeFromAnotherHolder()
    {
        FakeHolder first;
        FakeHolder second;
        auto *view = new ItemView;
        first.view = view;
        owners->hold(pageId(1), &first);
        QCOMPARE(owners->holderOf(pageId(1)), &first);
        // A holder does not take from itself.
        QCOMPARE(owners->take(pageId(1), &first), nullptr);
        QCOMPARE(first.asked, 0);

        QCOMPARE(owners->take(pageId(1), &second), view);
        QCOMPARE(first.asked, 1);
        QCOMPARE(owners->holderOf(pageId(1)), nullptr);
        // Nothing held: nothing to take.
        QCOMPARE(owners->take(pageId(1), &first), nullptr);
        QCOMPARE(owners->take(pageId(2), &first), nullptr);
        delete view;
    }

    void releasedIsTakenOnce()
    {
        FakeHolder first;
        FakeHolder second;
        QPointer<ItemView> view = new ItemView;
        owners->hold(pageId(1), &first);
        owners->release(pageId(1), &first, view);
        QVERIFY(owners->hasReleased(pageId(1)));
        QCOMPARE(owners->holderOf(pageId(1)), nullptr);
        QCOMPARE(owners->take(pageId(1), &second), view.data());
        QVERIFY(!owners->hasReleased(pageId(1)));
        QCOMPARE(owners->take(pageId(1), &second), nullptr);
        // Taken: not deleted on the next turn.
        QCoreApplication::processEvents();
        QVERIFY(view);
        delete view;
    }

    void releasedAndNotTakenIsDeleted()
    {
        FakeHolder first;
        QPointer<ItemView> view = new ItemView;
        owners->release(pageId(1), &first, view);
        QVERIFY(view);
        QTRY_VERIFY(view.isNull());
        QVERIFY(!owners->hasReleased(pageId(1)));

        // Released by a view that no longer holds the item: a second page,
        // deleted.
        FakeHolder second;
        owners->hold(pageId(2), &second);
        QPointer<ItemView> spare = new ItemView;
        owners->release(pageId(2), &first, spare);
        QVERIFY(!owners->hasReleased(pageId(2)));
        QCOMPARE(owners->holderOf(pageId(2)), &second);
        QTRY_VERIFY(spare.isNull());
    }

    void dropAndDropAll()
    {
        FakeHolder first;
        FakeHolder second;
        owners->hold(pageId(1), &first);
        owners->hold(pageId(2), &first);
        owners->hold(pageId(3), &second);
        owners->drop(pageId(1), &second);   // not its holder
        QCOMPARE(owners->holderOf(pageId(1)), &first);
        owners->drop(pageId(1), &first);
        QCOMPARE(owners->holderOf(pageId(1)), nullptr);
        owners->dropAll(&first);
        QCOMPARE(owners->holderOf(pageId(2)), nullptr);
        QCOMPARE(owners->holderOf(pageId(3)), &second);
    }

    // With views.

    void focusHasItsOwnPage_data()
    {
        QTest::addColumn<bool>("focusFirst");
        QTest::newRow("home view syncs first") << false;
        QTest::newRow("focus view syncs first") << true;
    }

    // The views hear the model's signals in the order they were made.
    void focusHasItsOwnPage()
    {
        QFETCH(bool, focusFirst);
        std::unique_ptr<TabGroupView> inFocus;
        if (focusFirst)
            inFocus = focus();
        std::unique_ptr<TabGroupView> atHome = home();
        if (!focusFirst)
            inFocus = focus();
        QPointer<FakePage> first = page(atHome->viewOf(pageId(1)));
        QVERIFY(first && first->loaded);
        QVERIFY(pool.contains(first));
        const QStringList loaded = loads;

        // Into the focus tab group: a second page, loaded, out of the pool.
        // The home page stays, shown and in the pool.
        model.setFocusGroup(focusGroup(focusId, {pageId(1)}));
        QPointer<FakePage> second = page(inFocus->viewOf(pageId(1)));
        QVERIFY(second);
        QVERIFY(second != first);
        QCOMPARE(atHome->viewOf(pageId(1)), first.data());
        QCOMPARE(viewStack(*atHome)->currentWidget(), first.data());
        QTRY_VERIFY(second->loaded);
        QCOMPARE(loads, loaded + QStringList{pageUrl(1)});
        QVERIFY(!pool.contains(second));
        QVERIFY(pool.contains(first));
        QCoreApplication::processEvents();
        QVERIFY(first);
        QVERIFY(second);
        // Each page's context reports to its own view.
        second->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/opened")));
        QCOMPARE(inFocus->temporaryCount(), 1);
        QCOMPARE(atHome->temporaryCount(), 0);
        first->context.openTemporaryTab(QUrl(QStringLiteral("https://example.com/opened")));
        QCOMPARE(atHome->temporaryCount(), 1);
        QCOMPARE(inFocus->temporaryCount(), 1);

        // Out of focus: the focus page goes, the home page stays.
        model.setFocusGroup(focusGroup(focusId, {}));
        QCOMPARE(atHome->viewOf(pageId(1)), first.data());
        QCOMPARE(inFocus->viewOf(pageId(1)), nullptr);
        QTRY_VERIFY(second.isNull());
        QVERIFY(first);
        QVERIFY(pool.contains(first));
    }

    // Moved from one focus tab group to another, as Add to Focus does in two
    // steps, with its home open: the focus page goes along, and the home
    // keeps its own.
    void pageMovesBetweenFocusTabGroups()
    {
        std::unique_ptr<TabGroupView> atHome = home();
        std::unique_ptr<TabGroupView> first = focus();
        std::unique_ptr<TabGroupView> second = focus(otherFocusId);
        QPointer<ItemView> homePage = atHome->viewOf(pageId(2));
        model.setFocusGroup(focusGroup(focusId, {pageId(2)}));
        QPointer<ItemView> view = first->viewOf(pageId(2));
        QVERIFY(view);
        QVERIFY(view != homePage);
        QTRY_VERIFY(page(view)->loaded);
        const QStringList loaded = loads;

        model.setFocusGroup(focusGroup(focusId, {}));
        model.setFocusGroup(focusGroup(otherFocusId, {pageId(2)}, 1));
        QCOMPARE(second->viewOf(pageId(2)), view.data());
        QCOMPARE(first->viewOf(pageId(2)), nullptr);
        QCOMPARE(atHome->viewOf(pageId(2)), homePage.data());
        QCoreApplication::processEvents();
        QVERIFY(view);
        QCOMPARE(loads, loaded);
    }

    // A page that leaves its focus tab group while its home is not open is
    // deleted on the next turn of the event loop.
    void releasedPageNotTakenIsDeleted()
    {
        model.setFocusGroup(focusGroup(focusId, {pageId(1)}));
        std::unique_ptr<TabGroupView> inFocus = focus();
        QPointer<ItemView> view = inFocus->viewOf(pageId(1));
        QVERIFY(page(view)->loaded);
        model.setFocusGroup(focusGroup(focusId, {}));
        QVERIFY(view);
        QTRY_VERIFY(view.isNull());

        // Its home opened later makes its own.
        std::unique_ptr<TabGroupView> atHome = home();
        QVERIFY(atHome->viewOf(pageId(1)));
    }

    // Two tab groups that hold the same item id, as after changes on two
    // computers: each keeps its own page through any number of syncs, with
    // the item in focus or not.
    void twoTabGroupsWithTheSameItemKeepTheirPages()
    {
        addOtherTabGroup({makePage(1)});
        std::unique_ptr<TabGroupView> first = home();
        std::unique_ptr<TabGroupView> second = home(otherTabGroupId);
        QPointer<ItemView> firstPage = first->viewOf(pageId(1));
        QPointer<ItemView> secondPage = second->viewOf(pageId(1));
        QVERIFY(firstPage);
        QVERIFY(secondPage);
        QVERIFY(firstPage != secondPage);

        // Changes that make both views sync, several times.
        for (int round = 0; round < 3; ++round) {
            Task changed = *model.task(taskId);
            changed.title = QStringLiteral("Release %1").arg(round);
            model.setTask(changed);
            model.setFocusGroup(focusGroup(focusId, {pageId(2 + round % 2)}));
            QCoreApplication::processEvents();
            QCOMPARE(first->viewOf(pageId(1)), firstPage.data());
            QCOMPARE(second->viewOf(pageId(1)), secondPage.data());
            first->setCurrentItem(pageId(1));
            QCOMPARE(viewStack(*first)->currentWidget(), firstPage.data());
        }

        // In focus, then out: each tab group keeps its own page, and the
        // focus tab group has a third.
        model.setFocusGroup(focusGroup(focusId, {pageId(1)}));
        std::unique_ptr<TabGroupView> inFocus = focus();
        QPointer<ItemView> focusPage = inFocus->viewOf(pageId(1));
        QVERIFY(focusPage);
        QVERIFY(focusPage != firstPage && focusPage != secondPage);
        QCOMPARE(first->viewOf(pageId(1)), firstPage.data());
        QCOMPARE(second->viewOf(pageId(1)), secondPage.data());
        model.setFocusGroup(focusGroup(focusId, {}));
        QCoreApplication::processEvents();
        QCOMPARE(first->viewOf(pageId(1)), firstPage.data());
        QCOMPARE(second->viewOf(pageId(1)), secondPage.data());
        QTRY_VERIFY(focusPage.isNull());
    }

    // A move whose destination arrives first, as a task file from sync: the
    // source keeps its page while it still holds the item, and the
    // destination makes its own. Once the source loses the item, its page
    // goes.
    void moveWhoseDestinationArrivesFirst()
    {
        addOtherTabGroup({});
        std::unique_ptr<TabGroupView> destination = home(otherTabGroupId);
        std::unique_ptr<TabGroupView> source = home();
        QPointer<ItemView> sourcePage = source->viewOf(pageId(2));
        QVERIFY(sourcePage);

        Task changed = *model.task(taskId);
        changed.tabGroups[1].items.push_back(makePage(2));
        model.setTask(changed);
        QVERIFY(destination->viewOf(pageId(2)));
        QVERIFY(destination->viewOf(pageId(2)) != sourcePage.data());
        QCOMPARE(source->viewOf(pageId(2)), sourcePage.data());

        changed.tabGroups[0].items.erase(changed.tabGroups[0].items.begin() + 1);
        model.setTask(changed);
        QCOMPARE(source->strip()->indexOfItem(pageId(2)), -1);
        QTRY_VERIFY(sourcePage.isNull());
        QVERIFY(destination->viewOf(pageId(2)));
    }

    // A move in one change, whose new home syncs first: the page goes along,
    // without a reload.
    void moveInOneChangeTakesThePage()
    {
        addOtherTabGroup({});
        std::unique_ptr<TabGroupView> destination = home(otherTabGroupId);
        std::unique_ptr<TabGroupView> source = home();
        QPointer<ItemView> moved = source->viewOf(pageId(2));
        QVERIFY(moved);
        const QStringList loaded = loads;

        Task changed = *model.task(taskId);
        changed.tabGroups[1].items.push_back(makePage(2));
        changed.tabGroups[0].items.erase(changed.tabGroups[0].items.begin() + 1);
        model.setTask(changed);
        QCOMPARE(destination->viewOf(pageId(2)), moved.data());
        QCOMPARE(source->strip()->indexOfItem(pageId(2)), -1);
        QCoreApplication::processEvents();
        QVERIFY(moved);
        QCOMPARE(loads, loaded);
    }

    // A closing view drops its pages: the other view makes its own.
    void closingViewDropsItsPages()
    {
        model.setFocusGroup(focusGroup(focusId, {pageId(1)}));
        std::unique_ptr<TabGroupView> inFocus = focus();
        QPointer<ItemView> view = inFocus->viewOf(pageId(1));
        QVERIFY(focusOwners->holderOf(pageId(1)));
        QCOMPARE(owners->holderOf(pageId(1)), nullptr);
        inFocus.reset();
        QVERIFY(view.isNull());
        QCOMPARE(focusOwners->holderOf(pageId(1)), nullptr);

        std::unique_ptr<TabGroupView> atHome = home();
        QVERIFY(owners->holderOf(pageId(2)));
        model.setFocusGroup(focusGroup(focusId, {}));
        QVERIFY(atHome->viewOf(pageId(1)));
        atHome.reset();
        QCOMPARE(owners->holderOf(pageId(1)), nullptr);
        QCOMPARE(owners->holderOf(pageId(2)), nullptr);
    }
};

MP_WEB_TEST_MAIN(TestPageOwners)
#include "tst_page_owners.moc"
