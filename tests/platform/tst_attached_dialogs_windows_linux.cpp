// Adapted from mirante-core tests/ui/tst_attached_dialogs.cpp. Tests that on
// Windows and Linux no dialog is attached, not even a modal one of a visible
// window.
#include "platform/AttachedDialogs.h"

#include <QDialog>
#include <QTest>
#include <QWidget>

using namespace mirantepages;

class TestAttachedDialogsWindowsLinux : public QObject
{
    Q_OBJECT

private slots:
    void attachesNothing()
    {
        QWidget window;
        window.resize(400, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QDialog dialog(&window);
        dialog.setWindowModality(Qt::ApplicationModal);
        QCOMPARE(platform::attachTarget(&dialog), nullptr);
    }
};

QTEST_MAIN(TestAttachedDialogsWindowsLinux)
#include "tst_attached_dialogs_windows_linux.moc"
