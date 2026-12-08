// Tests PageFreezer: the pages of a window are frozen and not visible after
// freeze(), active after thaw(), and visible again only when their view is;
// a page deleted while frozen; a second freeze() that adds a new view; thaw()
// of one window leaves another frozen; a window deleted while frozen. Also
// what Qt does by itself: minimising a window hides its pages, and a visible
// page cannot be frozen. Pages load data: addresses in a profile that keeps
// nothing.
#include "web/PageFreezer.h"

#include "../support/WebTestMain.h"

#include <QPointer>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QTest>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include <memory>

using namespace mirantepages;

namespace {

using State = QWebEnginePage::LifecycleState;

// A window of web views in a stack, as a tab group shows its tabs: the first
// view is current, the others are hidden tabs.
class Window : public QWidget {
public:
    explicit Window(QWebEngineProfile *profile) : profile(profile)
    {
        stack = new QStackedWidget(this);
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(stack);
        resize(400, 300);
    }

    // A view with a loaded page, added to the stack.
    QWebEngineView *addView(const QString &text)
    {
        auto *view = new QWebEngineView;
        auto *page = new QWebEnginePage(profile, view);
        view->setPage(page);
        stack->addWidget(view);
        QSignalSpy loaded(page, &QWebEnginePage::loadFinished);
        page->load(QUrl(QStringLiteral("data:text/html,<p>%1</p>").arg(text)));
        if (!loaded.wait(10000) || !loaded.at(0).at(0).toBool())
            return nullptr;
        return view;
    }

    QWebEngineProfile *profile;
    QStackedWidget *stack;
};

} // namespace

class TestPageFreezer : public QObject {
    Q_OBJECT

private:
    // Off the record: the profile keeps nothing on disk.
    std::unique_ptr<QWebEngineProfile> profile;

    // A shown window with a current view and a hidden one.
    std::unique_ptr<Window> makeWindow()
    {
        auto window = std::make_unique<Window>(profile.get());
        window->show();
        if (!QTest::qWaitForWindowExposed(window.get()))
            return nullptr;
        if (!window->addView(QStringLiteral("current")) || !window->addView(QStringLiteral("hidden")))
            return nullptr;
        return window;
    }

    static QWebEnginePage *pageAt(Window &window, int index)
    {
        auto *view = qobject_cast<QWebEngineView *>(window.stack->widget(index));
        return view ? view->page() : nullptr;
    }

private slots:
    void initTestCase()
    {
        profile = std::make_unique<QWebEngineProfile>();
        QVERIFY(profile->isOffTheRecord());
    }

    void cleanupTestCase() { profile.reset(); }

    void freezesAndThaws()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        QWebEnginePage *current = pageAt(*window, 0);
        QWebEnginePage *hidden = pageAt(*window, 1);
        QVERIFY(current->isVisible());
        QVERIFY(!hidden->isVisible());
        QCOMPARE(current->lifecycleState(), State::Active);
        QCOMPARE(hidden->lifecycleState(), State::Active);

        PageFreezer freezer;
        QVERIFY(!freezer.isFrozen(window.get()));
        freezer.freeze(window.get());
        QVERIFY(freezer.isFrozen(window.get()));
        QVERIFY(!current->isVisible());
        QVERIFY(!hidden->isVisible());
        QTRY_COMPARE(current->lifecycleState(), State::Frozen);
        QTRY_COMPARE(hidden->lifecycleState(), State::Frozen);

        freezer.thaw(window.get());
        QVERIFY(!freezer.isFrozen(window.get()));
        QCOMPARE(current->lifecycleState(), State::Active);
        QCOMPARE(hidden->lifecycleState(), State::Active);
        // Only the current tab is visible again.
        QVERIFY(current->isVisible());
        QVERIFY(!hidden->isVisible());

        // A second thaw does nothing.
        freezer.thaw(window.get());
        QCOMPARE(current->lifecycleState(), State::Active);
    }

    void pageDeletedWhileFrozen()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        QPointer<QWebEnginePage> current = pageAt(*window, 0);
        QWidget *hiddenView = window->stack->widget(1);
        PageFreezer freezer;
        freezer.freeze(window.get());
        QTRY_COMPARE(current->lifecycleState(), State::Frozen);

        delete hiddenView;
        freezer.thaw(window.get());
        QVERIFY(current);
        QCOMPARE(current->lifecycleState(), State::Active);
        QVERIFY(current->isVisible());
    }

    void secondFreezeAddsNewViews()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        PageFreezer freezer;
        freezer.freeze(window.get());
        QTRY_COMPARE(pageAt(*window, 0)->lifecycleState(), State::Frozen);

        // A view made while the window is hidden, as by staged loading, is
        // not frozen until the next freeze().
        QWebEngineView *later = window->addView(QStringLiteral("later"));
        QVERIFY(later);
        QTest::qWait(50);
        QCOMPARE(later->page()->lifecycleState(), State::Active);

        freezer.freeze(window.get());
        QTRY_COMPARE(later->page()->lifecycleState(), State::Frozen);
        QCOMPARE(pageAt(*window, 0)->lifecycleState(), State::Frozen);

        freezer.thaw(window.get());
        QCOMPARE(later->page()->lifecycleState(), State::Active);
        QCOMPARE(pageAt(*window, 0)->lifecycleState(), State::Active);
    }

    void thawOfAnotherWindowLeavesThisOneFrozen()
    {
        std::unique_ptr<Window> first = makeWindow();
        std::unique_ptr<Window> second = makeWindow();
        QVERIFY(first);
        QVERIFY(second);
        PageFreezer freezer;
        freezer.freeze(first.get());
        freezer.freeze(second.get());
        QTRY_COMPARE(pageAt(*first, 0)->lifecycleState(), State::Frozen);
        QTRY_COMPARE(pageAt(*second, 0)->lifecycleState(), State::Frozen);

        freezer.thaw(second.get());
        QCOMPARE(pageAt(*second, 0)->lifecycleState(), State::Active);
        QVERIFY(freezer.isFrozen(first.get()));
        QVERIFY(!freezer.isFrozen(second.get()));
        QCOMPARE(pageAt(*first, 0)->lifecycleState(), State::Frozen);
        QCOMPARE(pageAt(*first, 1)->lifecycleState(), State::Frozen);
        QVERIFY(!pageAt(*first, 0)->isVisible());
    }

    // thaw() of a window not frozen, and a null window, do nothing.
    void thawOfAWindowNotFrozenDoesNothing()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        PageFreezer freezer;
        freezer.thaw(window.get());
        QVERIFY(pageAt(*window, 0)->isVisible());
        QCOMPARE(pageAt(*window, 0)->lifecycleState(), State::Active);
        freezer.freeze(nullptr);
        freezer.thaw(nullptr);
        QVERIFY(!freezer.isFrozen(nullptr));
    }

    void windowDeletedWhileFrozen()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        PageFreezer freezer;
        freezer.freeze(window.get());
        QWidget *raw = window.get();
        window.reset();
        QVERIFY(!freezer.isFrozen(raw));
    }

    // What the design relies on, from Qt WebEngine's sources: Qt refuses to
    // freeze a visible page, and recommends Active for it.
    void visiblePageIsNotFrozen()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        QWebEnginePage *current = pageAt(*window, 0);
        QCOMPARE(current->recommendedState(), State::Active);
        QTest::ignoreMessage(QtWarningMsg,
                             "setLifecycleState: failed to transition from Active to Frozen state: page is visible");
        current->setLifecycleState(State::Frozen);
        QCOMPARE(current->lifecycleState(), State::Active);
    }

    // Minimising a window sends its children spontaneous hide events, so Qt
    // marks the current page not visible by itself; restoring shows it, and
    // a page shown again becomes active.
    void minimisingHidesThePages()
    {
        std::unique_ptr<Window> window = makeWindow();
        QVERIFY(window);
        QWebEnginePage *current = pageAt(*window, 0);
        window->setWindowState(Qt::WindowMinimized);
        QVERIFY(!current->isVisible());
        QTRY_COMPARE(current->recommendedState(), State::Frozen);

        PageFreezer freezer;
        freezer.freeze(window.get());
        QTRY_COMPARE(current->lifecycleState(), State::Frozen);
        window->setWindowState(Qt::WindowNoState);
        QVERIFY(current->isVisible());
        QCOMPARE(current->lifecycleState(), State::Active);
        freezer.thaw(window.get());
        QVERIFY(current->isVisible());
        QVERIFY(!pageAt(*window, 1)->isVisible());
        QCOMPARE(pageAt(*window, 1)->lifecycleState(), State::Active);
    }
};

MP_WEB_TEST_MAIN(TestPageFreezer)
#include "tst_page_freezer.moc"
