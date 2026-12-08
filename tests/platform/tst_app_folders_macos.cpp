// Tests the temporary places of macOS: a disk image, and a copy that
// Gatekeeper translocated.
#include "platform/base/AppFolders.h"

#include <QTest>

using namespace mirantepages;

class TestAppFoldersMacos : public QObject {
    Q_OBJECT
private slots:
    void temporaryPlaces()
    {
        QVERIFY(platform::runsFromTemporaryPlace(QStringLiteral("/Volumes/Mirante Pages/Mirante Pages.app/Contents/MacOS")));
        QVERIFY(platform::runsFromTemporaryPlace(QStringLiteral(
            "/private/var/folders/xy/abc/T/AppTranslocation/1234-5678/d/Mirante Pages.app/Contents/MacOS")));
    }
};

QTEST_MAIN(TestAppFoldersMacos)
#include "tst_app_folders_macos.moc"
