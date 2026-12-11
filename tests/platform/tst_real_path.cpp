// Tests platform::realPath() on every system: an existing folder and file
// give their absolute path with '/' separators, a missing path or an empty
// one gives nothing, and a symbolic link to a folder, where one can be made,
// gives the folder. Windows junctions are in tst_real_path_windows.cpp.
#include "platform/base/RealPath.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestRealPath : public QObject {
    Q_OBJECT

private slots:
    void existing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("a/b"));
        QVERIFY(QDir().mkpath(folder));
        const QString canonical = QFileInfo(folder).canonicalFilePath();
        QCOMPARE(platform::realPath(folder), canonical);
        QCOMPARE(platform::realPath(dir.filePath(QStringLiteral("a/./b/../b"))), canonical);
        QCOMPARE(platform::realPath(QDir::toNativeSeparators(folder)), canonical);
        QVERIFY(!platform::realPath(folder).contains(u'\\'));

        QFile file(folder + QStringLiteral("/f.txt"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QCOMPARE(platform::realPath(file.fileName()), canonical + QStringLiteral("/f.txt"));
    }

    void missing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QCOMPARE(platform::realPath(dir.filePath(QStringLiteral("none"))), QString());
        QCOMPARE(platform::realPath(QString()), QString());
    }

    void symbolicLink()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("target"));
        QVERIFY(QDir().mkpath(target));
        const QString link = dir.filePath(QStringLiteral("link"));
        // On Windows QFile::link() makes a shortcut, which is a file.
        if (!QFile::link(target, link) || !QFileInfo(link).isSymLink())
            QSKIP("Symbolic links to folders cannot be made here.");
        QCOMPARE(platform::realPath(link), QFileInfo(target).canonicalFilePath());
    }
};

QTEST_GUILESS_MAIN(TestRealPath)
#include "tst_real_path.moc"
