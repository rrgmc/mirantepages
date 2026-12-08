// Tests what the native messaging host starts for startApp: the app next to
// it, or on macOS the bundle it is in; that a missing app is not started; and
// on Windows, that the app keeps none of the host's handles.
#include "platform/base/AppLauncher.h"

#include <QTemporaryDir>
#include <QTest>

#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QFile>
#include <QThread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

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

#ifdef Q_OS_WIN
    // Chrome gives the host inheritable pipes as its standard handles. The app
    // the host starts must not keep a copy, or Chrome would not see the host
    // exit. The app here is a copy of this test, which runs this function
    // again, where it only waits so that it outlives the check.
    void appKeepsNoHandleOfTheHost()
    {
        const QByteArray childVariable = QByteArrayLiteral("MP_TEST_STARTED_AS_APP");
        if (qEnvironmentVariableIsSet(childVariable.constData())) {
            QThread::sleep(std::chrono::seconds(3));
            return;
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), dir.filePath(QStringLiteral("mirantepages.exe"))));

        SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE readEnd = nullptr;
        HANDLE writeEnd = nullptr;
        QVERIFY(CreatePipe(&readEnd, &writeEnd, &inheritable, 0));
        const HANDLE oldOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        SetStdHandle(STD_OUTPUT_HANDLE, writeEnd);
        qputenv(childVariable.constData(), "1");
        const bool started = platform::launchApp(dir.path());
        qunsetenv(childVariable.constData());
        SetStdHandle(STD_OUTPUT_HANDLE, oldOutput);
        CloseHandle(writeEnd);
        QVERIFY(started);

        // This was the only write end, unless the app holds a copy of it.
        DWORD available = 0;
        const bool open = PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr);
        const DWORD error = GetLastError();
        CloseHandle(readEnd);
        QVERIFY2(!open, "The app keeps the host's standard output open");
        QCOMPARE(error, DWORD(ERROR_BROKEN_PIPE));

        // The copy can be removed once it has ended.
        QTRY_VERIFY_WITH_TIMEOUT(dir.remove(), 30000);
    }
#endif
};

QTEST_GUILESS_MAIN(TestAppLauncher)
#include "tst_app_launcher.moc"
