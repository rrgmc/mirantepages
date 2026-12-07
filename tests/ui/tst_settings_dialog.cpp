// Tests SettingsDialog: it shows the two page counts of DeviceSettings,
// keeps them within their limits, and writes them only on OK.
#include "core/DeviceSettings.h"
#include "ui/SettingsDialog.h"

#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

class TestSettingsDialog : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;

    QString iniPath() const { return dir->filePath(QStringLiteral("settings.ini")); }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        QVERIFY(dir->isValid());
    }

    void cleanup() { dir.reset(); }

    void showsTheSettings()
    {
        DeviceSettings settings(iniPath());
        settings.setLoadAtOnce(5);
        settings.setHiddenPageLimit(20);
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.loadAtOnce(), 5);
        QCOMPARE(dialog.hiddenPageLimit(), 20);

        auto *load = dialog.findChild<QSpinBox *>(QStringLiteral("loadAtOnce"));
        auto *hidden = dialog.findChild<QSpinBox *>(QStringLiteral("hiddenPageLimit"));
        QVERIFY(load);
        QVERIFY(hidden);
        QCOMPARE(load->minimum(), 1);
        QCOMPARE(load->maximum(), 10);
        QCOMPARE(hidden->minimum(), 0);
        QCOMPARE(hidden->maximum(), 100);
    }

    void defaults()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        QCOMPARE(dialog.loadAtOnce(), 3);
        QCOMPARE(dialog.hiddenPageLimit(), 12);
    }

    void limits()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(0);
        QCOMPARE(dialog.loadAtOnce(), 1);
        dialog.setLoadAtOnce(50);
        QCOMPARE(dialog.loadAtOnce(), 10);
        dialog.setHiddenPageLimit(-5);
        QCOMPARE(dialog.hiddenPageLimit(), 0);
        dialog.setHiddenPageLimit(500);
        QCOMPARE(dialog.hiddenPageLimit(), 100);
    }

    void okWrites()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(7);
        dialog.setHiddenPageLimit(0);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        QCOMPARE(settings.loadAtOnce(), 7);
        QCOMPARE(settings.hiddenPageLimit(), 0);
        QCOMPARE(DeviceSettings(iniPath()).loadAtOnce(), 7);
    }

    void cancelWritesNothing()
    {
        DeviceSettings settings(iniPath());
        SettingsDialog dialog(settings);
        dialog.setLoadAtOnce(7);
        dialog.setHiddenPageLimit(40);
        dialog.reject();
        QCOMPARE(settings.loadAtOnce(), 3);
        QCOMPARE(settings.hiddenPageLimit(), 12);
    }
};

QTEST_MAIN(TestSettingsDialog)
#include "tst_settings_dialog.moc"
