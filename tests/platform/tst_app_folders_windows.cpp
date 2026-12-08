// Tests AppFolders on Windows, where the app's folder may come with
// backslashes.
#include "platform/base/AppFolders.h"

#include <QTest>

using namespace mirantepages;

class TestAppFoldersWindows : public QObject {
    Q_OBJECT
private slots:
    void backslashes()
    {
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("C:\\Program Files\\Mirante Pages\\bin")),
                 QStringLiteral("C:/Program Files/Mirante Pages/extension"));
    }
};

QTEST_MAIN(TestAppFoldersWindows)
#include "tst_app_folders_windows.moc"
