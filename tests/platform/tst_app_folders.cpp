// Tests AppFolders: the packaged extension folder in a macOS bundle, in a
// plain folder and in the Windows and Linux layouts; the order in which
// extensionFolder() picks a folder, with temporary folders that hold a
// manifest.json or not; and the temporary places of macOS.
#include "platform/base/AppFolders.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

namespace {

bool makeManifest(const QString &folder)
{
    if (!QDir().mkpath(folder))
        return false;
    QFile file(folder + QStringLiteral("/manifest.json"));
    return file.open(QIODevice::WriteOnly) && file.write("{}") == 2;
}

} // namespace

class TestAppFolders : public QObject {
    Q_OBJECT

private slots:
    void bundle()
    {
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS")),
                 QStringLiteral("/Applications/Mirante Pages.app/Contents/Resources/extension"));
        // A trailing separator is cleaned away first.
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("/Users/me/Mirante Pages.app/Contents/MacOS/")),
                 QStringLiteral("/Users/me/Mirante Pages.app/Contents/Resources/extension"));
    }

    void plainFolder()
    {
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("/home/me/build/dev/src")),
                 QStringLiteral("/home/me/build/dev/extension"));
        // A folder named MacOS outside a bundle is a plain folder.
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("/tmp/Contents/MacOS")),
                 QStringLiteral("/tmp/Contents/extension"));
    }

    void windowsAndLinux()
    {
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("C:/Program Files/Mirante Pages/bin")),
                 QStringLiteral("C:/Program Files/Mirante Pages/extension"));
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("/opt/mirantepages/bin")),
                 QStringLiteral("/opt/mirantepages/extension"));
#ifdef Q_OS_WIN
        QCOMPARE(platform::packagedExtensionFolder(QStringLiteral("C:\\Program Files\\Mirante Pages\\bin")),
                 QStringLiteral("C:/Program Files/Mirante Pages/extension"));
#endif
    }

    void packagedFolderComesFirst()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString appDir = dir.filePath(QStringLiteral("bin"));
        QVERIFY(QDir().mkpath(appDir));
        const QString packaged = QDir::cleanPath(dir.filePath(QStringLiteral("extension")));
        QVERIFY(makeManifest(packaged));
        QCOMPARE(platform::extensionFolder(appDir), packaged);

        // The same in a bundle.
        const QString bundleApp = dir.filePath(QStringLiteral("Mirante Pages.app/Contents/MacOS"));
        QVERIFY(QDir().mkpath(bundleApp));
        const QString bundled =
            QDir::cleanPath(dir.filePath(QStringLiteral("Mirante Pages.app/Contents/Resources/extension")));
        QVERIFY(makeManifest(bundled));
        QCOMPARE(platform::extensionFolder(bundleApp), bundled);
    }

    // Without a manifest.json in the packaged folder, the source tree's
    // extension/dist is used when the build knows it and it holds one; else
    // the packaged folder, which the dialog reports as missing. Which of the
    // two depends on the build, so the test accepts either, but checks each.
    void fallback()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString appDir = dir.filePath(QStringLiteral("bin"));
        QVERIFY(QDir().mkpath(appDir));
        const QString packaged = QDir::cleanPath(dir.filePath(QStringLiteral("extension")));

        // No packaged folder at all.
        QString found = platform::extensionFolder(appDir);
        if (found != packaged) {
            QVERIFY(found.endsWith(QStringLiteral("/extension/dist")));
            QVERIFY(QFileInfo(found + QStringLiteral("/manifest.json")).isFile());
        }

        // A packaged folder without a manifest.json gives the same answer.
        QVERIFY(QDir().mkpath(packaged));
        QCOMPARE(platform::extensionFolder(appDir), found);

        // A manifest.json makes it the packaged folder.
        QVERIFY(makeManifest(packaged));
        QCOMPARE(platform::extensionFolder(appDir), packaged);
    }

    void temporaryPlaces()
    {
#ifdef Q_OS_MACOS
        const bool expected = true;
#else
        const bool expected = false;
#endif
        QCOMPARE(platform::runsFromTemporaryPlace(QStringLiteral("/Volumes/Mirante Pages/Mirante Pages.app/Contents/MacOS")),
                 expected);
        QCOMPARE(platform::runsFromTemporaryPlace(QStringLiteral(
                     "/private/var/folders/xy/abc/T/AppTranslocation/1234-5678/d/Mirante Pages.app/Contents/MacOS")),
                 expected);

        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("/Applications/Mirante Pages.app/Contents/MacOS")));
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("/Users/me/Applications/Mirante Pages.app/Contents/MacOS")));
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("/opt/mirantepages/bin")));
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("C:/Program Files/Mirante Pages/bin")));
        // A folder whose name only starts like the volumes folder.
        QVERIFY(!platform::runsFromTemporaryPlace(QStringLiteral("/VolumesOther/Mirante Pages.app/Contents/MacOS")));
    }
};

QTEST_MAIN(TestAppFolders)
#include "tst_app_folders.moc"
