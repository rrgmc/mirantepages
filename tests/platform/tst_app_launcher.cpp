// Tests what the native messaging host starts for startApp on every system:
// a folder that only looks like a bundle is a plain folder, and a missing app
// is not started. Each system's own paths are in tst_app_launcher_<system>.cpp.
#include "platform/base/AppLauncher.h"

#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestAppLauncher : public QObject {
    Q_OBJECT
private slots:
    void notQuiteABundle()
    {
        const QString app = QStringLiteral("mirantepages") + platform::executableSuffix();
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
