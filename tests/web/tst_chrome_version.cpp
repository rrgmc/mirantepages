// Tests the reported Chrome version: the pure helpers, a profile made to
// report a newer version and back, ProfileManager::setChromeVersion() on
// loaded profiles and ones made later, and a mobile page of such a profile.
// No test uses the network.
#include "web/ChromeVersion.h"
#include "web/ProfileManager.h"
#include "web/WebPage.h"

#include "../support/WebTestMain.h"

#include <QTemporaryDir>
#include <QTest>
#include <QWebEngineClientHints>
#include <QWebEngineProfile>
#include <QWebEngineScriptCollection>

using namespace mirantepages;

namespace {

const QString kAgent = QStringLiteral("Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
                                      "(KHTML, like Gecko) Chrome/134.0.0.0 Safari/537.36");

} // namespace

class TestChromeVersion : public QObject {
    Q_OBJECT
private slots:
    void majors()
    {
        QCOMPARE(chromeMajor(QStringLiteral("134.0.6998.208")), 134);
        QCOMPARE(chromeMajor(QStringLiteral("150")), 150);
        QCOMPARE(chromeMajor(QString()), 0);
        QCOMPARE(chromeMajor(QStringLiteral("x.1")), 0);
        QVERIFY(engineChromeMajor() > 0);
        QCOMPARE(reportedChromeMajor(0, 134), 134);
        QCOMPARE(reportedChromeMajor(120, 134), 134);
        QCOMPARE(reportedChromeMajor(150, 134), 150);
    }

    void userAgents()
    {
        QCOMPARE(chromeMajorOfUserAgent(kAgent), 134);
        QCOMPARE(chromeMajorOfUserAgent(QStringLiteral("Mozilla/5.0")), 0);
        const QString newer = userAgentWithChromeMajor(kAgent, 150);
        QCOMPARE(newer, QString(kAgent).replace(QStringLiteral("Chrome/134.0.0.0"), QStringLiteral("Chrome/150.0.0.0")));
        QCOMPARE(userAgentWithChromeMajor(QStringLiteral("x Chrome/134.0.6998.208 y"), 150),
                 QStringLiteral("x Chrome/150.0.0.0 y"));
        QCOMPARE(userAgentWithChromeMajor(QStringLiteral("Mozilla/5.0"), 150), QStringLiteral("Mozilla/5.0"));
    }

    void brands()
    {
        const QVariantMap brands{{QStringLiteral("Chromium"), QStringLiteral("134.0.6998.208")},
                                 {QStringLiteral("Google Chrome"), QStringLiteral("134.0.6998.208")},
                                 {QStringLiteral("Not:A-Brand"), QStringLiteral("24.0.0.0")}};
        const QVariantMap expected{{QStringLiteral("Chromium"), QStringLiteral("150.0.0.0")},
                                   {QStringLiteral("Google Chrome"), QStringLiteral("150.0.0.0")},
                                   {QStringLiteral("Not:A-Brand"), QStringLiteral("24.0.0.0")}};
        QCOMPARE(brandsWithChromeMajor(brands, 150), expected);
    }

    void estimate()
    {
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 1, 1)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 2)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 29)), 143);
        QCOMPARE(estimatedStableChromeMajor(QDate(2025, 12, 30)), 144);
        QCOMPARE(estimatedStableChromeMajor(QDate(2026, 12, 9)), 156);
    }

    // Applied to a profile, and back to its own.
    void apply()
    {
        QWebEngineProfile profile;
        const QString clean = cleanUserAgent(profile.httpUserAgent());
        const int engine = chromeMajorOfUserAgent(clean);
        QVERIFY(engine > 0);
        const QVariantMap ownBrands = profile.clientHints()->fullVersionList();
        const int newer = engine + 10;

        applyChromeMajor(&profile, clean, newer);
        QCOMPARE(chromeMajorOfUserAgent(profile.httpUserAgent()), newer);
        QCOMPARE(profile.clientHints()->fullVersion(), QStringLiteral("%1.0.0.0").arg(newer));
        QCOMPARE(profile.clientHints()->fullVersionList(), brandsWithChromeMajor(ownBrands, newer));

        applyChromeMajor(&profile, clean, engine - 1);
        QCOMPARE(profile.httpUserAgent(), clean);
        QCOMPARE(profile.clientHints()->fullVersionList(), ownBrands);
    }

    void manager()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        ProfileManager manager(root.path());
        manager.setWorkspace(QStringLiteral("ws-1"));
        const int newer = engineChromeMajor() + 10;

        // Set before the profile is made.
        manager.setChromeVersion(QStringLiteral("work"), newer);
        QCOMPARE(manager.chromeVersion(QStringLiteral("work")), newer);
        QWebEngineProfile *work = manager.profile(QStringLiteral("work"));
        QCOMPARE(chromeMajorOfUserAgent(work->httpUserAgent()), newer);
        QVERIFY(!work->httpUserAgent().contains(QStringLiteral("QtWebEngine")));

        // Others keep the engine's.
        QWebEngineProfile *other = manager.profile(QStringLiteral("default"));
        QCOMPARE(chromeMajorOfUserAgent(other->httpUserAgent()), engineChromeMajor());

        // Set and unset on a loaded profile.
        manager.setChromeVersion(QStringLiteral("default"), newer);
        QCOMPARE(chromeMajorOfUserAgent(other->httpUserAgent()), newer);
        manager.setChromeVersion(QStringLiteral("work"), 0);
        QCOMPARE(manager.chromeVersion(QStringLiteral("work")), 0);
        QCOMPARE(chromeMajorOfUserAgent(work->httpUserAgent()), engineChromeMajor());

        // Another workspace's profile of the same id has its own.
        manager.setWorkspace(QStringLiteral("ws-2"));
        QCOMPARE(manager.chromeVersion(QStringLiteral("default")), 0);
        QCOMPARE(chromeMajorOfUserAgent(manager.profile(QStringLiteral("default"))->httpUserAgent()),
                 engineChromeMajor());
    }

    // A page in mobile version reports its profile's version.
    void mobilePage()
    {
        QWebEngineProfile profile;
        const int newer = engineChromeMajor() + 10;
        applyChromeMajor(&profile, cleanUserAgent(profile.httpUserAgent()), newer);
        {
            WebPage page(&profile);
            page.setMobile(true);
            const QList<QWebEngineScript> scripts = page.scripts().toList();
            QVERIFY(!scripts.isEmpty());
            QVERIFY(scripts.constFirst().sourceCode().contains(QStringLiteral("Chrome/%1.0.0.0").arg(newer)));
        }
    }
};

MP_WEB_TEST_MAIN(TestChromeVersion)
#include "tst_chrome_version.moc"
