// Tests pack(): packing twice gives the same bytes, entries are sorted,
// deflated and dated 1980-01-01 00:00, the result reads back with the
// folder's files, and a folder that breaks a rule is not packed and leaves
// the target untouched.
#include "plugins/PluginArchive.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginPacker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using namespace mirantepages;

namespace {

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

QString helloDir() { return QStringLiteral(MP_TEST_DATA_DIR "/plugins/hello"); }

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

struct CentralEntry {
    QByteArray name;
    quint16 method;
    quint16 time;
    quint16 date;
};

// The entries of the central directory, in order.
QList<CentralEntry> centralEntries(const QByteArray &bytes)
{
    QList<CentralEntry> entries;
    const QByteArray signature("PK\x01\x02", 4);
    for (qsizetype at = bytes.indexOf(signature); at >= 0; at = bytes.indexOf(signature, at + 1)) {
        const char *header = bytes.constData() + at;
        const auto length = qFromLittleEndian<quint16>(header + 28);
        entries.append({bytes.mid(at + 46, length), qFromLittleEndian<quint16>(header + 10),
                        qFromLittleEndian<quint16>(header + 12), qFromLittleEndian<quint16>(header + 14)});
    }
    return entries;
}

} // namespace

class TestPluginPacker : public QObject {
    Q_OBJECT

private slots:
    void sameBytesTwice()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = dir.filePath(QStringLiteral("first.mpplugin"));
        const QString second = dir.filePath(QStringLiteral("second.mpplugin"));
        QCOMPARE(plugins::pack(helloDir(), first, appVersion()), QString());
        // A second apart at least in DOS time, which counts two seconds.
        QTest::qWait(2100);
        QCOMPARE(plugins::pack(helloDir(), second, appVersion()), QString());
        const QByteArray bytes = readAll(first);
        QVERIFY(!bytes.isEmpty());
        QCOMPARE(readAll(second), bytes);
    }

    void entriesSortedDeflatedAndDated()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("hello.mpplugin"));
        QCOMPARE(plugins::pack(helloDir(), target, appVersion()), QString());

        const QList<CentralEntry> entries = centralEntries(readAll(target));
        QStringList names;
        for (const CentralEntry &entry : entries) {
            names.append(QString::fromUtf8(entry.name));
            QCOMPARE(entry.method, quint16(8));
            // 1980-01-01: year 0 from 1980, month 1, day 1. 00:00:00.
            QCOMPARE(entry.date, quint16((0 << 9) | (1 << 5) | 1));
            QCOMPARE(entry.time, quint16(0));
        }
        QStringList sorted = names;
        sorted.sort();
        QCOMPARE(names, sorted);
        QVERIFY(names.contains(QStringLiteral("manifest.json")));
        // No folder entries, and no hidden names.
        for (const QString &name : names) {
            QVERIFY(!name.endsWith(u'/'));
            QVERIFY(!name.startsWith(u'.'));
        }
    }

    void readsBackWithTheFolderFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/manifest.json")),
                          R"({"manifestVersion": 1, "id": "packed", "name": "Packed", "version": "1.0.0", "entry": "index.html"})"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/index.html")), "<p>Packed</p>"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/js/app.js")), "console.log(1);"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/empty.txt")), QByteArray()));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/.hidden/x")), "x"));
        const QString target = dir.filePath(QStringLiteral("packed.mpplugin"));
        QCOMPARE(plugins::pack(dir.filePath(QStringLiteral("src")), target, appVersion()), QString());

        const PluginSnapshotPtr packed = plugins::readArchive(readAll(target), target, appVersion());
        QVERIFY2(packed->error.isEmpty(), qPrintable(packed->error));
        const PluginSnapshotPtr folder = plugins::readFolder(dir.filePath(QStringLiteral("src")), appVersion());
        QVERIFY(packed->files == folder->files);
        QCOMPARE(packed->files.size(), size_t(4));
        QCOMPARE(packed->files.at(QStringLiteral("js/app.js")), QByteArray("console.log(1);"));
    }

    void refusedFolderLeavesTargetUntouched()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/manifest.json")),
                          R"({"manifestVersion": 2, "id": "packed", "name": "Packed", "version": "1.0.0", "entry": "index.html"})"));
        QVERIFY(writeFile(dir.filePath(QStringLiteral("src/index.html")), "<p>"));

        const QString existing = dir.filePath(QStringLiteral("existing.mpplugin"));
        QVERIFY(writeFile(existing, "old"));
        const QString error = plugins::pack(dir.filePath(QStringLiteral("src")), existing, appVersion());
        QVERIFY(error.contains(QLatin1String("made for a newer Mirante Pages")));
        QCOMPARE(readAll(existing), QByteArray("old"));

        const QString missing = dir.filePath(QStringLiteral("missing.mpplugin"));
        QVERIFY(!plugins::pack(dir.filePath(QStringLiteral("src")), missing, appVersion()).isEmpty());
        QVERIFY(!QFileInfo::exists(missing));
    }

    void unwritableTarget()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("no/such/folder/hello.mpplugin"));
        QVERIFY(!plugins::pack(helloDir(), target, appVersion()).isEmpty());
        QVERIFY(!QFileInfo::exists(target));
    }
};

QTEST_GUILESS_MAIN(TestPluginPacker)
#include "tst_plugin_packer.moc"
