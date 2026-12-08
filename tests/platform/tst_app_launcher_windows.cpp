// Tests AppLauncher on Windows: the app is mirantepages.exe next to the host,
// also in a folder named like a macOS bundle, and the app keeps none of the
// host's handles.
#include "platform/base/AppLauncher.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

using namespace mirantepages;

class TestAppLauncherWindows : public QObject {
    Q_OBJECT
private slots:
    void plainFolder()
    {
        QCOMPARE(platform::appExecutable(QStringLiteral("C:/Program Files/Mirante Pages")),
                 QStringLiteral("C:/Program Files/Mirante Pages/mirantepages.exe"));
        QCOMPARE(platform::executableSuffix(), QStringLiteral(".exe"));
    }

    void bundleFolder()
    {
        const QString hostDir = QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS");
        QCOMPARE(platform::appExecutable(hostDir), hostDir + QStringLiteral("/mirantepages.exe"));
    }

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
};

QTEST_GUILESS_MAIN(TestAppLauncherWindows)
#include "tst_app_launcher_windows.moc"
