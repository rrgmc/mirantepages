// Tests TabLoader with fake views whose loads end only when the test says
// so: at most atOnce loads at a time, the order given, light, loaded and
// deleted views skipped, loading stopped for good by full(), a view that
// never finishes given up after the time limit, stop() and start() again.
#include "kinds/ItemView.h"
#include "ui/TabLoader.h"

#include <QPointer>
#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <vector>

using namespace mirantepages;

namespace {

// The names of the views whose load() ran, in order.
QStringList loads;

class FakePage : public ItemView {
    Q_OBJECT
public:
    explicit FakePage(const QString &name, bool heavy = true)
        : heavy(heavy)
    {
        setObjectName(name);
    }
    bool isHeavy() const override { return heavy; }
    bool isLoaded() const override { return !heavy || loaded; }
    void load() override
    {
        loads << objectName();
        loaded = true;
        emit loadedChanged(true);
        if (finishAtOnce)
            emit loadFinished();
    }
    void finish() { emit loadFinished(); }

    bool heavy;
    bool loaded = false;
    bool finishAtOnce = false;
};

} // namespace

class TestTabLoader : public QObject {
    Q_OBJECT

    std::vector<std::unique_ptr<FakePage>> pages;

    // Pages named p1 to pcount.
    QList<ItemView *> makePages(int count)
    {
        pages.clear();
        QList<ItemView *> views;
        for (int i = 1; i <= count; ++i) {
            pages.push_back(std::make_unique<FakePage>(QStringLiteral("p%1").arg(i)));
            views << pages.back().get();
        }
        return views;
    }

    FakePage *page(int n) { return pages.at(std::size_t(n - 1)).get(); }

private slots:
    void init() { loads.clear(); }

    void loadsAFewAtOnceInOrder()
    {
        const QList<ItemView *> views = makePages(5);
        TabLoader loader;
        QSignalSpy finished(&loader, &TabLoader::finished);
        loader.setAtOnce(2);
        loader.start(views);
        QVERIFY(loader.isRunning());
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p2")}));

        page(2)->finish();
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p2"), QStringLiteral("p3")}));
        // A view that finishes twice frees one slot only.
        page(2)->finish();
        QCOMPARE(loads.size(), 3);
        page(1)->finish();
        QCOMPARE(loads.last(), QStringLiteral("p4"));
        page(3)->finish();
        QCOMPARE(loads.last(), QStringLiteral("p5"));
        QCOMPARE(finished.count(), 0);
        page(4)->finish();
        QCOMPARE(finished.count(), 0);
        page(5)->finish();
        QCOMPARE(finished.count(), 1);
        QVERIFY(!loader.isRunning());
        QCOMPARE(loads.size(), 5);
    }

    void threeByDefault()
    {
        const QList<ItemView *> views = makePages(5);
        TabLoader loader;
        loader.start(views);
        QCOMPARE(loads.size(), 3);
        // At least one.
        loader.stop();
        loads.clear();
        loader.setAtOnce(0);
        loader.start(makePages(3));
        QCOMPARE(loads.size(), 1);
    }

    void loadsThatEndAtOnce()
    {
        const QList<ItemView *> views = makePages(4);
        for (auto &page : pages)
            page->finishAtOnce = true;
        TabLoader loader;
        QSignalSpy finished(&loader, &TabLoader::finished);
        loader.setAtOnce(1);
        loader.start(views);
        QCOMPARE(loads.size(), 4);
        QCOMPARE(finished.count(), 1);
        QVERIFY(!loader.isRunning());
    }

    void skipsLightLoadedAndDeletedViews()
    {
        QList<ItemView *> views = makePages(4);
        page(2)->loaded = true;
        FakePage light(QStringLiteral("light"), false);
        views.insert(1, &light);
        auto deleted = std::make_unique<FakePage>(QStringLiteral("deleted"));
        views.insert(3, deleted.get());
        views.insert(0, nullptr);
        TabLoader loader;
        loader.setAtOnce(1);
        loader.start(views);
        deleted.reset();
        QCOMPARE(loads, QStringList{QStringLiteral("p1")});
        page(1)->finish();
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p3")}));
        page(3)->finish();
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p3"), QStringLiteral("p4")}));
    }

    void deletedWhileLoadingFreesItsSlot()
    {
        const QList<ItemView *> views = makePages(3);
        TabLoader loader;
        loader.setAtOnce(1);
        loader.start(views);
        QCOMPARE(loads, QStringList{QStringLiteral("p1")});
        pages.front().reset();
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p2")}));
    }

    void stopsForGoodWhenFull()
    {
        const QList<ItemView *> views = makePages(5);
        TabLoader loader;
        QSignalSpy finished(&loader, &TabLoader::finished);
        bool full = false;
        loader.setFull([&full] { return full; });
        loader.setAtOnce(2);
        loader.start(views);
        QCOMPARE(loads.size(), 2);
        full = true;
        page(1)->finish();
        QCOMPARE(loads.size(), 2);
        QCOMPARE(finished.count(), 1);
        QVERIFY(!loader.isRunning());
        // Not again when no longer full.
        full = false;
        page(2)->finish();
        QCOMPARE(loads.size(), 2);

        // Full from the start: nothing loads.
        loads.clear();
        full = true;
        loader.start(makePages(2));
        QVERIFY(loads.isEmpty());
        QCOMPARE(finished.count(), 2);
    }

    // The limit is 30 seconds; the test shortens it through the loader's
    // "timeLimit" property, in milliseconds.
    void givesUpOnAViewThatNeverFinishes()
    {
        const QList<ItemView *> views = makePages(2);
        TabLoader loader;
        loader.setProperty("timeLimit", 50);
        loader.setAtOnce(1);
        loader.start(views);
        QCOMPARE(loads, QStringList{QStringLiteral("p1")});
        QTRY_COMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p2")}));
    }

    void stopAndStartAgain()
    {
        const QList<ItemView *> views = makePages(4);
        TabLoader loader;
        QSignalSpy finished(&loader, &TabLoader::finished);
        loader.setAtOnce(1);
        loader.start(views);
        loader.stop();
        QVERIFY(!loader.isRunning());
        page(1)->finish();
        QCOMPARE(loads, QStringList{QStringLiteral("p1")});
        QCOMPARE(finished.count(), 0);

        // start() replaces what was going on.
        loader.start({page(3), page(4)});
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p3")}));
        loader.start({page(2)});
        QCOMPARE(loads, (QStringList{QStringLiteral("p1"), QStringLiteral("p3"), QStringLiteral("p2")}));
        page(3)->finish();
        QCOMPARE(loads.size(), 3);
        page(2)->finish();
        QCOMPARE(finished.count(), 1);

        // Nothing to load: finished at once.
        loader.start({});
        QCOMPARE(finished.count(), 2);
    }
};

QTEST_MAIN(TestTabLoader)
#include "tst_tab_loader.moc"
