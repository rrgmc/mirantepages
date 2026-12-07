// Tests what the native messaging host starts for startApp: the app next to
// it, or on macOS the bundle it is in; and that a missing app is not started.
#include "platform/base/AppLauncher.h"

#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestAppLauncher : public QObject {
    Q_OBJECT
private slots:
    void plainFolder()
    {
#if defined(Q_OS_WIN)
        QCOMPARE(platform::appExecutable(QStringLiteral("C:/Program Files/Mirante Pages")),
                 QStringLiteral("C:/Program Files/Mirante Pages/mirantepages.exe"));
#else
        QCOMPARE(platform::appExecutable(QStringLiteral("/opt/mirantepages")),
                 QStringLiteral("/opt/mirantepages/mirantepages"));
        QCOMPARE(platform::appExecutable(QStringLiteral("/home/me/build/src")),
                 QStringLiteral("/home/me/build/src/mirantepages"));
#endif
    }

    void bundleFolder()
    {
        const QString hostDir = QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS");
#if defined(Q_OS_MACOS)
        QCOMPARE(platform::appExecutable(hostDir), QStringLiteral("/Applications/Mirante Pages.app"));
        // A trailing slash makes no difference.
        QCOMPARE(platform::appExecutable(hostDir + QLatin1Char('/')),
                 QStringLiteral("/Applications/Mirante Pages.app"));
#elif defined(Q_OS_WIN)
        QCOMPARE(platform::appExecutable(hostDir), hostDir + QStringLiteral("/mirantepages.exe"));
#else
        QCOMPARE(platform::appExecutable(hostDir), hostDir + QStringLiteral("/mirantepages"));
#endif
    }

    void notQuiteABundle()
    {
#ifdef Q_OS_WIN
        const QString app = QStringLiteral("mirantepages.exe");
#else
        const QString app = QStringLiteral("mirantepages");
#endif
        // Contents/MacOS outside a bundle, and a bundle's other folder.
        QCOMPARE(platform::appExecutable(QStringLiteral("/tmp/Contents/MacOS")),
                 QStringLiteral("/tmp/Contents/MacOS/") + app);
        QCOMPARE(platform::appExecutable(QStringLiteral("/tmp/A.app/Contents/Resources")),
                 QStringLiteral("/tmp/A.app/Contents/Resources/") + app);
    }

    void missingAppIsNotStarted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(!platform::launchApp(dir.path()));
        QVERIFY(!platform::launchApp(dir.filePath(QStringLiteral("Missing.app/Contents/MacOS"))));
    }
};

QTEST_GUILESS_MAIN(TestAppLauncher)
#include "tst_app_launcher.moc"
