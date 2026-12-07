// Tests UndoBar: hidden at first, shown with the text, hidden after the
// timeout, the time restarted by a new message, Undo and the close button,
// and the amber colours with no frame.
#include "ui/Tints.h"
#include "ui/UndoBar.h"

#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

using namespace mirantepages;

class TestUndoBar : public QObject {
    Q_OBJECT

private slots:
    void hiddenAtFirst()
    {
        UndoBar bar;
        QVERIFY(bar.isHidden());
        QVERIFY(bar.text().isEmpty());
    }

    void showsTheMessage()
    {
        UndoBar bar;
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QVERIFY(!bar.isHidden());
        QCOMPARE(bar.text(), QStringLiteral("Removed 'Notes'."));
    }

    void looksLikeTheWarningBar()
    {
        UndoBar bar;
        QCOMPARE(bar.frameShape(), QFrame::NoFrame);
        QVERIFY(bar.autoFillBackground());
        QCOMPARE(bar.palette().color(QPalette::Window), tints::problemFill());
        QCOMPARE(bar.palette().color(QPalette::WindowText), tints::problemText());
    }

    void hidesAfterTheTimeout()
    {
        UndoBar bar;
        bar.setTimeout(50);
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QVERIFY(!bar.isHidden());
        QTRY_VERIFY_WITH_TIMEOUT(bar.isHidden(), 2000);
    }

    void tenSecondsByDefault()
    {
        UndoBar bar;
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QTest::qWait(200);
        QVERIFY(!bar.isHidden());
    }

    void newMessageRestartsTheTime()
    {
        UndoBar bar;
        bar.setTimeout(1000);
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QTest::qWait(600);
        bar.showMessage(QStringLiteral("Removed 'Spec'."));
        QCOMPARE(bar.text(), QStringLiteral("Removed 'Spec'."));
        QTest::qWait(600);
        QVERIFY(!bar.isHidden());   // 1200 ms after the first message
        QTRY_VERIFY_WITH_TIMEOUT(bar.isHidden(), 3000);
    }

    void undoSignalsAndHides()
    {
        UndoBar bar;
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QSignalSpy spy(&bar, &UndoBar::undoRequested);
        auto *undo = bar.findChild<QPushButton *>(QStringLiteral("undoButton"));
        QVERIFY(undo);
        QCOMPARE(undo->text(), QStringLiteral("Undo"));
        undo->click();
        QCOMPARE(spy.count(), 1);
        QVERIFY(bar.isHidden());
    }

    void closeHidesWithoutUndo()
    {
        UndoBar bar;
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        QSignalSpy spy(&bar, &UndoBar::undoRequested);
        auto *close = bar.findChild<QToolButton *>(QStringLiteral("undoClose"));
        QVERIFY(close);
        close->click();
        QVERIFY(bar.isHidden());
        QCOMPARE(spy.count(), 0);
    }

    void closedBarStaysHidden()
    {
        // The timer of a closed bar must not matter: showing again restarts it.
        UndoBar bar;
        bar.setTimeout(100);
        bar.showMessage(QStringLiteral("Removed 'Notes'."));
        bar.findChild<QToolButton *>(QStringLiteral("undoClose"))->click();
        QTest::qWait(150);
        QVERIFY(bar.isHidden());
        bar.showMessage(QStringLiteral("Removed 'Spec'."));
        QVERIFY(!bar.isHidden());
        QTRY_VERIFY_WITH_TIMEOUT(bar.isHidden(), 2000);
    }
};

QTEST_MAIN(TestUndoBar)
#include "tst_undo_bar.moc"
