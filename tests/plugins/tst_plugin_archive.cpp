// Tests readArchive(): a good archive reads, and each archive rule broken in
// an archive of its own is refused: the file's size, the entry count, an
// entry's and all entries' unpacked sizes, the method, encryption, bad
// names, duplicates, symbolic links, _mirante/, files inside one folder, and
// a declared size that lies. The archives are built here with miniz's writer
// and patched where the writer refuses to write the broken form.
#include "plugins/Miniz.h"
#include "plugins/PluginArchive.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QTest>
#include <QtEndian>

#include <utility>

using namespace mirantepages;

namespace {

struct Entry {
    Entry(QByteArray entryName, QByteArray entryData, mz_uint compression = 6)
        : name(std::move(entryName)), data(std::move(entryData)), level(compression)
    {
    }
    QByteArray name;
    QByteArray data;
    mz_uint level;   // 0 stores it
};

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

QByteArray manifest(const QJsonObject &extra = {})
{
    QJsonObject object{
        {QStringLiteral("manifestVersion"), 1},
        {QStringLiteral("id"), QStringLiteral("notes-board")},
        {QStringLiteral("name"), QStringLiteral("Notes board")},
        {QStringLiteral("version"), QStringLiteral("1.2.0")},
        {QStringLiteral("entry"), QStringLiteral("index.html")},
    };
    for (auto it = extra.begin(); it != extra.end(); ++it)
        object.insert(it.key(), it.value());
    return QJsonDocument(object).toJson();
}

QList<Entry> goodEntries()
{
    return {{"manifest.json", manifest()}, {"index.html", "<!DOCTYPE html><p>Notes board</p>"}};
}

QByteArray zip(const QList<Entry> &entries)
{
    mz_zip_archive archive{};
    if (!mz_zip_writer_init_heap(&archive, 0, 0))
        qFatal("cannot start a zip");
    for (const Entry &entry : entries) {
        if (!mz_zip_writer_add_mem(&archive, entry.name.constData(), entry.data.constData(),
                                   static_cast<size_t>(entry.data.size()), entry.level))
            qFatal("cannot add %s", entry.name.constData());
    }
    void *buffer = nullptr;
    size_t size = 0;
    if (!mz_zip_writer_finalize_heap_archive(&archive, &buffer, &size))
        qFatal("cannot finish a zip");
    QByteArray bytes(static_cast<const char *>(buffer), static_cast<qsizetype>(size));
    mz_free(buffer);
    mz_zip_writer_end(&archive);
    return bytes;
}

QByteArray zipWith(const QList<Entry> &more)
{
    return zip(goodEntries() + more);
}

// The offset of name's header in the central directory.
qsizetype centralHeader(const QByteArray &bytes, const QByteArray &name)
{
    const QByteArray signature("PK\x01\x02", 4);
    for (qsizetype at = bytes.indexOf(signature); at >= 0; at = bytes.indexOf(signature, at + 1)) {
        const auto length = qFromLittleEndian<quint16>(bytes.constData() + at + 28);
        if (bytes.mid(at + 46, length) == name)
            return at;
    }
    qFatal("no central header for %s", name.constData());
    // MSVC does not know that qFatal() never returns.
    Q_UNREACHABLE_RETURN(-1);
}

void put16(QByteArray &bytes, qsizetype at, quint16 value) { qToLittleEndian(value, bytes.data() + at); }
void put32(QByteArray &bytes, qsizetype at, quint32 value) { qToLittleEndian(value, bytes.data() + at); }

PluginSnapshotPtr read(const QByteArray &bytes)
{
    return plugins::readArchive(bytes, QStringLiteral("/plugins/test.mpplugin"), appVersion());
}

void verifyRefused(const PluginSnapshotPtr &snapshot, const QString &part = {})
{
    QVERIFY(snapshot);
    QVERIFY2(!snapshot->error.isEmpty(), "the archive was not refused");
    QVERIFY2(snapshot->error.contains(part), qPrintable(snapshot->error));
    QVERIFY(snapshot->files.empty());
}

} // namespace

class TestPluginArchive : public QObject {
    Q_OBJECT

private slots:
    void goodArchive()
    {
        const QByteArray bytes = zip({{"manifest.json", manifest({{QStringLiteral("icon"), QStringLiteral("icon.svg")}})},
                                      {"index.html", "<!DOCTYPE html>"},
                                      {"icon.svg", "<svg/>"},
                                      {"js/app.js", "console.log(1);", 0},
                                      {"empty.txt", ""}});
        const PluginSnapshotPtr snapshot = read(bytes);
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->source, PluginSnapshot::Source::Installed);
        QCOMPARE(snapshot->path, QStringLiteral("/plugins/test.mpplugin"));
        QCOMPARE(snapshot->bytes, bytes);
        QCOMPARE(snapshot->manifest.id, QStringLiteral("notes-board"));
        QCOMPARE(snapshot->files.size(), size_t(5));
        QCOMPARE(snapshot->files.at(QStringLiteral("index.html")), QByteArray("<!DOCTYPE html>"));
        QCOMPARE(snapshot->files.at(QStringLiteral("js/app.js")), QByteArray("console.log(1);"));
        QCOMPARE(snapshot->files.at(QStringLiteral("empty.txt")), QByteArray());
        QCOMPARE(snapshot->iconData, QByteArray("<svg/>"));
    }

    void notAZip()
    {
        verifyRefused(read(QByteArray("this is not a zip file")));
        verifyRefused(read(QByteArray()));
    }

    void fileTooLarge()
    {
        verifyRefused(read(QByteArray(plugins::kMaxArchiveBytes + 1, 'x')), QStringLiteral("20 MB"));
    }

    void tooManyEntries()
    {
        QList<Entry> more;
        for (int i = 0; i < plugins::kMaxEntries - 1; ++i)
            more.append(Entry{QByteArray("f") + QByteArray::number(i), "x", 0});
        verifyRefused(read(zipWith(more)), QStringLiteral("2,000"));

        // Exactly 2,000 entries, counting folders, read.
        more.removeLast();
        more.removeLast();
        more.append(Entry{"folder/", ""});
        const PluginSnapshotPtr snapshot = read(zipWith(more));
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
    }

    void entryTooLarge()
    {
        const QByteArray large(plugins::kMaxEntryBytes + 1, '\0');
        verifyRefused(read(zipWith({{"large.bin", large, 1}})), QStringLiteral("large.bin"));
    }

    void totalTooLarge()
    {
        // Six entries of 18 MB: each within its limit, 108 MB in all.
        const QByteArray part(18 * 1024 * 1024, '\0');
        QList<Entry> more;
        for (int i = 0; i < 6; ++i)
            more.append(Entry{QByteArray("part") + QByteArray::number(i), part, 1});
        verifyRefused(read(zipWith(more)), QStringLiteral("100 MB"));
    }

    void unsupportedMethod()
    {
        QByteArray bytes = zip(goodEntries());
        put16(bytes, centralHeader(bytes, "index.html") + 10, 12);   // bzip2
        verifyRefused(read(bytes), QStringLiteral("index.html"));
    }

    void encrypted()
    {
        QByteArray bytes = zip(goodEntries());
        const qsizetype at = centralHeader(bytes, "index.html");
        put16(bytes, at + 8, qFromLittleEndian<quint16>(bytes.constData() + at + 8) | 1);
        verifyRefused(read(bytes), QStringLiteral("encrypted"));
    }

    void badName_data()
    {
        QTest::addColumn<QByteArray>("name");
        QTest::newRow("..") << QByteArray("../index2.html");
        QTest::newRow(".. inside") << QByteArray("a/../b.html");
        QTest::newRow(".") << QByteArray("./a.html");
        QTest::newRow(". inside") << QByteArray("a/./b.html");
        QTest::newRow("empty segment") << QByteArray("a//b.html");
        QTest::newRow("backslash") << QByteArray("a\\b.html");
        QTest::newRow("colon") << QByteArray("c:b.html");
        QTest::newRow("NUL") << QByteArray("a\0b.html", 8);
        QTest::newRow("control") << QByteArray("a\x1f" "b.html");
        QTest::newRow("DEL") << QByteArray("a\x7f" "b.html");
        QTest::newRow("absolute") << QByteArray("/abs.html");
        QTest::newRow("not UTF-8") << QByteArray("a\xff\xfe.html");
        QTest::newRow("513 bytes") << QByteArray(513, 'n');
    }

    // Written under a name of the same length, then renamed in place, since
    // the writer refuses some of these names.
    void badName()
    {
        QFETCH(QByteArray, name);
        const QByteArray placeholder(name.size(), 'q');
        QByteArray bytes = zipWith({{placeholder, "x", 0}});
        bytes.replace(placeholder, name);
        verifyRefused(read(bytes));
    }

    void longestName()
    {
        const PluginSnapshotPtr snapshot = read(zipWith({{QByteArray(512, 'n'), "x", 0}}));
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->files.count(QString(512, u'n')), size_t(1));
    }

    void duplicateNames()
    {
        verifyRefused(read(zipWith({{"a.txt", "1"}, {"a.txt", "2"}})), QStringLiteral("a.txt"));
        // A file and a folder of one name, once the folder's "/" is removed.
        verifyRefused(read(zipWith({{"a", "1"}, {"a/", ""}})));
    }

    void symbolicLink()
    {
        QByteArray bytes = zipWith({{"link.txt", "index.html", 0}});
        const qsizetype at = centralHeader(bytes, "link.txt");
        put16(bytes, at + 4, (3 << 8) | 20);        // made on Unix
        put32(bytes, at + 38, 0120777u << 16);     // a symbolic link
        verifyRefused(read(bytes), QStringLiteral("link.txt"));
    }

    void unixFileAllowed()
    {
        QByteArray bytes = zip(goodEntries());
        const qsizetype at = centralHeader(bytes, "index.html");
        put16(bytes, at + 4, (3 << 8) | 20);
        put32(bytes, at + 38, 0100644u << 16);   // a regular file
        const PluginSnapshotPtr snapshot = read(bytes);
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
    }

    void reservedFolder()
    {
        verifyRefused(read(zipWith({{"_mirante/api.js", "x"}})), QStringLiteral("_mirante"));
        verifyRefused(read(zipWith({{"_mirante/", ""}})), QStringLiteral("_mirante"));
    }

    void filesInsideOneFolder()
    {
        const QByteArray bytes = zip({{"notes-board/", ""},
                                      {"notes-board/manifest.json", manifest()},
                                      {"notes-board/index.html", "<p>"}});
        verifyRefused(read(bytes), QStringLiteral("inside a folder"));
    }

    void noManifest()
    {
        verifyRefused(read(zip({{"index.html", "<p>"}})), QStringLiteral("manifest.json"));
    }

    void badManifest()
    {
        const QByteArray bytes = zip({{"manifest.json", manifest({{QStringLiteral("manifestVersion"), 2}})},
                                      {"index.html", "<p>"}});
        verifyRefused(read(bytes), QStringLiteral("made for a newer Mirante Pages"));
    }

    void declaredSizeLies_data()
    {
        QTest::addColumn<int>("level");
        QTest::addColumn<int>("difference");
        QTest::newRow("deflated, larger") << 6 << 1;
        QTest::newRow("deflated, smaller") << 6 << -1;
        QTest::newRow("stored, larger") << 0 << 1;
        QTest::newRow("stored, smaller") << 0 << -1;
    }

    void declaredSizeLies()
    {
        QFETCH(int, level);
        QFETCH(int, difference);
        const QByteArray content(1000, 'c');
        QByteArray bytes = zipWith({{"data.txt", content, static_cast<mz_uint>(level)}});
        const qsizetype at = centralHeader(bytes, "data.txt");
        put32(bytes, at + 24, static_cast<quint32>(content.size() + difference));
        verifyRefused(read(bytes));
    }

    void foldersSkipped()
    {
        const PluginSnapshotPtr snapshot = read(zipWith({{"assets/", ""}, {"assets/a.txt", "a"}}));
        QVERIFY2(snapshot->error.isEmpty(), qPrintable(snapshot->error));
        QCOMPARE(snapshot->files.count(QStringLiteral("assets/")), size_t(0));
        QCOMPARE(snapshot->files.count(QStringLiteral("assets")), size_t(0));
        QCOMPARE(snapshot->files.at(QStringLiteral("assets/a.txt")), QByteArray("a"));
    }

    void iconLimit()
    {
        const auto archive = [](qsizetype size) {
            return zip({{"manifest.json", manifest({{QStringLiteral("icon"), QStringLiteral("icon.png")}})},
                        {"index.html", "<p>"},
                        {"icon.png", QByteArray(size, 'i')}});
        };
        const PluginSnapshotPtr atLimit = read(archive(plugins::kMaxIconBytes));
        QVERIFY2(atLimit->error.isEmpty(), qPrintable(atLimit->error));
        QCOMPARE(atLimit->iconData.size(), plugins::kMaxIconBytes);
        verifyRefused(read(archive(plugins::kMaxIconBytes + 1)), QStringLiteral("256 KB"));
    }
};

QTEST_GUILESS_MAIN(TestPluginArchive)
#include "tst_plugin_archive.moc"
