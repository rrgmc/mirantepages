// A smoke test from task T0: the core library links and its classes construct.
#include "core/Model.h"

#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void modelConstructs()
    {
        Model model;
        QCOMPARE(model.group(QStringLiteral("unknown")), nullptr);
    }
};

QTEST_GUILESS_MAIN(TestSmoke)
#include "tst_smoke.moc"
