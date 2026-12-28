// Tests DockClicks: a click counts as one on the app in front only once the
// app's event loop has waited long enough since the app came to the front.
#include "platform/DockClicks.h"

#include <QTest>

using namespace mirantepages;
using platform::DockClicks;

namespace {

// The event loop waits from one time to another.
void wait(DockClicks &clicks, double from, double to)
{
    clicks.waitStarted(from);
    clicks.waitEnded(to);
}

} // namespace

class TestDockClicks : public QObject {
    Q_OBJECT
private slots:
    void inFrontOnceTheAppHasSettled()
    {
        DockClicks clicks;
        clicks.cameToFront();
        wait(clicks, 10, 15);
        QVERIFY(clicks.clickIsInFront());
    }

    void theClickThatActivatesIsNotInFront()
    {
        DockClicks clicks;
        wait(clicks, 0, 10);
        clicks.cameToFront();
        QVERIFY(!clicks.clickIsInFront());
    }

    // The event of one click waits while the app shows its window.
    void aBusyAppDoesNotSettle()
    {
        DockClicks clicks;
        wait(clicks, 0, 10);
        clicks.cameToFront();
        wait(clicks, 10.25, 10.30);
        // Busy from here until 13.
        QVERIFY(!clicks.clickIsInFront());
        clicks.waitStarted(13);
        clicks.waitEnded(13.1);
        QVERIFY(!clicks.clickIsInFront());
    }

    void shortWaitsAddUp()
    {
        DockClicks clicks;
        clicks.cameToFront();
        for (int i = 0; i < 6; ++i)
            wait(clicks, i, i + 0.1);
        QVERIFY(clicks.clickIsInFront());
    }

    // The reopen event can come before the notice that the app is active.
    void notInFrontBeforeTheNotice()
    {
        DockClicks clicks;
        clicks.cameToFront();
        wait(clicks, 0, 10);
        clicks.leftFront();
        wait(clicks, 10, 60);
        QVERIFY(!clicks.clickIsInFront());
        clicks.cameToFront();
        QVERIFY(!clicks.clickIsInFront());
    }

    void comingToTheFrontAgainStartsOver()
    {
        DockClicks clicks;
        clicks.cameToFront();
        wait(clicks, 0, 10);
        clicks.cameToFront();    // unhidden, then made active
        QVERIFY(!clicks.clickIsInFront());
    }
};

QTEST_APPLESS_MAIN(TestDockClicks)
#include "tst_dock_clicks.moc"
