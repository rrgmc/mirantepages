// Tests AppLauncher on Linux: the app is next to the host, also in a folder
// named like a macOS bundle.
#include "platform/base/AppLauncher.h"

#include <QTest>

using namespace mirantepages;

class TestAppLauncherLinux : public QObject {
    Q_OBJECT
private slots:
    void plainFolder()
    {
        QCOMPARE(platform::appExecutable(QStringLiteral("/opt/mirantepages")),
                 QStringLiteral("/opt/mirantepages/mirantepages"));
        QCOMPARE(platform::appExecutable(QStringLiteral("/home/me/build/src")),
                 QStringLiteral("/home/me/build/src/mirantepages"));
        QVERIFY(platform::executableSuffix().isEmpty());
    }

    void bundleFolder()
    {
        const QString hostDir = QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS");
        QCOMPARE(platform::appExecutable(hostDir), hostDir + QStringLiteral("/mirantepages"));
    }
};

QTEST_GUILESS_MAIN(TestAppLauncherLinux)
#include "tst_app_launcher_linux.moc"
