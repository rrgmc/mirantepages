// Tests PluginProfiles and PluginPage, the sandbox of plugin pages: a profile
// per plugin and its settings, the interceptor that blocks every request
// outside the plugin, and what a page can and cannot do: load images,
// connect, fetch from a worker, register a service worker, run inline
// scripts, eval or WebAssembly, use WebRTC, navigate away, open windows,
// download, or be given a permission. Console messages reach the log only
// for debugging folders. Cases whose result is only recorded print a QINFO
// line, so a Qt update that changes them shows without failing.
#include "web/PluginPage.h"
#include "web/PluginProfiles.h"
#include "web/PluginScheme.h"

#include "../support/PluginTestMain.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QHash>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>

#include <memory>

using namespace mirantepages;

namespace {

const QString kId = QStringLiteral("sandbox");

QString dataDir(const QString &name)
{
    return QStringLiteral(MP_TEST_DATA_DIR "/plugins/web/") + name;
}

QUrl pluginUrl(const QString &path, const QString &host = kId)
{
    return QUrl(QStringLiteral("mirante-plugin://") + host + QLatin1Char('/') + path);
}

bool load(QWebEnginePage *page, const QUrl &url)
{
    QSignalSpy loaded(page, &QWebEnginePage::loadFinished);
    page->load(url);
    return loaded.wait(15000) && loaded.at(0).at(0).toBool();
}

// The value of a script, run in the page's main world.
QVariant evaluate(QWebEnginePage *page, const QString &script)
{
    QVariant result;
    bool done = false;
    QEventLoop loop;
    page->runJavaScript(script, [&](const QVariant &value) {
        result = value;
        done = true;
        loop.quit();
    });
    QTimer::singleShot(15000, &loop, &QEventLoop::quit);
    if (!done)
        loop.exec();
    return result;
}

// What a probe of probes.js reported, waiting up to 15 seconds for it.
QString result(QWebEnginePage *page, const QString &name)
{
    const QString script = QStringLiteral("window.results && window.results['%1']").arg(name);
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 15000) {
        const QVariant value = evaluate(page, script);
        if (value.isValid() && !value.isNull() && value.typeId() == QMetaType::QString)
            return value.toString();
        QTest::qWait(50);
    }
    return {};
}

// Collects info messages, for the console log.
QStringList *capturedInfo = nullptr;
QtMessageHandler previousHandler = nullptr;

void captureInfo(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (capturedInfo && type == QtInfoMsg)
        capturedInfo->append(message);
    if (previousHandler)
        previousHandler(type, context, message);
}

// Exposes the page's navigation and window decisions.
class ProbePage : public PluginPage {
public:
    using PluginPage::PluginPage;
    using PluginPage::acceptNavigationRequest;
    using PluginPage::createWindow;
};

} // namespace

class TestPluginPage : public QObject {
    Q_OBJECT

private:
    QHash<QString, PluginSnapshotPtr> snapshots;
    std::unique_ptr<PluginProfiles> profiles;

    // A loaded sandbox page, or null.
    std::unique_ptr<PluginPage> sandboxPage(const QString &path = QString(), bool logConsole = false)
    {
        auto page = std::make_unique<PluginPage>(profiles->profile(kId), kId, logConsole);
        if (!load(page.get(), pluginUrl(path)))
            return nullptr;
        return page;
    }

private slots:
    void initTestCase()
    {
        snapshots.insert(kId, mpPluginTestSnapshot(dataDir(QStringLiteral("sandbox")), kId));
        snapshots.insert(QStringLiteral("other-plugin"),
                         mpPluginTestSnapshot(dataDir(QStringLiteral("sandbox")), QStringLiteral("other-plugin")));
        profiles = std::make_unique<PluginProfiles>([this](const QString &id) { return snapshots.value(id); });
    }

    void cleanupTestCase() { profiles.reset(); }

    // One off-the-record profile per plugin, made once, that keeps nothing.
    void profilePerPlugin()
    {
        QWebEngineProfile *profile = profiles->profile(kId);
        QVERIFY(profile);
        QCOMPARE(profiles->profile(kId), profile);
        QWebEngineProfile *other = profiles->profile(QStringLiteral("other-plugin"));
        QVERIFY(other != profile);
        for (QWebEngineProfile *p : {profile, other}) {
            QVERIFY(p->isOffTheRecord());
            QCOMPARE(p->httpCacheType(), QWebEngineProfile::NoCache);
            QCOMPARE(p->persistentCookiesPolicy(), QWebEngineProfile::NoPersistentCookies);
            QVERIFY(!p->httpUserAgent().contains(QStringLiteral("QtWebEngine")));
            QVERIFY(p->urlSchemeHandler(QByteArray(plugins::kScheme)));
        }

        // Inspect's profile has no handler and no interceptor.
        QWebEngineProfile *devTools = profiles->devToolsProfile();
        QVERIFY(devTools);
        QCOMPARE(profiles->devToolsProfile(), devTools);
        QVERIFY(devTools->isOffTheRecord());
        QVERIFY(devTools != profile && devTools != other);
        QVERIFY(!devTools->urlSchemeHandler(QByteArray(plugins::kScheme)));
    }

    // The API script is :/plugin-api/api.js when compiled in, which it is not
    // in mp_web's tests; setApiScript() reaches profiles made before.
    void apiScript()
    {
        QVERIFY(!QFile::exists(QStringLiteral(":/plugin-api/api.js")));
        auto page = sandboxPage();
        QVERIFY(page);
        profiles->setApiScript("// the api");
        evaluate(page.get(), QStringLiteral("probeApi(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("api")), QStringLiteral("// the api"));
    }

    // The interceptor alone, under a page without the policy: about:blank
    // has none, so its requests reach the interceptor. A page set with
    // setHtml() cannot serve: its data: address is blocked too.
    void interceptorBlocksOtherAddresses()
    {
        QSignalSpy blocked(profiles.get(), &PluginProfiles::requestBlocked);
        auto blockedHost = [&blocked](const QString &scheme, const QString &host) {
            for (const QList<QVariant> &args : blocked) {
                const QUrl url = args.at(1).toUrl();
                if (args.at(0).toString() == kId && url.scheme() == scheme && url.host() == host)
                    return true;
            }
            return false;
        };

        QWebEnginePage page(profiles->profile(kId));
        QVERIFY(load(&page, QUrl(QStringLiteral("about:blank"))));
        evaluate(&page, QStringLiteral("new Image().src = 'https://image.invalid/a.png';"
                                       "new WebSocket('wss://socket.invalid/');"
                                       "fetch('https://fetch.invalid/').catch(() => {});"
                                       "fetch('mirante-plugin://other-plugin/index.html').catch(() => {});"
                                       "true;"));
        QTRY_VERIFY_WITH_TIMEOUT(blockedHost(QStringLiteral("https"), QStringLiteral("image.invalid")), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(blockedHost(QStringLiteral("wss"), QStringLiteral("socket.invalid")), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(blockedHost(QStringLiteral("https"), QStringLiteral("fetch.invalid")), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(blockedHost(QStringLiteral("mirante-plugin"), QStringLiteral("other-plugin")),
                                 15000);

        // Navigations of a page that is not a PluginPage, which accepts them.
        QVERIFY(!load(&page, QUrl(QStringLiteral("https://typed.invalid/"))));
        QVERIFY(blockedHost(QStringLiteral("https"), QStringLiteral("typed.invalid")));
        QVERIFY(!load(&page, pluginUrl(QString(), QStringLiteral("sandbox.invalid"))));
        QVERIFY(blockedHost(QStringLiteral("mirante-plugin"), QStringLiteral("sandbox.invalid")));
        QVERIFY(load(&page, pluginUrl(QString())));
        QVERIFY(!blockedHost(QStringLiteral("mirante-plugin"), kId));
    }

    void pageSettings()
    {
        PluginPage page(profiles->profile(kId), kId, false);
        QWebEngineSettings *s = page.settings();
        QVERIFY(!s->testAttribute(QWebEngineSettings::JavascriptCanOpenWindows));
        QVERIFY(!s->testAttribute(QWebEngineSettings::NavigateOnDropEnabled));
        QVERIFY(s->testAttribute(QWebEngineSettings::WebRTCPublicInterfacesOnly));
        QVERIFY(!s->testAttribute(QWebEngineSettings::DnsPrefetchEnabled));
        QCOMPARE(page.pluginId(), kId);
        QCOMPARE(page.entryUrl(), QUrl(QStringLiteral("mirante-plugin://sandbox/")));
    }

    void navigationDecisions_data()
    {
        QTest::addColumn<QUrl>("url");
        QTest::addColumn<bool>("accepted");
        QTest::newRow("entry") << QUrl(QStringLiteral("mirante-plugin://sandbox/")) << true;
        QTest::newRow("file") << QUrl(QStringLiteral("mirante-plugin://sandbox/sub/page.html?x=1#y")) << true;
        QTest::newRow("upper case host") << QUrl(QStringLiteral("mirante-plugin://SANDBOX/")) << true;
        QTest::newRow("other plugin") << QUrl(QStringLiteral("mirante-plugin://other-plugin/")) << false;
        QTest::newRow("longer host") << QUrl(QStringLiteral("mirante-plugin://sandbox.invalid/")) << false;
        QTest::newRow("prefix of host") << QUrl(QStringLiteral("mirante-plugin://sandbox-x/")) << false;
        QTest::newRow("user info") << QUrl(QStringLiteral("mirante-plugin://sandbox@evil.invalid/")) << false;
        QTest::newRow("https") << QUrl(QStringLiteral("https://sandbox/")) << false;
        QTest::newRow("http") << QUrl(QStringLiteral("http://away.invalid/")) << false;
        QTest::newRow("file url") << QUrl(QStringLiteral("file:///etc/hosts")) << false;
        QTest::newRow("data") << QUrl(QStringLiteral("data:text/html,hi")) << false;
        QTest::newRow("about") << QUrl(QStringLiteral("about:blank")) << false;
        QTest::newRow("javascript") << QUrl(QStringLiteral("javascript:alert(1)")) << false;
    }

    // Compared as parts of the URL, never as a text prefix.
    void navigationDecisions()
    {
        QFETCH(QUrl, url);
        QFETCH(bool, accepted);
        ProbePage page(profiles->profile(kId), kId, false);
        QCOMPARE(page.acceptNavigationRequest(url, QWebEnginePage::NavigationTypeLinkClicked, true), accepted);
        QCOMPARE(page.acceptNavigationRequest(url, QWebEnginePage::NavigationTypeTyped, false), accepted);
        QVERIFY(!page.createWindow(QWebEnginePage::WebBrowserTab));
    }

    void cannotNavigateAway()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        const QUrl start = page->url();

        evaluate(page.get(), QStringLiteral("clickLink('away'); true;"));
        evaluate(page.get(), QStringLiteral("clickLink('other'); true;"));
        evaluate(page.get(), QStringLiteral("location.href = 'https://script.invalid/'; true;"));
        page->load(QUrl(QStringLiteral("https://typed.invalid/")));
        QTest::qWait(1000);
        QCOMPARE(page->url(), start);
        QCOMPARE(evaluate(page.get(), QStringLiteral("location.href")).toString(), start.toString());

        // A page of the plugin itself still loads.
        QVERIFY(load(page.get(), pluginUrl(QStringLiteral("preconnect.html"))));
    }

    void noWindows()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeOpen(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("open")), QStringLiteral("null"));
    }

    void imageBlocked()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeImage(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("image")), QStringLiteral("blocked"));
    }

    void fetchBlocked()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeFetch(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("fetch")), QStringLiteral("blocked"));
    }

    void socketBlocked()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeSocket(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("socket")), QStringLiteral("blocked"));
    }

    void workerFetchBlocked()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeWorker(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("worker")), QStringLiteral("worker fetch blocked"));
    }

    void noServiceWorker()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeServiceWorker(); true;"));
        const QString got = result(page.get(), QStringLiteral("serviceWorker"));
        QVERIFY2(got == QStringLiteral("unavailable") || got == QStringLiteral("refused"), qPrintable(got));
        qInfo("A service worker is %s.", qPrintable(got));
    }

    // script-src 'self' refuses inline scripts, eval, new Function and
    // WebAssembly.
    void noCodeFromText()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        evaluate(page.get(), QStringLiteral("probeCode(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("code")),
                 QStringLiteral("inline refused, eval refused, function refused, wasm refused"));
    }

    void webRtcRemoved()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        QCOMPARE(page->scripts().find(QStringLiteral("mirantepages-plugin-webrtc")).size(), 1);
        evaluate(page.get(), QStringLiteral("probeWebRtc(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("webRtc")),
                 QStringLiteral("RTCPeerConnection undefined, webkitRTCPeerConnection undefined, "
                                "RTCDataChannel undefined"));
        // Recorded: the known bypass through a new frame.
        const QString inFrame = result(page.get(), QStringLiteral("webRtcFrame"));
        QVERIFY(!inFrame.isEmpty());
        qInfo("A new frame's contentWindow.RTCPeerConnection is %s.", qPrintable(inFrame));
    }

    // Recorded: preconnect and dns-prefetch links are outside the policy.
    void preconnectRecorded()
    {
        QSignalSpy blocked(profiles.get(), &PluginProfiles::requestBlocked);
        auto page = sandboxPage(QStringLiteral("preconnect.html"));
        QVERIFY(page);
        QTest::qWait(2000);
        bool preconnect = false;
        bool dnsPrefetch = false;
        for (const QList<QVariant> &args : blocked) {
            const QString host = args.at(1).toUrl().host();
            preconnect = preconnect || host == QStringLiteral("preconnect.invalid");
            dnsPrefetch = dnsPrefetch || host == QStringLiteral("dns-prefetch.invalid");
        }
        qInfo("preconnect %s the interceptor; dns-prefetch %s it.", preconnect ? "reaches" : "does not reach",
              dnsPrefetch ? "reaches" : "does not reach");
    }

    void downloadCancelled()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        bool requested = false;
        QWebEngineDownloadRequest::DownloadState state = QWebEngineDownloadRequest::DownloadRequested;
        // Connected after PluginProfiles' own receiver, so it sees the result.
        const QMetaObject::Connection connection =
            connect(profiles->profile(kId), &QWebEngineProfile::downloadRequested, this,
                    [&](QWebEngineDownloadRequest *download) {
                        requested = true;
                        state = download->state();
                    });
        evaluate(page.get(), QStringLiteral("clickLink('download'); true;"));
        QTRY_VERIFY_WITH_TIMEOUT(requested, 15000);
        disconnect(connection);
        QCOMPARE(state, QWebEngineDownloadRequest::DownloadCancelled);
    }

    void permissionsDenied()
    {
        auto page = sandboxPage();
        QVERIFY(page);
        QSignalSpy asked(page.get(), &QWebEnginePage::permissionRequested);
        evaluate(page.get(), QStringLiteral("probePermissions(); true;"));
        QCOMPARE(result(page.get(), QStringLiteral("notification")), QStringLiteral("denied"));
        // The page's own handler denied it, not Chromium before asking.
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.at(0).at(0).value<QWebEnginePermission>().permissionType(),
                 QWebEnginePermission::PermissionType::Notifications);
    }

    void consoleOnlyForDebugging()
    {
        QStringList messages;
        capturedInfo = &messages;
        previousHandler = qInstallMessageHandler(captureInfo);
        {
            auto quiet = sandboxPage(QString(), false);
            QVERIFY(quiet);
            evaluate(quiet.get(), QStringLiteral("console.log('quiet message'); true;"));
            auto logged = sandboxPage(QString(), true);
            QVERIFY(logged);
            evaluate(logged.get(), QStringLiteral("console.warn('logged %1 message'); true;"));
            QTRY_VERIFY_WITH_TIMEOUT(messages.join(QLatin1Char('\n')).contains(QStringLiteral("logged")), 15000);
            QTest::qWait(200);
        }
        qInstallMessageHandler(previousHandler);
        capturedInfo = nullptr;
        previousHandler = nullptr;

        const QString all = messages.join(QLatin1Char('\n'));
        QVERIFY(!all.contains(QStringLiteral("quiet message")));
        QVERIFY2(all.contains(QStringLiteral("Plugin sandbox console warning: logged %1 message")), qPrintable(all));
    }
};

MP_PLUGIN_TEST_MAIN(TestPluginPage)
#include "tst_plugin_page.moc"
