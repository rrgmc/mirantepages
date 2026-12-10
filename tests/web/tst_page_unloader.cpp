// Tests PageUnloader: the default delay, that nothing unloads before the
// delay or while shown, that the request repeats while hidden, that resumed()
// follows only an unload, that a delay of 0 never unloads, and that a delay
// changed while hidden starts again.
#include "web/PageUnloader.h"

#include <QSignalSpy>
#include <QTest>

using namespace mirantepages;

class TestPageUnloader : public QObject {
    Q_OBJECT

private slots:
    void defaultDelayIsFiveMinutes()
    {
        PageUnloader unloader;
        QCOMPARE(unloader.delay(), 5 * 60 * 1000);
        QVERIFY(!unloader.isHidden());
        QVERIFY(!unloader.hasUnloaded());
    }

    void shownNeverUnloads()
    {
        PageUnloader unloader;
        unloader.setDelay(10);
        QSignalSpy unloads(&unloader, &PageUnloader::unloadRequested);
        QTest::qWait(50);
        QCOMPARE(unloads.count(), 0);
    }

    void hiddenUnloadsAfterTheDelayAndAgain()
    {
        PageUnloader unloader;
        unloader.setDelay(20);
        QSignalSpy unloads(&unloader, &PageUnloader::unloadRequested);
        QSignalSpy resumes(&unloader, &PageUnloader::resumed);
        unloader.setHidden(true);
        QVERIFY(unloader.isHidden());
        QCOMPARE(unloads.count(), 0);
        // Waits for each request rather than counting them: on a slow machine
        // the timer can fire several times between two checks.
        QVERIFY(unloads.wait(5000));
        QVERIFY(unloader.hasUnloaded());
        // Again at each further delay, for pages loaded meanwhile.
        const qsizetype first = unloads.count();
        QVERIFY(unloads.wait(5000));
        QVERIFY(unloads.count() > first);

        unloader.setHidden(false);
        QCOMPARE(resumes.count(), 1);
        QVERIFY(!unloader.hasUnloaded());
        const int before = int(unloads.count());
        QTest::qWait(60);
        QCOMPARE(unloads.count(), before);
    }

    // Shown again before the delay: nothing unloaded, so nothing resumes.
    void shownBeforeTheDelay()
    {
        PageUnloader unloader;
        unloader.setDelay(60 * 1000);
        QSignalSpy unloads(&unloader, &PageUnloader::unloadRequested);
        QSignalSpy resumes(&unloader, &PageUnloader::resumed);
        unloader.setHidden(true);
        unloader.setHidden(false);
        QCOMPARE(unloads.count(), 0);
        QCOMPARE(resumes.count(), 0);
    }

    void zeroNeverUnloads()
    {
        PageUnloader unloader;
        unloader.setDelay(0);
        QSignalSpy unloads(&unloader, &PageUnloader::unloadRequested);
        unloader.setHidden(true);
        QTest::qWait(50);
        QCOMPARE(unloads.count(), 0);
        unloader.setDelay(-5);
        QCOMPARE(unloader.delay(), 0);
    }

    // A delay set while hidden takes effect at once, counted from then.
    void delayChangedWhileHidden()
    {
        PageUnloader unloader;
        unloader.setDelay(0);
        QSignalSpy unloads(&unloader, &PageUnloader::unloadRequested);
        unloader.setHidden(true);
        unloader.setDelay(10);
        QTRY_VERIFY(unloads.count() >= 1);
    }
};

QTEST_MAIN(TestPageUnloader)
#include "tst_page_unloader.moc"
