// Adapted from mirante-core tests/ui/tst_attached_dialogs.cpp, its macOS part.
// Tests that on macOS a modal dialog of a visible window is attached to that
// window, also one that exec() marks modal, unless it is not shown on screen.
#include "platform/AttachedDialogs.h"

#include <QDialog>
#include <QTest>
#include <QWidget>

using namespace mirantepages;

class TestAttachedDialogsMacos : public QObject
{
    Q_OBJECT

private slots:
    void attachesModalDialogsOfWindows()
    {
        QWidget window;
        window.resize(400, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QDialog dialog(&window);
        dialog.setWindowModality(Qt::ApplicationModal);
        QCOMPARE(platform::attachTarget(&dialog), &window);
        // exec() marks the dialog with WA_ShowModal before its modality.
        QDialog execed(&window);
        execed.setAttribute(Qt::WA_ShowModal);
        QCOMPARE(platform::attachTarget(&execed), &window);
    }

    // A dialog that shows a native dialog, such as QFileDialog with the save
    // panel, has its own window off screen; attaching it would show it.
    void leavesDialogsOffScreenAlone()
    {
        QWidget window;
        window.resize(400, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QDialog dialog(&window);
        dialog.setAttribute(Qt::WA_ShowModal);
        dialog.setAttribute(Qt::WA_DontShowOnScreen);
        QCOMPARE(platform::attachTarget(&dialog), nullptr);
    }
};

QTEST_MAIN(TestAttachedDialogsMacos)
#include "tst_attached_dialogs_macos.moc"
