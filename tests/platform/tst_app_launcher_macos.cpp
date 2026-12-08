// Tests AppLauncher on macOS: the app next to the host, or the bundle the host
// is in.
#include "platform/base/AppLauncher.h"

#include <QTest>

using namespace mirantepages;

class TestAppLauncherMacos : public QObject {
    Q_OBJECT
private slots:
    void plainFolder()
    {
        QCOMPARE(platform::appExecutable(QStringLiteral("/opt/mirantepages")),
                 QStringLiteral("/opt/mirantepages/mirantepages"));
        QVERIFY(platform::executableSuffix().isEmpty());
    }

    void bundleFolder()
    {
        const QString hostDir = QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS");
        QCOMPARE(platform::appExecutable(hostDir), QStringLiteral("/Applications/Mirante Pages.app"));
        // A trailing slash makes no difference.
        QCOMPARE(platform::appExecutable(hostDir + QLatin1Char('/')), QStringLiteral("/Applications/Mirante Pages.app"));
    }
};

QTEST_GUILESS_MAIN(TestAppLauncherMacos)
#include "tst_app_launcher_macos.moc"
