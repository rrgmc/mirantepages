// A smoke test from task T0: the platform library links.
#include "platform/AttachedDialogs.h"

#include <QDialog>
#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void dialogWithoutParentIsNotAttached()
    {
        QDialog dialog;
        QCOMPARE(platform::attachTarget(&dialog), nullptr);
    }
};

QTEST_MAIN(TestSmoke)
#include "tst_smoke.moc"
