// Tests UpdateChecks against manifests in a temporary folder: an automatic
// check tells of a newer version and records the time, does nothing while
// turned off or within a day of the last, and skips a skipped version; a
// manual check tells of it anyway, says when the app is up to date or the
// manifest cannot be read, and waits for a check that runs. Then UpdateBar:
// its text, its addresses and Skip This Version.
#include "core/DeviceSettings.h"
#include "ui/UpdateBar.h"
#include "ui/UpdateChecks.h"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QToolButton>
#include <QUrl>

using namespace mirantepages;

namespace {

const QDateTime kNow(QDate(2026, 12, 8), QTime(12, 0), QTimeZone::UTC);

// A manifest of schema 1 for version, with a Windows setup. Built as an
// object, since moc does not read raw strings.
QByteArray manifest(const QString &version)
{
    const QString tag = QLatin1Char('v') + version;
    const QString base = QStringLiteral("https://github.com/rrgmc/mirantepages/releases");
    const QString setup = QStringLiteral("mirantepages-%1-win64.exe").arg(version);
    const QJsonObject asset{
        {QStringLiteral("name"), setup},
        {QStringLiteral("url"), base + QStringLiteral("/download/") + tag + QLatin1Char('/') + setup},
        {QStringLiteral("sha256"), QString(64, QLatin1Char('0'))},
        {QStringLiteral("size"), 1000},
    };
    return QJsonDocument(QJsonObject{
                             {QStringLiteral("schema"), 1},
                             {QStringLiteral("version"), version},
                             {QStringLiteral("tag"), tag},
                             {QStringLiteral("published"), QStringLiteral("2026-12-08T10:00:00Z")},
                             {QStringLiteral("prerelease"), false},
                             {QStringLiteral("notes"), QStringLiteral("- Something new.")},
                             {QStringLiteral("url"), base + QStringLiteral("/tag/") + tag},
                             {QStringLiteral("assets"), QJsonObject{{QStringLiteral("windows-x86_64"), asset}}},
                         })
        .toJson();
}
} // namespace

class TestUpdateChecks : public QObject {
    Q_OBJECT

    QTemporaryDir m_dir;
    std::unique_ptr<DeviceSettings> m_settings;

    QString manifestPath() const { return m_dir.filePath(QStringLiteral("update.json")); }

    void writeManifest(const QByteArray &content)
    {
        QFile file(manifestPath());
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(content);
    }

    UpdateChecks::Options options(const QString &current = QStringLiteral("0.13.1")) const
    {
        UpdateChecks::Options options;
        options.appName = QStringLiteral("mirantepages");
        options.currentVersion = current;
        options.manifestUrl = QUrl::fromLocalFile(manifestPath());
        options.clock = [] { return kNow; };
        options.platform = shared::update_check::Platform{QStringLiteral("windows"), QStringLiteral("x86_64")};
        return options;
    }

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        QFile::remove(m_dir.filePath(QStringLiteral("settings.ini")));
        QFile::remove(manifestPath());
        m_settings = std::make_unique<DeviceSettings>(m_dir.filePath(QStringLiteral("settings.ini")));
    }

    void cleanup() { m_settings.reset(); }

    void settingsDefaults()
    {
        QVERIFY(m_settings->checkForUpdates());
        QVERIFY(!m_settings->lastUpdateCheck().isValid());
        QVERIFY(m_settings->skippedUpdate().isEmpty());
        m_settings->setCheckForUpdates(false);
        m_settings->setLastUpdateCheck(kNow);
        m_settings->setSkippedUpdate(QStringLiteral("0.14.0"));
        DeviceSettings again(m_dir.filePath(QStringLiteral("settings.ini")));
        QVERIFY(!again.checkForUpdates());
        QCOMPARE(again.lastUpdateCheck(), kNow);
        QCOMPARE(again.skippedUpdate(), QStringLiteral("0.14.0"));
    }

    void automaticTellsOfANewerVersion()
    {
        writeManifest(manifest(QStringLiteral("0.14.0")));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy spy(&checks, &UpdateChecks::updateAvailable);
        checks.checkAutomatically();
        QVERIFY(checks.isChecking());
        QTRY_COMPARE(spy.count(), 1);
        const auto update = spy.at(0).at(0).value<UpdateChecks::Update>();
        QCOMPARE(update.version, QStringLiteral("0.14.0"));
        QVERIFY(update.asset);
        QCOMPARE(update.asset->key, QStringLiteral("windows-x86_64"));
        QCOMPARE(spy.at(0).at(1).toBool(), false);
        QCOMPARE(m_settings->lastUpdateCheck(), kNow);
        QVERIFY(!checks.isChecking());
    }

    void automaticSaysNothingWhenUpToDate()
    {
        writeManifest(manifest(QStringLiteral("0.13.1")));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy available(&checks, &UpdateChecks::updateAvailable);
        QSignalSpy upToDate(&checks, &UpdateChecks::upToDate);
        checks.checkAutomatically();
        QTRY_VERIFY(!checks.isChecking());
        QCOMPARE(available.count(), 0);
        QCOMPARE(upToDate.count(), 0);
        QCOMPARE(m_settings->lastUpdateCheck(), kNow);
    }

    void automaticWaitsADay()
    {
        writeManifest(manifest(QStringLiteral("0.14.0")));
        m_settings->setLastUpdateCheck(kNow.addSecs(-3600));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy spy(&checks, &UpdateChecks::updateAvailable);
        checks.checkAutomatically();
        QTRY_VERIFY(!checks.isChecking());
        QCOMPARE(spy.count(), 0);
        QCOMPARE(m_settings->lastUpdateCheck(), kNow.addSecs(-3600));
    }

    void automaticOffDoesNothing()
    {
        writeManifest(manifest(QStringLiteral("0.14.0")));
        m_settings->setCheckForUpdates(false);
        UpdateChecks checks(*m_settings, options());
        QSignalSpy spy(&checks, &UpdateChecks::updateAvailable);
        checks.checkAutomatically();
        QTRY_VERIFY(!checks.isChecking());
        QCOMPARE(spy.count(), 0);
        QVERIFY(!m_settings->lastUpdateCheck().isValid());
    }

    void skippedVersionIsNotTold()
    {
        writeManifest(manifest(QStringLiteral("0.14.0")));
        UpdateChecks checks(*m_settings, options());
        checks.skip(QStringLiteral("0.14.0"));
        QCOMPARE(m_settings->skippedUpdate(), QStringLiteral("0.14.0"));
        QSignalSpy spy(&checks, &UpdateChecks::updateAvailable);
        checks.checkAutomatically();
        QTRY_VERIFY(!checks.isChecking());
        QCOMPARE(spy.count(), 0);

        // A later version than the skipped one is told again.
        writeManifest(manifest(QStringLiteral("0.15.0")));
        m_settings->setLastUpdateCheck({});
        checks.checkAutomatically();
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).value<UpdateChecks::Update>().version, QStringLiteral("0.15.0"));
    }

    void manualIgnoresOffTheDayAndTheSkip()
    {
        writeManifest(manifest(QStringLiteral("0.14.0")));
        m_settings->setCheckForUpdates(false);
        m_settings->setLastUpdateCheck(kNow.addSecs(-60));
        m_settings->setSkippedUpdate(QStringLiteral("0.14.0"));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy spy(&checks, &UpdateChecks::updateAvailable);
        checks.checkNow();
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(1).toBool(), true);
        QCOMPARE(m_settings->lastUpdateCheck(), kNow);
    }

    void manualSaysUpToDate()
    {
        writeManifest(manifest(QStringLiteral("0.13.1")));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy spy(&checks, &UpdateChecks::upToDate);
        checks.checkNow();
        QTRY_COMPARE(spy.count(), 1);
    }

    void manualSaysWhenItFails()
    {
        // No manifest at all, then one that is not schema 1.
        UpdateChecks checks(*m_settings, options());
        QSignalSpy failed(&checks, &UpdateChecks::checkFailed);
        checks.checkNow();
        QTRY_COMPARE(failed.count(), 1);
        writeManifest(QJsonDocument(QJsonObject{{QStringLiteral("schema"), 2},
                                                  {QStringLiteral("version"), QStringLiteral("9.0.0")},
                                                  {QStringLiteral("url"), QStringLiteral("https://example.com")}})
                          .toJson());
        checks.checkNow();
        QTRY_COMPARE(failed.count(), 2);
        QVERIFY(!m_settings->lastUpdateCheck().isValid());

        // An automatic check that fails says nothing.
        QSignalSpy available(&checks, &UpdateChecks::updateAvailable);
        checks.checkAutomatically();
        QTRY_VERIFY(!checks.isChecking());
        QCOMPARE(failed.count(), 2);
        QCOMPARE(available.count(), 0);
    }

    void manualWaitsForARunningCheck()
    {
        writeManifest(manifest(QStringLiteral("0.13.1")));
        UpdateChecks checks(*m_settings, options());
        QSignalSpy upToDate(&checks, &UpdateChecks::upToDate);
        checks.checkAutomatically();
        QVERIFY(checks.isChecking());
        checks.checkNow();
        QTRY_COMPARE(upToDate.count(), 1);
        QTRY_VERIFY(!checks.isChecking());
    }

    void appOptionsReadTheLatestRelease()
    {
        const UpdateChecks::Options options = UpdateChecks::appOptions();
        QCOMPARE(options.appName, QStringLiteral("mirantepages"));
        QCOMPARE(options.manifestUrl,
                 QUrl(QStringLiteral("https://github.com/rrgmc/mirantepages/releases/latest/download/update.json")));
        QVERIFY(shared::update_check::isValidVersion(options.currentVersion));
    }

    void barShowsTheUpdate()
    {
        UpdateBar bar;
        QVERIFY(bar.isHidden());
        QList<QUrl> opened;
        bar.setUrlOpener([&opened](const QUrl &url) { opened.append(url); });

        UpdateChecks::Update update;
        update.version = QStringLiteral("0.14.0");
        update.url = QUrl(QStringLiteral("https://github.com/rrgmc/mirantepages/releases/tag/v0.14.0"));
        shared::update_check::Asset asset;
        asset.key = QStringLiteral("windows-x86_64");
        asset.name = QStringLiteral("mirantepages-0.14.0-win64.exe");
        asset.url = QUrl(QStringLiteral(
            "https://github.com/rrgmc/mirantepages/releases/download/v0.14.0/mirantepages-0.14.0-win64.exe"));
        update.asset = asset;
        bar.showUpdate(update);

        QVERIFY(!bar.isHidden());
        QCOMPARE(bar.text(), QStringLiteral("Mirante Pages 0.14.0 is out."));
        QCOMPARE(bar.version(), QStringLiteral("0.14.0"));
        auto *download = bar.findChild<QPushButton *>(QStringLiteral("updateDownload"));
        auto *whatsNew = bar.findChild<QPushButton *>(QStringLiteral("updateWhatsNew"));
        QVERIFY(download && whatsNew);
        QVERIFY(!whatsNew->isHidden());
        download->click();
        whatsNew->click();
        QCOMPARE(opened, (QList<QUrl>{asset.url, update.url}));
        // Neither hides the bar.
        QVERIFY(!bar.isHidden());

        // Without a package for this system, Download opens the release page.
        update.asset.reset();
        bar.showUpdate(update);
        QCOMPARE(bar.downloadUrl(), update.url);
        QVERIFY(whatsNew->isHidden());
    }

    void barSkipsAndCloses()
    {
        UpdateBar bar;
        UpdateChecks::Update update;
        update.version = QStringLiteral("0.14.0");
        update.url = QUrl(QStringLiteral("https://github.com/rrgmc/mirantepages/releases/tag/v0.14.0"));
        bar.showUpdate(update);
        QSignalSpy spy(&bar, &UpdateBar::skipRequested);
        bar.findChild<QPushButton *>(QStringLiteral("updateSkip"))->click();
        QVERIFY(bar.isHidden());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("0.14.0"));

        bar.showUpdate(update);
        bar.findChild<QToolButton *>(QStringLiteral("updateClose"))->click();
        QVERIFY(bar.isHidden());
        QCOMPARE(spy.count(), 1);
    }

    void barIsATintNotAWarning()
    {
        UpdateBar bar;
        QCOMPARE(bar.frameShape(), QFrame::NoFrame);
        QVERIFY(bar.autoFillBackground());
        QVERIFY(bar.palette().color(QPalette::Window) != QApplication::palette().color(QPalette::Window));
    }
};

QTEST_MAIN(TestUpdateChecks)
#include "tst_update_checks.moc"
