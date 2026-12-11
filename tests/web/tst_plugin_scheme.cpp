// Tests the scheme mirante-plugin and PluginSchemeHandler: the entry for
// "/", files by path, MIME types, failures for missing files, other hosts,
// other methods and encoded ".." paths, the API scripts and the style kit
// under /_mirante/, the content security policy on every reply, a page's
// fetch() of its own files, and module scripts as Vite builds them. The
// handler is installed alone, in a profile without the plugin interceptor,
// so its own checks are what is tested.
#include "web/PluginScheme.h"
#include "web/PluginTheme.h"

#include "../support/PluginTestMain.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QPalette>
#include <QEventLoop>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QWebEnginePage>
#include <QWebEngineProfile>

#include <memory>

using namespace mirantepages;

namespace {

const QString kId = QStringLiteral("scheme-test");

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

// Fetches path from the page and waits for the answer: ok, the status, the
// content type, the policy header and the body, or ok false with the error
// when fetch() rejects. bodyEnded is false when the body did not end within
// two seconds, as with every failed job in Qt 6.10: fetch() gets a status
// such as 404, and a body that never ends.
QVariantMap fetchFrom(QWebEnginePage *page, const QString &path, const QString &method = QStringLiteral("GET"))
{
    evaluate(page, QStringLiteral("window.probe = null;"
                                  "fetch('%1', {method: '%2'}).then(async (r) => {"
                                  "  const timeout = new Promise((resolve) => setTimeout(() => resolve(null), 2000));"
                                  "  const body = await Promise.race([r.text(), timeout]);"
                                  "  window.probe = {ok: true, status: r.status,"
                                  "    type: r.headers.get('content-type'),"
                                  "    csp: r.headers.get('content-security-policy'),"
                                  "    bodyEnded: body !== null, body: body};"
                                  "}).catch((e) => { window.probe = {ok: false, error: String(e)}; });"
                                  "true;")
                       .arg(path, method));
    QVariant probe;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 15000) {
        probe = evaluate(page, QStringLiteral("window.probe"));
        if (probe.isValid() && !probe.isNull())
            break;
        QTest::qWait(50);
    }
    return probe.toMap();
}

// Whether a fetch got a whole reply with status 200.
bool served(const QVariantMap &reply)
{
    return reply.value(QStringLiteral("ok")).toBool() && reply.value(QStringLiteral("status")).toInt() == 200
        && reply.value(QStringLiteral("bodyEnded")).toBool();
}

// The status fetch() gave a failed job, or 0 when it rejected or there was
// no answer.
int failedStatus(const QVariantMap &reply)
{
    return reply.value(QStringLiteral("ok")).toBool() ? reply.value(QStringLiteral("status")).toInt() : 0;
}

QString describe(const QVariantMap &reply)
{
    QStringList parts;
    for (auto it = reply.cbegin(); it != reply.cend(); ++it)
        parts << it.key() + QLatin1Char('=') + it.value().toString().left(80);
    return parts.join(QStringLiteral(", "));
}

} // namespace

class TestPluginScheme : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QWebEngineProfile> profile;
    PluginSchemeHandler *handler = nullptr;
    // What the handler serves; tests change it.
    PluginSnapshotPtr current;
    int asked = 0;

    PluginSnapshotPtr schemeSnapshot()
    {
        auto snapshot = std::make_shared<PluginSnapshot>(*mpPluginTestSnapshot(dataDir(QStringLiteral("scheme")), kId));
        // One file per known type, and three unknown ones.
        const QStringList names = {QStringLiteral("t.html"), QStringLiteral("t.js"),   QStringLiteral("t.mjs"),
                                   QStringLiteral("t.css"),  QStringLiteral("t.json"), QStringLiteral("t.svg"),
                                   QStringLiteral("t.png"),  QStringLiteral("t.jpg"),  QStringLiteral("t.jpeg"),
                                   QStringLiteral("t.gif"),  QStringLiteral("t.webp"), QStringLiteral("t.ico"),
                                   QStringLiteral("t.woff"), QStringLiteral("t.woff2"), QStringLiteral("t.ttf"),
                                   QStringLiteral("T.TXT"),  QStringLiteral("t.wasm"), QStringLiteral("noext"),
                                   QStringLiteral("t.tar.gz")};
        for (const QString &name : names)
            snapshot->files[name] = "x";
        // A name an archive could never hold: the folder is reserved even so.
        snapshot->files[QStringLiteral("_mirante/other.js")] = "reserved";
        return snapshot;
    }

    // A page showing the entry, from which fetch() asks for paths.
    std::unique_ptr<QWebEnginePage> entryPage()
    {
        auto page = std::make_unique<QWebEnginePage>(profile.get());
        if (!load(page.get(), pluginUrl(QString())))
            return nullptr;
        return page;
    }

private slots:
    void initTestCase()
    {
        profile = std::make_unique<QWebEngineProfile>();
        profile->setHttpCacheType(QWebEngineProfile::NoCache);
        handler = new PluginSchemeHandler(
            kId,
            [this] {
                ++asked;
                return current;
            },
            profile.get());
        handler->setApiScript("// the api script");
        handler->setUiStyleSheet(".mp {}");
        profile->installUrlSchemeHandler(QByteArray(plugins::kScheme), handler);
    }

    void init() { current = schemeSnapshot(); }

    void cleanupTestCase() { profile.reset(); }

    void policyIsTheSandboxTable()
    {
        QCOMPARE(plugins::contentSecurityPolicy(),
                 QByteArray("default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
                            "img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; "
                            "frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'; "
                            "webrtc 'block'"));
    }

    // "/" and no path at all give the manifest's entry, whose script
    // fetches a file of the plugin. The page is a secure context with the
    // plugin's own origin.
    void entryForRoot()
    {
        QWebEnginePage page(profile.get());
        QVERIFY(load(&page, pluginUrl(QString())));
        QCOMPARE(evaluate(&page, QStringLiteral("document.getElementById('heading').textContent")).toString(),
                 QStringLiteral("Entry page"));
        QTRY_COMPARE_WITH_TIMEOUT(page.title(), QStringLiteral("fetched hello"), 15000);
        QCOMPARE(evaluate(&page, QStringLiteral("window.isSecureContext")).toBool(), true);
        QCOMPARE(evaluate(&page, QStringLiteral("location.origin")).toString(),
                 QStringLiteral("mirante-plugin://") + kId);

        QWebEnginePage bare(profile.get());
        QVERIFY(load(&bare, QUrl(QStringLiteral("mirante-plugin://") + kId)));
        QCOMPARE(evaluate(&bare, QStringLiteral("document.getElementById('heading').textContent")).toString(),
                 QStringLiteral("Entry page"));
    }

    void filesByPath()
    {
        auto page = entryPage();
        QVERIFY(page);
        QVariantMap reply = fetchFrom(page.get(), QStringLiteral("/sub/page.txt"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("in a folder\n"));

        reply = fetchFrom(page.get(), QStringLiteral("a%20b.txt"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("with a space\n"));

        // A query and a fragment are not part of the key.
        reply = fetchFrom(page.get(), QStringLiteral("strings.json?v=2#top"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("{\"greeting\": \"hello\"}\n"));
    }

    void mimeTypes_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("type");
        QTest::newRow("html") << "t.html" << "text/html";
        QTest::newRow("js") << "t.js" << "text/javascript";
        QTest::newRow("mjs") << "t.mjs" << "text/javascript";
        QTest::newRow("css") << "t.css" << "text/css";
        QTest::newRow("json") << "t.json" << "application/json";
        QTest::newRow("svg") << "t.svg" << "image/svg+xml";
        QTest::newRow("png") << "t.png" << "image/png";
        QTest::newRow("jpg") << "t.jpg" << "image/jpeg";
        QTest::newRow("jpeg") << "t.jpeg" << "image/jpeg";
        QTest::newRow("gif") << "t.gif" << "image/gif";
        QTest::newRow("webp") << "t.webp" << "image/webp";
        QTest::newRow("ico") << "t.ico" << "image/x-icon";
        QTest::newRow("woff") << "t.woff" << "font/woff";
        QTest::newRow("woff2") << "t.woff2" << "font/woff2";
        QTest::newRow("ttf") << "t.ttf" << "font/ttf";
        QTest::newRow("upper case") << "T.TXT" << "text/plain";
        // WebAssembly is not served as such: the policy does not allow it.
        QTest::newRow("wasm") << "t.wasm" << "application/octet-stream";
        QTest::newRow("no extension") << "noext" << "application/octet-stream";
        QTest::newRow("last extension") << "t.tar.gz" << "application/octet-stream";
    }

    void mimeTypes()
    {
        QFETCH(QString, path);
        QFETCH(QString, type);
        auto page = entryPage();
        QVERIFY(page);
        const QVariantMap reply = fetchFrom(page.get(), path);
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        // Chromium may add a charset to text types.
        const QString got = reply.value(QStringLiteral("type")).toString();
        QVERIFY2(got == type || got.startsWith(type + QLatin1Char(';')), qPrintable(got));
    }

    void policyOnEveryReply_data()
    {
        QTest::addColumn<QString>("path");
        QTest::newRow("entry") << "";
        QTest::newRow("html") << "index.html";
        QTest::newRow("script") << "app.js";
        QTest::newRow("json") << "strings.json";
        QTest::newRow("unknown type") << "noext";
        QTest::newRow("api") << "_mirante/api.js";
        QTest::newRow("web channel") << "_mirante/qwebchannel.js";
        QTest::newRow("theme") << "_mirante/theme-1.css";
        QTest::newRow("components") << "_mirante/ui-1.css";
    }

    void policyOnEveryReply()
    {
        QFETCH(QString, path);
        auto page = entryPage();
        QVERIFY(page);
        const QVariantMap reply = fetchFrom(page.get(), QLatin1Char('/') + path);
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QCOMPARE(reply.value(QStringLiteral("csp")).toString().toUtf8(), plugins::contentSecurityPolicy());
    }

    void apiScripts()
    {
        auto page = entryPage();
        QVERIFY(page);
        QVariantMap reply = fetchFrom(page.get(), QStringLiteral("/_mirante/api.js"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("// the api script"));

        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/qwebchannel.js"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QVERIFY(reply.value(QStringLiteral("body")).toString().contains(QStringLiteral("QWebChannel")));

        // The folder is the app's: a file of the snapshot there is not served.
        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/other.js"));
        QCOMPARE(failedStatus(reply), 404);

        handler->setApiScript("// changed");
        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/api.js"));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("// changed"));
        handler->setApiScript("// the api script");
    }

    // theme-1.css is made from the application's palette at each request;
    // ui-1.css is what the profiles set, and missing when they set nothing.
    void styleKit()
    {
        auto page = entryPage();
        QVERIFY(page);
        QVariantMap reply = fetchFrom(page.get(), QStringLiteral("/_mirante/theme-1.css"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QVERIFY(reply.value(QStringLiteral("type")).toString().startsWith(QStringLiteral("text/css")));
        QCOMPARE(reply.value(QStringLiteral("body")).toString().toUtf8(), plugins::themeStyleSheet());

        const QPalette original = QApplication::palette();
        QPalette dark = original;
        dark.setColor(QPalette::Window, QColor(0x10, 0x10, 0x10));
        dark.setColor(QPalette::Highlight, QColor(0x12, 0x34, 0x56));
        QApplication::setPalette(dark);
        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/theme-1.css?load=1"));
        QApplication::setPalette(original);
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        const QString body = reply.value(QStringLiteral("body")).toString();
        QVERIFY(body.contains(QStringLiteral("color-scheme: dark;")));
        QVERIFY(body.contains(QStringLiteral("--mp-highlight: #123456;")));

        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/ui-1.css"));
        QVERIFY2(served(reply), qPrintable(describe(reply)));
        QVERIFY(reply.value(QStringLiteral("type")).toString().startsWith(QStringLiteral("text/css")));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral(".mp {}"));

        handler->setUiStyleSheet({});
        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/ui-1.css"));
        QCOMPARE(failedStatus(reply), 404);
        handler->setUiStyleSheet(".mp {}");

        // Only version 1 exists.
        reply = fetchFrom(page.get(), QStringLiteral("/_mirante/ui-2.css"));
        QCOMPARE(failedStatus(reply), 404);
    }

    void missingAndEncodedPaths_data()
    {
        QTest::addColumn<QString>("path");
        QTest::newRow("missing") << "/missing.txt";
        QTest::newRow("folder") << "/sub";
        QTest::newRow("folder with slash") << "/sub/";
        QTest::newRow("encoded slash and dots") << "/%2f..%2fsecret.txt";
        QTest::newRow("encoded dots in a folder") << "/sub/%2e%2e%2fsecret.txt";
        QTest::newRow("backslash") << "/sub%5c..%5csecret.txt";
        QTest::newRow("empty part") << "/sub//page.txt";
    }

    // A path is only a key: nothing is normalised, so these miss, though
    // secret.txt and sub/page.txt exist.
    void missingAndEncodedPaths()
    {
        QFETCH(QString, path);
        auto page = entryPage();
        QVERIFY(page);
        const QVariantMap reply = fetchFrom(page.get(), path);
        QCOMPARE(failedStatus(reply), 404);
    }

    // Recorded: in Qt 6.10 fetch() gets the status of a failed job, but its
    // body never ends, so a plugin that reads the body of a missing file
    // waits forever. A Qt that fixes this shows here.
    void failedBodyEnds()
    {
        auto page = entryPage();
        QVERIFY(page);
        const QVariantMap reply = fetchFrom(page.get(), QStringLiteral("/missing.txt"));
        QCOMPARE(failedStatus(reply), 404);
        qInfo("A failed job's body %s for fetch().",
              reply.value(QStringLiteral("bodyEnded")).toBool() ? "ends" : "never ends");
    }

    void missingFileFailsTheLoad()
    {
        QWebEnginePage page(profile.get());
        QVERIFY(!load(&page, pluginUrl(QStringLiteral("missing.html"))));
    }

    // Another plugin's host fails in this plugin's handler, though the files
    // exist.
    void otherHostFails()
    {
        QWebEnginePage page(profile.get());
        QVERIFY(!load(&page, pluginUrl(QStringLiteral("index.html"), QStringLiteral("other-plugin"))));
        QVERIFY(!load(&page, pluginUrl(QString(), QStringLiteral("scheme-test.other"))));
    }

    void onlyGet()
    {
        auto page = entryPage();
        QVERIFY(page);
        QVERIFY(served(fetchFrom(page.get(), QStringLiteral("/strings.json"), QStringLiteral("GET"))));
        // UrlInvalid, which fetch() sees as 400.
        QCOMPARE(failedStatus(fetchFrom(page.get(), QStringLiteral("/strings.json"), QStringLiteral("POST"))), 400);
    }

    // Each request asks for the snapshot, so a new one is served at once,
    // and nothing is served when the plugin stops running.
    void currentSnapshot()
    {
        auto page = entryPage();
        QVERIFY(page);
        auto changed = std::make_shared<PluginSnapshot>(*current);
        changed->files[QStringLiteral("strings.json")] = "{\"greeting\": \"changed\"}";
        current = changed;
        const int before = asked;
        QVariantMap reply = fetchFrom(page.get(), QStringLiteral("/strings.json"));
        QCOMPARE(reply.value(QStringLiteral("body")).toString(), QStringLiteral("{\"greeting\": \"changed\"}"));
        QVERIFY(asked > before);

        current = nullptr;
        QCOMPARE(failedStatus(fetchFrom(page.get(), QStringLiteral("/strings.json"))), 404);
        QCOMPARE(failedStatus(fetchFrom(page.get(), QStringLiteral("/_mirante/api.js"))), 404);
        QWebEnginePage other(profile.get());
        QVERIFY(!load(&other, pluginUrl(QString())));
    }

    // Vite builds module scripts with crossorigin, absolute paths, a
    // modulepreload link, a stylesheet and dynamic imports. They load
    // without CorsEnabled.
    void viteModulesLoad()
    {
        current = mpPluginTestSnapshot(dataDir(QStringLiteral("vite")), kId);
        QWebEnginePage page(profile.get());
        QVERIFY(load(&page, pluginUrl(QString())));
        QTRY_COMPARE_WITH_TIMEOUT(page.title(), QStringLiteral("module loaded lazy"), 15000);
        QCOMPARE(evaluate(&page, QStringLiteral("getComputedStyle(document.getElementById('app')).color")).toString(),
                 QStringLiteral("rgb(1, 2, 3)"));
    }
};

MP_PLUGIN_TEST_MAIN(TestPluginScheme)
#include "tst_plugin_scheme.moc"
