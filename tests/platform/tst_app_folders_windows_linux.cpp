// Tests that Windows and Linux have no temporary places: paths that are
// temporary on macOS are not.
#include "platform/base/AppFolders.h"

#include <QTest>

using namespace mirantepages;

class TestAppFoldersWindowsLinux : public QObject {
    Q_OBJECT
private slots:
    void noTemporaryPlaces()
    {
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("/Volumes/Mirante Pages/Mirante Pages.app/Contents/MacOS")));
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral(
            "/private/var/folders/xy/abc/T/AppTranslocation/1234-5678/d/Mirante Pages.app/Contents/MacOS")));
    }
};

QTEST_MAIN(TestAppFoldersWindowsLinux)
#include "tst_app_folders_windows_linux.moc"
