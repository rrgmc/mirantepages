// Adapted from favdir tests/tst_windowplacement.cpp.
//
// Tests windowplacement: the name of a monitor setup, and where a saved
// window goes on the screens there are, with one screen left of the primary
// at negative coordinates.
#include "ui/WindowPlacement.h"

#include <QTest>

using namespace mirantepages;

namespace {

// A wide primary screen at the origin, and a smaller one left of it; their
// free areas leave out a task bar 40 high.
const QRect primary(0, 0, 3440, 1440);
const QRect left(-2560, 0, 2560, 1080);
const QRect primaryFree(0, 0, 3440, 1400);
const QRect leftFree(-2560, 0, 2560, 1040);
const QMargins frame(8, 31, 8, 8);

} // namespace

class TestWindowPlacement : public QObject {
    Q_OBJECT

private slots:
    void setupKeyNamesEachScreen()
    {
        QCOMPARE(windowplacement::setupKey({primary, left}), QStringLiteral("2560x1080-2560+0,3440x1440+0+0"));
        QCOMPARE(windowplacement::setupKey({primary}), QStringLiteral("3440x1440+0+0"));
        QCOMPARE(windowplacement::setupKey({QRect(0, -1080, 1920, 1080)}), QStringLiteral("1920x1080+0-1080"));
        QCOMPARE(windowplacement::setupKey({}), QString());
    }

    // The order of QGuiApplication::screens() changes when a monitor leaves
    // and returns; the name does not.
    void setupKeyIgnoresTheOrder()
    {
        QCOMPARE(windowplacement::setupKey({primary, left}), windowplacement::setupKey({left, primary}));
        QVERIFY(windowplacement::setupKey({primary, left}) != windowplacement::setupKey({primary}));
    }

    // A window on the primary screen stays there, whichever screen comes
    // first in the list: the reported case opened it on the left one.
    void staysOnItsScreen()
    {
        const QRect saved(200, 120, 2400, 1100);
        QCOMPARE(windowplacement::placed(saved, {primaryFree, leftFree}, frame), saved);
        QCOMPARE(windowplacement::placed(saved, {leftFree, primaryFree}, frame), saved);
    }

    void staysOnAScreenAtNegativeCoordinates()
    {
        const QRect saved(-2400, 100, 1800, 800);
        QCOMPARE(windowplacement::placed(saved, {primaryFree, leftFree}, frame), saved);
    }

    // Across two screens, the window goes to the one holding its centre.
    void movesInsideTheScreenHoldingItsCentre()
    {
        const QRect saved(-300, 100, 1000, 600);
        const QRect result = windowplacement::placed(saved, {primaryFree, leftFree}, frame);
        QCOMPARE(result, QRect(8, 100, 1000, 600));
    }

    // Its centre on no screen, the window goes to the one it overlaps most.
    void movesToTheScreenItOverlapsMost()
    {
        // The centre is below the left screen, in no free area.
        const QRect saved(-2000, 900, 800, 400);
        const QRect result = windowplacement::placed(saved, {primaryFree, leftFree}, frame);
        QCOMPARE(result, QRect(-2000, 1040 - 8 - 400, 800, 400));
    }

    // Saved on a monitor that is gone: centred on the primary screen.
    void lostWindowGoesToThePrimaryScreen()
    {
        const QRect saved(-2400, 100, 1800, 800);
        const QRect result = windowplacement::placed(saved, {primaryFree}, frame);
        QCOMPARE(result.size(), saved.size());
        QCOMPARE(result.center(), primaryFree.center());
    }

    // Too big for the screen it goes to: made smaller, frame included.
    void shrinksToFit()
    {
        const QRect saved(100, 50, 3000, 1400);
        const QRect result = windowplacement::placed(saved, {leftFree}, frame);
        QCOMPARE(result.size(), QSize(2560 - 16, 1040 - 39));
        QVERIFY(leftFree.contains(result.marginsAdded(frame)));
    }

    // The title bar is kept on the screen, below its top edge.
    void keepsTheTitleBarOnTheScreen()
    {
        const QRect saved(100, 0, 800, 600);
        QCOMPARE(windowplacement::placed(saved, {primaryFree}, frame), QRect(100, 31, 800, 600));
    }

    void nothingToPlaceOn()
    {
        const QRect saved(100, 100, 800, 600);
        QCOMPARE(windowplacement::placed(saved, {}, frame), saved);
        QCOMPARE(windowplacement::placed(QRect(), {primaryFree}, frame), QRect());
    }
};

QTEST_GUILESS_MAIN(TestWindowPlacement)
#include "tst_window_placement.moc"
