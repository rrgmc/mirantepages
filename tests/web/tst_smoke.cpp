// A smoke test from task T0 of M3: the web library links and its classes
// that need no page construct.
#include "web/IconCache.h"
#include "web/ViewPool.h"

#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void classesConstruct()
    {
        QTemporaryDir dir;
        IconCache icons(dir.path());
        QVERIFY(icons.icon(QStringLiteral("example.com")).isNull());
        ViewPool pool;
        QCOMPARE(pool.hiddenCount(), 0);
    }
};

QTEST_MAIN(TestSmoke)
#include "tst_smoke.moc"
