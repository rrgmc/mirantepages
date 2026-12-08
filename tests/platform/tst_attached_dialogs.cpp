// Adapted from mirante-core tests/ui/tst_attached_dialogs.cpp.
// Tests platform::attachTarget: a dialog of a dialog, a non-modal dialog and a
// dialog without a parent are never attached. Whether a modal dialog of a
// visible window is attached to it differs between systems; see
// tst_attached_dialogs_<system>.cpp.
#include "platform/AttachedDialogs.h"

#include <QDialog>
#include <QTest>
#include <QWidget>

using namespace mirantepages;

class TestAttachedDialogs : public QObject
{
    Q_OBJECT

private slots:
    void attachesOnlyDialogsOfWindows()
    {
        QWidget window;
        window.resize(400, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QDialog dialog(&window);
        dialog.setWindowModality(Qt::ApplicationModal);
        // A dialog of a dialog stays as it is.
        QDialog nested(&dialog);
        nested.setWindowModality(Qt::ApplicationModal);
        QDialog modeless(&window);
        QDialog orphan;
        orphan.setWindowModality(Qt::ApplicationModal);

        QCOMPARE(platform::attachTarget(&nested), nullptr);
        QCOMPARE(platform::attachTarget(&modeless), nullptr);
        QCOMPARE(platform::attachTarget(&orphan), nullptr);
        QCOMPARE(platform::attachTarget(nullptr), nullptr);
    }
};

QTEST_MAIN(TestAttachedDialogs)
#include "tst_attached_dialogs.moc"
