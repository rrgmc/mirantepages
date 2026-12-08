// Tests platform::setAppIcon() on Windows and Linux, where it sets the window
// icon from the PNG files. On macOS the bundle's .icns is the icon.
#include "platform/AppIcon.h"

#include <QApplication>
#include <QIcon>
#include <QTest>

using namespace mirantepages;

class TestAppIconWindowsLinux : public QObject {
    Q_OBJECT
private slots:
    void setsTheWindowIcon()
    {
        platform::setAppIcon();
        QVERIFY(QApplication::windowIcon().availableSizes().contains(QSize(32, 32)));
    }
};

QTEST_MAIN(TestAppIconWindowsLinux)
#include "tst_app_icon_windows_linux.moc"
