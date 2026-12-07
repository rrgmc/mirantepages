// A smoke test from task T0 of M3: the bridge library links.
#include "bridge/BrowserOpener.h"

#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void openerConstructs()
    {
        BrowserOpener opener;
        QVERIFY(!opener.actionText().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSmoke)
#include "tst_smoke.moc"
