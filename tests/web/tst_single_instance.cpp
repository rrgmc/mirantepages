// Adapted from mirante-core tests/web/tst_single_instance.cpp.
//
// Tests SingleInstance in temporary folders: the lock, a lock held elsewhere,
// the hand-over of a later start to the holder, with its addresses,
// independent folders, server names, and a lock left by a process that no
// longer runs. The later start runs on its own thread, because the holder
// answers from the event loop.
#include "web/SingleInstance.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <atomic>
#include <thread>

using namespace mirantepages;

namespace {

// Runs handOver() on another thread, so the holder's event loop can answer.
class HandOver {
public:
    HandOver(const SingleInstance &instance, const QString &workspaceFolder, int timeoutMs,
             const QList<QUrl> &addresses = {})
        : m_thread([this, &instance, workspaceFolder, addresses, timeoutMs] {
            m_result = instance.handOver(workspaceFolder, addresses, timeoutMs) ? 1 : 0;
        })
    {
    }
    ~HandOver() { m_thread.join(); }

    bool done() const { return m_result >= 0; }
    bool succeeded() const { return m_result == 1; }

private:
    std::atomic<int> m_result{-1};
    std::thread m_thread;
};

} // namespace

class TestSingleInstance : public QObject {
    Q_OBJECT

private slots:
    void firstTakesTheLock()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("profiles"));
        SingleInstance first(folder);
        QVERIFY(!first.isLocked());
        QVERIFY(!first.heldElsewhere());
        QVERIFY(first.tryLock());
        QVERIFY(first.isLocked());
        // Taking it again keeps it.
        QVERIFY(first.tryLock());
        // The folder is made, and holds the lock file.
        QVERIFY(QFile::exists(QDir(folder).filePath(QStringLiteral(".lock"))));
    }

    void secondHandsOverToTheFirst()
    {
        QTemporaryDir dir;
        SingleInstance first(dir.path());
        QVERIFY(first.tryLock());
        QSignalSpy requested(&first, &SingleInstance::activationRequested);

        SingleInstance second(dir.path());
        QVERIFY(!second.tryLock());
        QVERIFY(!second.isLocked());
        QVERIFY(second.heldElsewhere());

        const QString workspace = QDir(dir.path()).filePath(QStringLiteral("my workspace"));
        {
            HandOver handOver(second, workspace, 5000);
            QTRY_VERIFY(handOver.done());
            QVERIFY(handOver.succeeded());
        }
        QTRY_COMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), workspace);
    }

    void handOverWithoutWorkspace()
    {
        QTemporaryDir dir;
        SingleInstance first(dir.path());
        QVERIFY(first.tryLock());
        QSignalSpy requested(&first, &SingleInstance::activationRequested);

        SingleInstance second(dir.path());
        QVERIFY(!second.tryLock());
        {
            HandOver handOver(second, QString(), 5000);
            QTRY_VERIFY(handOver.done());
            QVERIFY(handOver.succeeded());
        }
        QTRY_COMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), QString());
        QVERIFY(requested.at(0).at(1).value<QList<QUrl>>().isEmpty());
    }

    void handOverWithAddresses()
    {
        QTemporaryDir dir;
        SingleInstance first(dir.path());
        QVERIFY(first.tryLock());
        QSignalSpy requested(&first, &SingleInstance::activationRequested);

        SingleInstance second(dir.path());
        QVERIFY(!second.tryLock());
        const QList<QUrl> addresses{QUrl(QStringLiteral("https://example.com/a b?q=1#top")),
                                    QUrl(QStringLiteral("http://example.org/"))};
        {
            HandOver handOver(second, QString(), 5000, addresses);
            QTRY_VERIFY(handOver.done());
            QVERIFY(handOver.succeeded());
        }
        QTRY_COMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), QString());
        QCOMPARE(requested.at(0).at(1).value<QList<QUrl>>(), addresses);
    }

    void tooLongHandOverIsRefused()
    {
        QTemporaryDir dir;
        SingleInstance first(dir.path());
        QVERIFY(first.tryLock());
        QSignalSpy requested(&first, &SingleInstance::activationRequested);

        SingleInstance second(dir.path());
        QVERIFY(!second.tryLock());
        const QUrl huge(QStringLiteral("https://example.com/") + QString(1100 * 1024, QLatin1Char('a')));
        {
            HandOver handOver(second, QString(), 3000, {huge});
            QTRY_VERIFY_WITH_TIMEOUT(handOver.done(), 5000);
            QVERIFY(!handOver.succeeded());
        }
        QCOMPARE(requested.count(), 0);
    }

    void handOverFailsWhenNobodyAnswers()
    {
        // A holder that does not listen, as one that hangs at start.
        QTemporaryDir dir;
        QLockFile lock(QDir(dir.path()).filePath(QStringLiteral(".lock")));
        QVERIFY(lock.tryLock(0));

        SingleInstance second(dir.path());
        QVERIFY(!second.tryLock());
        QVERIFY(second.heldElsewhere());
        QVERIFY(!second.handOver(QString(), {}, 300));
    }

    void otherFolderIsIndependent()
    {
        QTemporaryDir one;
        QTemporaryDir two;
        SingleInstance first(one.path());
        SingleInstance other(two.path());
        QVERIFY(first.tryLock());
        QVERIFY(other.tryLock());

        // A later start in the second folder reaches the second holder only.
        QSignalSpy firstRequested(&first, &SingleInstance::activationRequested);
        QSignalSpy otherRequested(&other, &SingleInstance::activationRequested);
        SingleInstance later(two.path());
        QVERIFY(!later.tryLock());
        {
            HandOver handOver(later, QStringLiteral("x"), 5000);
            QTRY_VERIFY(handOver.done());
            QVERIFY(handOver.succeeded());
        }
        QTRY_COMPARE(otherRequested.count(), 1);
        QCOMPARE(firstRequested.count(), 0);
    }

    void serverNames()
    {
        QTemporaryDir one;
        QTemporaryDir two;
        const QString path = one.path();
        QVERIFY(SingleInstance::serverName(path).startsWith(QStringLiteral("mirantepages-")));
        // The prefix and 32 hexadecimal digits.
        QCOMPARE(SingleInstance::serverName(path).size(), 13 + 32);
        QCOMPARE(SingleInstance::serverName(path + QStringLiteral("/")), SingleInstance::serverName(path));
        QCOMPARE(SingleInstance::serverName(path + QStringLiteral("/sub/..")), SingleInstance::serverName(path));
        QVERIFY(SingleInstance::serverName(one.path()) != SingleInstance::serverName(two.path()));
    }

    void staleLockIsTakenOver()
    {
        // A lock file as QLockFile writes it, by a process id that does not
        // run: what a crash leaves behind.
        QTemporaryDir dir;
        QFile file(QDir(dir.path()).filePath(QStringLiteral(".lock")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("2147483644\nmirantepages\n\n");
        file.close();

        SingleInstance instance(dir.path());
        QVERIFY(instance.tryLock());
        QVERIFY(instance.isLocked());
    }

    void lockGoesWithTheHolder()
    {
        QTemporaryDir dir;
        {
            SingleInstance first(dir.path());
            QVERIFY(first.tryLock());
        }
        SingleInstance next(dir.path());
        QVERIFY(next.tryLock());
    }
};

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "tst_single_instance.moc"
