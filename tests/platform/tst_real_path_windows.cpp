// Tests platform::realPath() on Windows: a directory junction, which
// QFileInfo::canonicalFilePath() leaves as it is, gives its target, also in
// the middle of a path.
#include "../support/Junction.h"
#include "platform/base/RealPath.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestRealPathWindows : public QObject {
    Q_OBJECT

private slots:
    void junction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath(QStringLiteral("target"));
        QVERIFY(QDir().mkpath(target + QStringLiteral("/inner")));
        const QString link = dir.filePath(QStringLiteral("junction"));
        QVERIFY(test::makeJunction(link, target));

        const QString expected = QFileInfo(target).canonicalFilePath();
        // What Qt does, which is why realPath() exists.
        QCOMPARE(QFileInfo(link).canonicalFilePath(), QFileInfo(link).absoluteFilePath());
        QCOMPARE(platform::realPath(link).compare(expected, Qt::CaseInsensitive), 0);
        QCOMPARE(platform::realPath(link + QStringLiteral("/inner")).compare(expected + QStringLiteral("/inner"),
                                                                              Qt::CaseInsensitive),
                 0);
    }
};

QTEST_GUILESS_MAIN(TestRealPathWindows)
#include "tst_real_path_windows.moc"
