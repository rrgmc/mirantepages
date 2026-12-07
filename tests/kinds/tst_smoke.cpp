// A smoke test from task T0: the kinds library links and its classes construct.
#include "kinds/KindRegistry.h"

#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void registryConstructs()
    {
        KindRegistry registry;
        QCOMPARE(registry.find(QStringLiteral("unknown")), nullptr);
    }
};

QTEST_GUILESS_MAIN(TestSmoke)
#include "tst_smoke.moc"
