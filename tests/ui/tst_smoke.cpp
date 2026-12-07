// A smoke test from task T0: the ui library links and the main window constructs.
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"
#include "ui/MainWindow.h"

#include <QTemporaryDir>
#include <QTest>

using namespace mirantepages;

class TestSmoke : public QObject {
    Q_OBJECT
private slots:
    void mainWindowConstructs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Model model;
        Store store(model);
        DeviceSettings settings(dir.filePath(QStringLiteral("settings.ini")));
        KindRegistry kinds;
        registerKinds(kinds);
        MainWindow window(model, store, settings, kinds);
        QVERIFY(window.centralWidget());
    }
};

QTEST_MAIN(TestSmoke)
#include "tst_smoke.moc"
