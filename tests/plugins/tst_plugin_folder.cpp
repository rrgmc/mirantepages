// Tests readFolder(): it reads a debugging folder as readArchive() reads an
// archive, skips names that start with ".", refuses symbolic links, checks
// the limits from the files' sizes, and gives the same files as the folder's
// packed archive.
#include "plugins/PluginArchive.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginPacker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

namespace {

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

QString helloDir() { return QStringLiteral(MP_TEST_DATA_DIR "/plugins/hello"); }

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

const QByteArray kManifest = R"({"manifestVersion": 1, "id": "minimal", "name": "Minimal", "version": "1.0.0", "entry": "index.html"})";

// A plugin folder with a manifest and an index.html in dir.
bool writePlugin(const QString &dir)
{
    return writeFile(dir + QStringLiteral("/manifest.json"), kManifest)
           && writeFile(dir + QStringLiteral("/index.html"), "<p>Minimal</p>");
}

void verifyRefused(const PluginSnapshotPtr &snapshot, const QString &part = {})
{
    QVERIFY(snapshot);
    QVERIFY2(!snapshot->error.isEmpty(), "the folder was not refused");
    QVERIFY2(snapshot->error.contains(part), qPrintable(snapshot->error));
    QVERIFY(snapshot->files.empty());
}

} // namespace

class TestPluginFolder : public QObject {
    Q_OBJECT

private slots:
    void readsHello()
    {
        const PluginSnapshotPtr snapshot = plugins::readFolder(helloDir(), appVersion());
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->source, PluginSnapshot::Source::Debugging);
        QCOMPARE(snapshot->path, helloDir());
        QVERIFY(snapshot->bytes.isEmpty());
        QCOMPARE(snapshot->manifest.id, QStringLiteral("hello"));
        QCOMPARE(snapshot->manifest.name, QStringLiteral("Hello"));
        QCOMPARE(snapshot->manifest.version.toString(), QStringLiteral("1.0.0"));
        QCOMPARE(snapshot->manifest.updateUrl, QUrl(QStringLiteral("https://example.com/hello/")));
        for (const char *name : {"manifest.json", "index.html", "app.js", "icon.svg"})
            QVERIFY2(snapshot->files.count(QString::fromLatin1(name)) == 1, name);

        QFile icon(helloDir() + QStringLiteral("/icon.svg"));
        QVERIFY(icon.open(QIODevice::ReadOnly));
        QCOMPARE(snapshot->iconData, icon.readAll());
    }

    void readsMinimal()
    {
        const PluginSnapshotPtr snapshot =
            plugins::readFolder(QStringLiteral(MP_TEST_DATA_DIR "/plugins/minimal"), appVersion());
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->files.size(), size_t(2));
        QVERIFY(snapshot->iconData.isEmpty());
    }

    void subfoldersUseSlashes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("js/lib/a.js")), "a"));
        QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("empty")));

        const PluginSnapshotPtr snapshot = plugins::readFolder(dir.path(), appVersion());
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->files.at(QStringLiteral("js/lib/a.js")), QByteArray("a"));
        // Folders are not files.
        QCOMPARE(snapshot->files.size(), size_t(3));
    }

    void hiddenNamesSkipped()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        QVERIFY(writeFile(dir.filePath(QStringLiteral(".DS_Store")), "x"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral(".git/config")), "x"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("sub/.hidden")), "x"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("sub/shown.txt")), "x"));

        const PluginSnapshotPtr snapshot = plugins::readFolder(dir.path(), appVersion());
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->files.size(), size_t(3));
        QCOMPARE(snapshot->files.count(QStringLiteral("sub/shown.txt")), size_t(1));
    }

    void linkRefused_data()
    {
        QTest::addColumn<bool>("toFolder");
        QTest::newRow("to a file") << false;
        QTest::newRow("to a folder") << true;
    }

    void linkRefused()
    {
        QFETCH(bool, toFolder);
        QTemporaryDir dir;
        QTemporaryDir outside;
        QVERIFY(dir.isValid());
        QVERIFY(outside.isValid());
        QVERIFY(writePlugin(dir.path()));
        QVERIFY(writeFile(outside.filePath(QStringLiteral("secret.txt")), "secret"));

        const QString target = toFolder ? outside.path() : outside.filePath(QStringLiteral("secret.txt"));
        // QFile::link() makes a shortcut on Windows, whose name must end in
        // ".lnk".
        if (!QFile::link(target, dir.filePath(QStringLiteral("link.lnk"))))
            QSKIP("Links cannot be made here.");
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("link.lnk"));
    }

    void missingFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        verifyRefused(plugins::readFolder(dir.filePath(QStringLiteral("missing")), appVersion()));
    }

    void filesInsideOneFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.filePath(QStringLiteral("minimal"))));
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("inside a folder"));
    }

    void noManifest()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("index.html")), "<p>"));
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("manifest.json"));
    }

    void reservedFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("_mirante/api.js")), "x"));
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("_mirante"));
    }

    // Checked from the size, before reading: the file is sparse.
    void fileTooLarge()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        QFile large(dir.filePath(QStringLiteral("large.bin")));
        QVERIFY(large.open(QIODevice::WriteOnly));
        QVERIFY(large.resize(plugins::kMaxEntryBytes + 1));
        large.close();
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("large.bin"));
    }

    void totalTooLarge()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        for (int i = 0; i < 6; ++i) {
            QFile part(dir.filePath(QStringLiteral("part%1.bin").arg(i)));
            QVERIFY(part.open(QIODevice::WriteOnly));
            QVERIFY(part.resize(18 * 1024 * 1024));
        }
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("100 MB"));
    }

    void tooManyEntries()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writePlugin(dir.path()));
        for (int i = 0; i < plugins::kMaxEntries - 1; ++i)
            QVERIFY(writeFile(dir.filePath(QStringLiteral("f%1").arg(i)), "x"));
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("2,000"));
    }

    void bigIconRefused()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("manifest.json")),
                          R"({"manifestVersion": 1, "id": "minimal", "name": "Minimal", "version": "1.0.0",
                              "entry": "index.html", "icon": "icon.png"})"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("index.html")), "<p>"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("icon.png")), QByteArray(plugins::kMaxIconBytes + 1, 'i')));
        verifyRefused(plugins::readFolder(dir.path(), appVersion()), QStringLiteral("256 KB"));
    }

    void sameFilesAsPacked()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("hello.mpplugin"));
        const QString error = plugins::pack(helloDir(), target, appVersion());
        QVERIFY2(error.isEmpty(), qPrintable(error));

        QFile file(target);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const PluginSnapshotPtr packed = plugins::readArchive(file.readAll(), target, appVersion());
        const PluginSnapshotPtr folder = plugins::readFolder(helloDir(), appVersion());
        QVERIFY2(packed->error.isEmpty(), qPrintable(packed->error));
        QVERIFY(packed->files == folder->files);
        QCOMPARE(packed->iconData, folder->iconData);
        QCOMPARE(packed->manifest.raw, folder->manifest.raw);
    }
};

QTEST_GUILESS_MAIN(TestPluginFolder)
#include "tst_plugin_folder.moc"
