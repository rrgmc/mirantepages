// Adapted from mirante-core tests/core/tst_file_writer.cpp.
//
// Tests FileWriter: the delay, replacing and deleting, the order of writes,
// own writes, failed writes that are retried and hold back the writes after
// them, and discarding a write.
#include "core/FileWriter.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

namespace {

QByteArray readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

} // namespace

class TestFileWriter : public QObject
{
    Q_OBJECT

private slots:
    void zeroDelayWritesOnNextTurn();
    void debounceRestartsOnSchedule();
    void flushWritesNow();
    void laterScheduleReplacesPending();
    void writesInOrderLastScheduled();
    void createsSubfolders();
    void deletes();
    void ownWrites();
    void failedWriteIsRetried();
    void failedWriteHoldsBackLaterWrites();
    void failedWriteKeepsItsPlaceWhenScheduledAgain();
    void discardDropsAndForgets();
};

void TestFileWriter::zeroDelayWritesOnNextTurn()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    writer.setDelay(0);
    QSignalSpy written(&writer, &FileWriter::written);

    writer.schedule(QStringLiteral("a.json"), QByteArray("one"));
    QVERIFY(writer.pending());
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("a.json"))));

    QTRY_COMPARE(written.count(), 1);
    QCOMPARE(written.at(0).at(0).toString(), QStringLiteral("a.json"));
    QCOMPARE(readFile(dir.filePath(QStringLiteral("a.json"))), QByteArray("one"));
    QVERIFY(!writer.pending());
}

// The timer restarts with each schedule. Rather than check that nothing was
// written at a given moment, which depends on how busy the machine is, this
// measures when the writes happen: never sooner than the delay after the
// last schedule. Without the restart they would happen 1200 ms after it.
void TestFileWriter::debounceRestartsOnSchedule()
{
    constexpr int delay = 2000;
    constexpr int gap = 800;
    // A coarse QTimer may fire up to 5% early.
    constexpr qint64 earliest = delay * 8 / 10;

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    writer.setDelay(delay);
    QSignalSpy written(&writer, &FileWriter::written);
    QElapsedTimer sinceLast;
    qint64 writtenAfter = -1;
    connect(&writer, &FileWriter::written, this, [&] {
        if (writtenAfter < 0)
            writtenAfter = sinceLast.elapsed();
    });

    writer.schedule(QStringLiteral("a.json"), QByteArray("one"));
    QTest::qWait(gap);
    // The gap is far below the delay, so nothing was written yet.
    QCOMPARE(written.count(), 0);
    writer.schedule(QStringLiteral("b.json"), QByteArray("two"));
    sinceLast.start();

    QTRY_COMPARE_WITH_TIMEOUT(written.count(), 2, 10000);
    QVERIFY2(writtenAfter >= earliest, qPrintable(QString::number(writtenAfter)));
    QCOMPARE(readFile(dir.filePath(QStringLiteral("a.json"))), QByteArray("one"));
    QCOMPARE(readFile(dir.filePath(QStringLiteral("b.json"))), QByteArray("two"));
}

void TestFileWriter::flushWritesNow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);

    writer.schedule(QStringLiteral("a.json"), QByteArray("one"));
    writer.flush();
    QCOMPARE(written.count(), 1);
    QVERIFY(!writer.pending());
    QCOMPARE(readFile(dir.filePath(QStringLiteral("a.json"))), QByteArray("one"));
}

void TestFileWriter::laterScheduleReplacesPending()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);

    writer.schedule(QStringLiteral("a.json"), QByteArray("one"));
    writer.schedule(QStringLiteral("a.json"), QByteArray("two"));
    writer.flush();
    QCOMPARE(written.count(), 1);
    QCOMPARE(readFile(dir.filePath(QStringLiteral("a.json"))), QByteArray("two"));

    // A pending deletion replaced by a write writes.
    writer.schedule(QStringLiteral("a.json"), std::nullopt);
    writer.schedule(QStringLiteral("a.json"), QByteArray("three"));
    writer.flush();
    QCOMPARE(readFile(dir.filePath(QStringLiteral("a.json"))), QByteArray("three"));
}

void TestFileWriter::writesInOrderLastScheduled()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);

    // A re-schedule moves the path to the end of the queue: a move of a tab
    // group writes the new task file before the old one, even when the old
    // one was already pending.
    writer.schedule(QStringLiteral("tasks/from.json"), QByteArray("from 1"));
    writer.schedule(QStringLiteral("groups/g.json"), QByteArray("group"));
    writer.schedule(QStringLiteral("tasks/to.json"), QByteArray("to"));
    writer.schedule(QStringLiteral("tasks/from.json"), QByteArray("from 2"));
    writer.flush();

    QStringList order;
    for (const QList<QVariant> &arguments : std::as_const(written))
        order << arguments.at(0).toString();
    QCOMPARE(order, (QStringList{QStringLiteral("groups/g.json"), QStringLiteral("tasks/to.json"),
                                 QStringLiteral("tasks/from.json")}));
    QCOMPARE(readFile(dir.filePath(QStringLiteral("tasks/from.json"))), QByteArray("from 2"));

    // A deletion follows the same rule.
    written.clear();
    writer.schedule(QStringLiteral("inbox/e.json"), std::nullopt);
    writer.schedule(QStringLiteral("tasks/to.json"), QByteArray("to 2"));
    writer.flush();
    order.clear();
    for (const QList<QVariant> &arguments : std::as_const(written))
        order << arguments.at(0).toString();
    QCOMPARE(order, (QStringList{QStringLiteral("inbox/e.json"), QStringLiteral("tasks/to.json")}));
}

void TestFileWriter::createsSubfolders()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());

    writer.schedule(QStringLiteral("tasks/deep/a.json"), QByteArray("one"));
    writer.flush();
    QCOMPARE(readFile(dir.filePath(QStringLiteral("tasks/deep/a.json"))), QByteArray("one"));
}

void TestFileWriter::deletes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("a.json"));
    QVERIFY(writeFile(path, "someone else's"));
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);
    QSignalSpy failed(&writer, &FileWriter::writeFailed);

    writer.schedule(QStringLiteral("a.json"), std::nullopt);
    writer.flush();
    QVERIFY(!QFile::exists(path));
    QCOMPARE(written.count(), 1);

    // Deleting a file that is already gone succeeds.
    writer.schedule(QStringLiteral("a.json"), std::nullopt);
    writer.flush();
    QCOMPARE(written.count(), 2);
    QCOMPARE(failed.count(), 0);
    QVERIFY(!writer.pending());
}

void TestFileWriter::ownWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    const QString a = QStringLiteral("a.json");

    QVERIFY(!writer.isOwnWrite(a, QByteArray()));
    QVERIFY(!writer.isOwnWrite(a, QByteArray("one")));

    // A pending write is not yet an own write.
    writer.schedule(a, QByteArray("one"));
    QVERIFY(!writer.isOwnWrite(a, QByteArray("one")));
    writer.flush();
    QVERIFY(writer.isOwnWrite(a, QByteArray("one")));
    QVERIFY(!writer.isOwnWrite(a, QByteArray("two")));
    QVERIFY(!writer.isOwnWrite(QStringLiteral("b.json"), QByteArray("one")));

    writer.schedule(a, QByteArray("two"));
    writer.flush();
    QVERIFY(writer.isOwnWrite(a, QByteArray("two")));
    QVERIFY(!writer.isOwnWrite(a, QByteArray("one")));

    // A deleted file matches an empty content.
    writer.schedule(a, std::nullopt);
    writer.flush();
    QVERIFY(writer.isOwnWrite(a, QByteArray()));
    QVERIFY(!writer.isOwnWrite(a, QByteArray("two")));
}

void TestFileWriter::failedWriteIsRetried()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // The parent of the path is a file, so the write fails.
    const QString blocker = dir.filePath(QStringLiteral("tasks"));
    QVERIFY(writeFile(blocker, "not a folder"));
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);
    QSignalSpy failed(&writer, &FileWriter::writeFailed);
    const QString relPath = QStringLiteral("tasks/a.json");

    writer.schedule(relPath, QByteArray("one"));
    writer.flush();
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), relPath);
    QVERIFY(!failed.at(0).at(1).toString().isEmpty());
    QCOMPARE(written.count(), 0);
    QVERIFY(writer.pending());
    QVERIFY(writer.isPending(relPath));
    QVERIFY(!writer.isOwnWrite(relPath, QByteArray("one")));

    // Failing again is not reported again.
    writer.flush();
    QCOMPARE(failed.count(), 1);
    QVERIFY(writer.pending());

    // Once the cause is fixed, the next flush writes it.
    QVERIFY(QFile::remove(blocker));
    writer.flush();
    QCOMPARE(written.count(), 1);
    QCOMPARE(written.at(0).at(0).toString(), relPath);
    QVERIFY(!writer.pending());
    QVERIFY(!writer.isPending(relPath));
    QCOMPARE(readFile(dir.filePath(relPath)), QByteArray("one"));
    QVERIFY(writer.isOwnWrite(relPath, QByteArray("one")));

    // After a success, a new failure is reported again.
    QVERIFY(QDir(dir.path()).rename(QStringLiteral("tasks"), QStringLiteral("old-tasks")));
    QVERIFY(writeFile(blocker, "not a folder"));
    writer.schedule(relPath, QByteArray("two"));
    writer.flush();
    QCOMPARE(failed.count(), 2);
}

// A move of a tab group writes the new task file, then the old one. If the
// new one fails, the old one must not be written without the tab group: a
// failure stops the flush, and the writes after it wait, in order.
void TestFileWriter::failedWriteHoldsBackLaterWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // The new task's path is a folder, so its write fails.
    const QString to = QStringLiteral("tasks/to.json");
    const QString from = QStringLiteral("tasks/from.json");
    const QString entry = QStringLiteral("inbox/entry.json");
    const QString later = QStringLiteral("later.json");
    QVERIFY(QDir(dir.path()).mkpath(to));
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("inbox")));
    QVERIFY(writeFile(dir.filePath(entry), "entry"));
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);
    QSignalSpy failed(&writer, &FileWriter::writeFailed);

    writer.schedule(to, QByteArray("to, with the tab group"));
    writer.schedule(from, QByteArray("from, without it"));
    writer.schedule(entry, std::nullopt);
    writer.flush();
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), to);
    QCOMPARE(written.count(), 0);
    QVERIFY(writer.isPending(to));
    QVERIFY(writer.isPending(from));
    QVERIFY(writer.isPending(entry));
    QVERIFY(!QFile::exists(dir.filePath(from)));
    QVERIFY(QFile::exists(dir.filePath(entry)));

    // A write scheduled later goes after the held-back ones.
    writer.schedule(later, QByteArray("later"));
    writer.flush();
    QCOMPARE(failed.count(), 1);
    QCOMPARE(written.count(), 0);
    QVERIFY(!QFile::exists(dir.filePath(later)));

    // Fixed: everything is written, in the order scheduled.
    QVERIFY(QDir(dir.filePath(to)).removeRecursively());
    writer.flush();
    QStringList order;
    for (const QList<QVariant> &arguments : std::as_const(written))
        order << arguments.at(0).toString();
    QCOMPARE(order, (QStringList{to, from, entry, later}));
    QVERIFY(!writer.pending());
    QCOMPARE(readFile(dir.filePath(to)), QByteArray("to, with the tab group"));
    QCOMPARE(readFile(dir.filePath(from)), QByteArray("from, without it"));
    QVERIFY(!QFile::exists(dir.filePath(entry)));
}

void TestFileWriter::discardDropsAndForgets()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileWriter writer(dir.path());
    writer.setDelay(0);
    QSignalSpy written(&writer, &FileWriter::written);
    QSignalSpy failed(&writer, &FileWriter::writeFailed);
    const QString a = QStringLiteral("a.json");
    const QString b = QStringLiteral("b.json");

    // A pending write is dropped; the others stay.
    writer.schedule(a, QByteArray("one"));
    writer.schedule(b, QByteArray("two"));
    writer.discard(a);
    QVERIFY(!writer.isPending(a));
    QVERIFY(writer.isPending(b));
    QTRY_COMPARE(written.count(), 1);
    QCOMPARE(written.at(0).at(0).toString(), b);
    QVERIFY(!QFile::exists(dir.filePath(a)));

    // What was last written is forgotten.
    QVERIFY(writer.isOwnWrite(b, QByteArray("two")));
    writer.discard(b);
    QVERIFY(!writer.isOwnWrite(b, QByteArray("two")));
    QVERIFY(!writer.pending());

    // A deletion too.
    writer.schedule(b, std::nullopt);
    writer.flush();
    QVERIFY(writer.isOwnWrite(b, QByteArray()));
    writer.discard(b);
    QVERIFY(!writer.isOwnWrite(b, QByteArray()));

    // A discarded write that failed is reported again when it fails again.
    const QString blocked = QStringLiteral("tasks/c.json");
    QVERIFY(QDir(dir.path()).mkpath(blocked));
    writer.schedule(blocked, QByteArray("three"));
    writer.flush();
    QCOMPARE(failed.count(), 1);
    writer.discard(blocked);
    QVERIFY(!writer.pending());
    writer.schedule(blocked, QByteArray("four"));
    writer.flush();
    QCOMPARE(failed.count(), 2);

    // Discarding a path with nothing pending or written is harmless.
    writer.discard(QStringLiteral("none.json"));
    QVERIFY(writer.pending());
}

// The new task file of a move fails, then the task is edited again before the
// retry. The new content stays in front, so the old task file still waits.
void TestFileWriter::failedWriteKeepsItsPlaceWhenScheduledAgain()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString to = QStringLiteral("tasks/to.json");
    const QString from = QStringLiteral("tasks/from.json");
    QVERIFY(QDir(dir.path()).mkpath(to));   // a folder: the write fails
    FileWriter writer(dir.path());
    QSignalSpy written(&writer, &FileWriter::written);

    writer.schedule(to, QByteArray("to, with the tab group"));
    writer.schedule(from, QByteArray("from, without it"));
    writer.flush();
    QCOMPARE(written.count(), 0);
    QVERIFY(writer.isPending(from));

    writer.schedule(to, QByteArray("to, with the tab group, renamed"));
    writer.flush();
    QCOMPARE(written.count(), 0);
    QVERIFY(!QFile::exists(dir.filePath(from)));

    QVERIFY(QDir(dir.filePath(to)).removeRecursively());
    writer.flush();
    QCOMPARE(written.count(), 2);
    QCOMPARE(written.at(0).at(0).toString(), to);
    QCOMPARE(written.at(1).at(0).toString(), from);
    QCOMPARE(readFile(dir.filePath(to)), QByteArray("to, with the tab group, renamed"));
}

QTEST_GUILESS_MAIN(TestFileWriter)
#include "tst_file_writer.moc"
