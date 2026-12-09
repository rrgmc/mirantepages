// Tests ProfileSettingsDialog: "Report a newer Chrome version" with the
// stored version or the suggested one, the lowest version it offers, and a
// stored version that is not newer than the engine's.
#include "ui/ProfileSettingsDialog.h"

#include <QCheckBox>
#include <QLabel>
#include <QSpinBox>
#include <QTest>

using namespace mirantepages;

namespace {

constexpr int kEngine = 134;
constexpr int kSuggested = 156;

Profile profile(int chromeVersion)
{
    Profile p;
    p.id = QStringLiteral("pr-work");
    p.name = QStringLiteral("Work");
    p.chromeVersion = chromeVersion;
    return p;
}

QCheckBox *reportNewer(const ProfileSettingsDialog &dialog)
{
    return dialog.findChild<QCheckBox *>(QStringLiteral("reportNewerChrome"));
}

QSpinBox *version(const ProfileSettingsDialog &dialog)
{
    return dialog.findChild<QSpinBox *>(QStringLiteral("chromeVersion"));
}

} // namespace

class TestProfileSettingsDialog : public QObject {
    Q_OBJECT
private slots:
    void offAtFirst()
    {
        ProfileSettingsDialog dialog(profile(0), kEngine, kSuggested);
        QVERIFY(reportNewer(dialog));
        QVERIFY(version(dialog));
        QVERIFY(!reportNewer(dialog)->isChecked());
        QVERIFY(!version(dialog)->isEnabled());
        QCOMPARE(version(dialog)->value(), kSuggested);
        QCOMPARE(version(dialog)->minimum(), kEngine + 1);
        QCOMPARE(dialog.value(), profile(0));
        QVERIFY(dialog.windowTitle().contains(QStringLiteral("Work")));
        QVERIFY(dialog.findChild<QLabel *>(QStringLiteral("help"))->text().contains(QStringLiteral("Chrome 134")));
    }

    void turnOn()
    {
        ProfileSettingsDialog dialog(profile(0), kEngine, kSuggested);
        dialog.setReportNewerChrome(true);
        QVERIFY(version(dialog)->isEnabled());
        QCOMPARE(dialog.value(), profile(kSuggested));
        dialog.setChromeVersion(143);
        QCOMPARE(dialog.value(), profile(143));
        // Not newer than the engine's: the lowest newer one.
        dialog.setChromeVersion(100);
        QCOMPARE(dialog.value(), profile(kEngine + 1));
    }

    void storedVersion()
    {
        ProfileSettingsDialog dialog(profile(150), kEngine, kSuggested);
        QVERIFY(reportNewer(dialog)->isChecked());
        QCOMPARE(version(dialog)->value(), 150);
        QCOMPARE(dialog.value(), profile(150));
        dialog.setReportNewerChrome(false);
        QCOMPARE(dialog.value(), profile(0));
    }

    // A stored version the engine already has, as set on a computer with an
    // older app: shown off, and kept for that computer.
    void storedVersionNotNewer()
    {
        ProfileSettingsDialog dialog(profile(130), kEngine, kSuggested);
        QVERIFY(!reportNewer(dialog)->isChecked());
        QCOMPARE(version(dialog)->value(), kSuggested);
        QCOMPARE(dialog.value(), profile(130));
        dialog.setReportNewerChrome(true);
        QCOMPARE(dialog.value(), profile(kSuggested));
    }
};

QTEST_MAIN(TestProfileSettingsDialog)
#include "tst_profile_settings_dialog.moc"
