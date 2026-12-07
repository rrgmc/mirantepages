// Adapted from mirante-core tests/items/tst_view_pool.cpp.
//
// Tests ViewPool: the limit, the order of unloading, that a visible view is
// never unloaded, isFull(), adding a view twice, that a removed or deleted
// view is forgotten, and callbacks that call back into the pool.
#include "web/ViewPool.h"

#include <QStringList>
#include <QTest>

#include <memory>
#include <vector>

using namespace mirantepages;

class TestViewPool : public QObject {
    Q_OBJECT

    // The views of one test, named v0, v1 and so on, and the names of those
    // unloaded, in order.
    std::vector<std::unique_ptr<QObject>> views;
    QStringList unloaded;

    QObject *make(ViewPool &pool)
    {
        auto view = std::make_unique<QObject>();
        view->setObjectName(QStringLiteral("v%1").arg(views.size()));
        QObject *raw = view.get();
        views.push_back(std::move(view));
        pool.add(raw, [this, raw] { unloaded << raw->objectName(); });
        return raw;
    }

private slots:
    void init() { unloaded.clear(); }

    void cleanup() { views.clear(); }

    void defaultLimitIsTwelve()
    {
        ViewPool pool;
        QCOMPARE(pool.limit(), 12);
        for (int i = 0; i < 13; ++i)
            pool.setVisible(make(pool), false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v0")});
        QCOMPARE(pool.hiddenCount(), 12);
    }

    void hiddenUpToTheLimitStayLoaded()
    {
        ViewPool pool;
        pool.setLimit(2);
        QObject *a = make(pool);
        QObject *b = make(pool);
        QCOMPARE(pool.hiddenCount(), 0);
        pool.setVisible(a, false);
        pool.setVisible(b, false);
        QCOMPARE(pool.hiddenCount(), 2);
        QVERIFY(unloaded.isEmpty());
    }

    // Full once the hidden views reach the limit, so staged loading stops
    // before it would unload anything.
    void fullAtTheLimit()
    {
        ViewPool pool;
        pool.setLimit(2);
        QVERIFY(!pool.isFull());
        QObject *a = make(pool);
        QObject *b = make(pool);
        QVERIFY(!pool.isFull());
        pool.setVisible(a, false);
        QVERIFY(!pool.isFull());
        pool.setVisible(b, false);
        QVERIFY(pool.isFull());
        pool.setVisible(b, true);
        QVERIFY(!pool.isFull());

        ViewPool none;
        none.setLimit(0);
        QVERIFY(none.isFull());
    }

    // Those hidden longest go first, whatever order they were added in.
    void unloadsHiddenLongestFirst()
    {
        ViewPool pool;
        pool.setLimit(1);
        QObject *a = make(pool);
        QObject *b = make(pool);
        QObject *c = make(pool);
        pool.setVisible(c, false);
        pool.setVisible(a, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v2")});
        pool.setVisible(b, false);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("v2"), QStringLiteral("v0")}));
        QCOMPARE(pool.hiddenCount(), 1);
    }

    // Showing a view again and hiding it later makes it the newest hidden.
    void showingAgainResetsTheOrder()
    {
        ViewPool pool;
        pool.setLimit(2);
        QObject *a = make(pool);
        QObject *b = make(pool);
        QObject *c = make(pool);
        pool.setVisible(a, false);
        pool.setVisible(b, false);
        pool.setVisible(a, true);
        pool.setVisible(a, false);
        pool.setVisible(c, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v1")});
    }

    // Hiding a view that is already hidden keeps its place in the order.
    void hidingTwiceKeepsTheOrder()
    {
        ViewPool pool;
        pool.setLimit(1);
        QObject *a = make(pool);
        QObject *b = make(pool);
        pool.setVisible(a, false);
        pool.setVisible(b, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v0")});
        QObject *c = make(pool);
        pool.setVisible(b, false);
        pool.setVisible(c, false);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("v0"), QStringLiteral("v1")}));
    }

    // A view added again is not added twice: it keeps its state and its
    // first callback.
    void addingTwiceChangesNothing()
    {
        ViewPool pool;
        pool.setLimit(1);
        QObject *a = make(pool);
        QVERIFY(pool.contains(a));
        pool.setVisible(a, false);
        pool.add(a, [this] { unloaded << QStringLiteral("second"); });
        QCOMPARE(pool.hiddenCount(), 1);
        QObject *b = make(pool);
        pool.setVisible(b, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v0")});
        QVERIFY(!pool.contains(a));
        QVERIFY(pool.contains(b));
        pool.add(nullptr, [] {});
        QVERIFY(!pool.contains(nullptr));
    }

    void visibleIsNeverUnloaded()
    {
        ViewPool pool;
        pool.setLimit(0);
        QObject *a = make(pool);
        make(pool);
        make(pool);
        QVERIFY(unloaded.isEmpty());
        QCOMPARE(pool.hiddenCount(), 0);
        pool.setVisible(a, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("v0")});
    }

    // An unloaded view is forgotten. It is added again when it loads.
    void unloadedIsForgotten()
    {
        ViewPool pool;
        pool.setLimit(0);
        QObject *a = make(pool);
        pool.setVisible(a, false);
        QCOMPARE(unloaded.size(), 1);
        QVERIFY(!pool.contains(a));
        pool.setVisible(a, true);
        pool.setVisible(a, false);
        QCOMPARE(unloaded.size(), 1);
        pool.add(a, [this] { unloaded << QStringLiteral("again"); });
        pool.setVisible(a, false);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("v0"), QStringLiteral("again")}));
    }

    void removedIsForgotten()
    {
        ViewPool pool;
        pool.setLimit(1);
        QObject *a = make(pool);
        QObject *b = make(pool);
        pool.setVisible(a, false);
        QCOMPARE(pool.hiddenCount(), 1);
        pool.remove(a);
        QVERIFY(!pool.contains(a));
        QCOMPARE(pool.hiddenCount(), 0);
        pool.setVisible(b, false);
        pool.setVisible(a, false);
        QVERIFY(unloaded.isEmpty());
        // Removing what the pool does not know does nothing.
        pool.remove(a);
        QCOMPARE(pool.hiddenCount(), 1);
    }

    // A view deleted without remove is forgotten too.
    void deletedIsForgotten()
    {
        ViewPool pool;
        pool.setLimit(1);
        QObject *a = make(pool);
        QObject *b = make(pool);
        pool.setVisible(a, false);
        views.front().reset();
        QCOMPARE(pool.hiddenCount(), 0);
        pool.setVisible(b, false);
        QVERIFY(unloaded.isEmpty());
    }

    void loweringTheLimitUnloadsAtOnce()
    {
        ViewPool pool;
        pool.setLimit(4);
        for (int i = 0; i < 4; ++i)
            pool.setVisible(make(pool), false);
        QVERIFY(unloaded.isEmpty());
        pool.setLimit(1);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("v0"), QStringLiteral("v1"), QStringLiteral("v2")}));
        QCOMPARE(pool.hiddenCount(), 1);
        // Raising it unloads nothing.
        pool.setLimit(8);
        QCOMPARE(unloaded.size(), 3);
        // A negative limit counts as none.
        pool.setLimit(-1);
        QCOMPARE(pool.limit(), 0);
        QCOMPARE(pool.hiddenCount(), 0);
        QCOMPARE(unloaded.size(), 4);
    }

    // An unload callback that removes another hidden view and hides one
    // more, which asks the pool to unload again while it is unloading.
    void callbacksMayCallBack()
    {
        ViewPool pool;
        pool.setLimit(4);
        QObject a;
        QObject *b = make(pool);
        QObject *c = make(pool);
        QObject *e = make(pool);
        QObject *f = make(pool);
        pool.add(&a, [&] {
            unloaded << QStringLiteral("a");
            pool.remove(&a);
            pool.remove(b);
            pool.setVisible(f, false);
        });
        pool.setVisible(&a, false);
        pool.setVisible(b, false);
        pool.setVisible(c, false);
        pool.setVisible(e, false);
        QVERIFY(unloaded.isEmpty());
        // Lowering the limit unloads a. Its callback removes b and hides f,
        // which leaves c, e and f hidden. One more must go, and it is c.
        pool.setLimit(2);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("a"), QStringLiteral("v1")}));
        QCOMPARE(pool.hiddenCount(), 2);
        pool.remove(&a);
    }

    // An unload callback that adds the view again, as a view that loads
    // again at once would.
    void callbackMayAddAgain()
    {
        ViewPool pool;
        pool.setLimit(0);
        QObject a;
        pool.add(&a, [&] {
            unloaded << QStringLiteral("a");
            pool.add(&a, [this] { unloaded << QStringLiteral("again"); });
        });
        pool.setVisible(&a, false);
        QCOMPARE(unloaded, QStringList{QStringLiteral("a")});
        QCOMPARE(pool.hiddenCount(), 0);
        QVERIFY(pool.contains(&a));
        pool.setVisible(&a, false);
        QCOMPARE(unloaded, (QStringList{QStringLiteral("a"), QStringLiteral("again")}));
    }
};

QTEST_GUILESS_MAIN(TestViewPool)
#include "tst_view_pool.moc"
