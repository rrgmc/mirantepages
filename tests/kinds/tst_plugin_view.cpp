// Tests PluginView and PluginBridge with the bridge-probe plugin, whose page
// runs the API calls the test asks for: load shows the page and finishes
// once; unload drops it; a plugin that stops running shows its placeholder,
// and one that runs again loads; installing a new version reloads a shown
// tab and unloads a hidden one; reload reads a debugging folder again;
// data.set reaches the context with pluginVersion, calls noteUsed(), and is
// refused while the item cannot change or when too large; a config change
// from outside reaches the page and its own write does not; app.info; the
// version bar; the placeholders for turned off, still reading, not
// installed and a refused plugin; setTitle, openInBrowser and openHere;
// refusals with their codes; the rate limit; and Inspect. Phase 2: fetch
// with each responseType against a local HTTP server, under a test
// FetchPolicy for plain http; secrets over FakeSecretStore; the permission
// check; unavailable without the services; and requests dropped with the
// page. The style kit: one themeChanged per change of the application's
// palette, none once closed, and api.js loading theme-1.css again. The tabs
// of the tab group: tabs.list, one tabsChanged for several changes and none
// for the same list, and nothing without the permission or a tab group. The
// accounts that plugins share: fetch with an owner's token that the page
// never sees, noAccount, the list and its event, and asking for an account.
//
// Plugins are debugging folders or files packed in a temporary folder, from
// a copy of tests/data/plugins/bridge-probe.
#include "core/DeviceSettings.h"
#include "core/Entities.h"
#include "kinds/plugin/PluginBridge.h"
#include "kinds/plugin/PluginPlaceholder.h"
#include "kinds/plugin/PluginServices.h"
#include "kinds/plugin/PluginView.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginPacker.h"
#include "web/PluginAccounts.h"
#include "web/PluginNetwork.h"
#include "web/PluginPage.h"
#include "web/PluginProfiles.h"
#include "web/PluginSecrets.h"

#include "../support/FakeSecretStore.h"
#include "../support/PluginTestMain.h"
#include "FakeItemContext.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

#include <functional>
#include <memory>

using namespace mirantepages;

namespace {

// Generous, for CI without a GPU.
constexpr int kTimeout = 20000;

const QString kId = QStringLiteral("bridge-probe");

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

bool copyDir(const QString &from, const QString &to)
{
    QDirIterator it(from, QDir::Files);
    if (!QDir().mkpath(to))
        return false;
    while (it.hasNext()) {
        it.next();
        if (!QFile::copy(it.filePath(), to + QLatin1Char('/') + it.fileName()))
            return false;
    }
    return true;
}

// Changes the version in a plugin folder's manifest.
bool setVersion(const QString &dir, const QString &version)
{
    QFile file(dir + QStringLiteral("/manifest.json"));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonObject manifest = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    manifest.insert(QStringLiteral("version"), version);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(manifest).toJson());
    return true;
}

WorkspacePlugin listed(const QString &version, const QString &name = QStringLiteral("Bridge Probe"),
                       const QString &updateUrl = {})
{
    WorkspacePlugin plugin;
    plugin.id = kId;
    plugin.name = name;
    plugin.version = version;
    plugin.updateUrl = updateUrl;
    return plugin;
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
    QTimer::singleShot(kTimeout, &loop, &QEventLoop::quit);
    if (!done)
        loop.exec();
    return result;
}

// The script's value once it is a text that is not empty; empty after the
// timeout.
QString waitText(QWebEnginePage *page, const QString &script, int timeout = kTimeout)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeout) {
        const QVariant value = evaluate(page, script);
        if (value.typeId() == QMetaType::QString && !value.toString().isEmpty())
            return value.toString();
        QTest::qWait(50);
    }
    return {};
}

// Whether the probe connected to the app.
bool waitReady(QWebEnginePage *page)
{
    return waitText(page, QStringLiteral("window.probe && probe.ready ? 'yes' : ''")) == QLatin1String("yes");
}

// Runs a call of the probe, such as run('k', 'data.set', {…}), and gives
// its outcome.
QJsonObject run(QWebEnginePage *page, const QString &key, const QString &call)
{
    evaluate(page, call);
    const QString text = waitText(page, QStringLiteral("window.probe && probe.results['%1'] || ''").arg(key));
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

QJsonObject info(QWebEnginePage *page)
{
    return QJsonDocument::fromJson(waitText(page, QStringLiteral("window.probe && probe.info || ''")).toUtf8())
        .object();
}

int eventCount(QWebEnginePage *page)
{
    return evaluate(page, QStringLiteral("window.probe ? probe.events.length : -1")).toInt();
}

// The page the view shows, once the pages it dropped are gone.
PluginPage *onlyPage(PluginView &view)
{
    const QList<PluginPage *> pages = view.findChildren<PluginPage *>();
    return pages.size() == 1 ? pages.first() : nullptr;
}

QJsonObject failed(const QString &code)
{
    return {{QStringLiteral("ok"), false}, {QStringLiteral("code"), code}, {QStringLiteral("isError"), true}};
}

QJsonObject succeeded(const QJsonValue &value = QJsonValue::Null)
{
    return {{QStringLiteral("ok"), true}, {QStringLiteral("value"), value}};
}

QJsonObject probeConfig(const QJsonObject &more = {})
{
    QJsonObject config = more;
    config.insert(QStringLiteral("plugin"), kId);
    return config;
}

// Removes a key from a plugin folder's manifest.
bool removeFromManifest(const QString &dir, const QString &key)
{
    QFile file(dir + QStringLiteral("/manifest.json"));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonObject manifest = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    if (!manifest.contains(key))
        return false;
    manifest.remove(key);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(manifest).toJson());
    return true;
}

// bridge-probe's snapshot, with the hosts and permissions its manifest
// asks for, since mpPluginTestSnapshot() reads no manifest.
PluginSnapshotPtr probeSnapshot(const QStringList &permissions)
{
    const PluginSnapshotPtr read = mpPluginTestSnapshot(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), kId);
    auto snapshot = std::make_shared<PluginSnapshot>(*read);
    snapshot->manifest.hosts = {QStringLiteral("127.0.0.1")};
    snapshot->manifest.permissions = permissions;
    return snapshot;
}

QJsonArray allBytes()
{
    QJsonArray bytes;
    for (int i = 0; i < 256; ++i)
        bytes.append(i);
    return bytes;
}

QByteArray allBytesRaw()
{
    QByteArray bytes;
    for (int i = 0; i < 256; ++i)
        bytes.append(char(i));
    return bytes;
}

// Adapted from tests/web/tst_plugin_network.cpp: a small HTTP/1.1 server
// on 127.0.0.1 alone, the probe's only host. It reads each request, records
// it, and hands it to handler, which answers now, later, or never. Without a
// handler it answers 200 "ok".
using Headers = QList<std::pair<QByteArray, QByteArray>>;

struct Received {
    QByteArray method;
    QByteArray path;
    Headers headers;
    QByteArray body;
    QPointer<QTcpSocket> socket;   // null once the connection closed

    QByteArray header(const QByteArray &name) const
    {
        for (const auto &[key, value] : headers) {
            if (key.compare(name, Qt::CaseInsensitive) == 0)
                return value;
        }
        return {};
    }
};

// Writes an answer and closes the connection.
void respond(QTcpSocket *socket, int status, const Headers &headers = {}, const QByteArray &body = {})
{
    if (!socket)
        return;
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + " Status\r\n";
    for (const auto &[name, value] : headers)
        out += name + ": " + value + "\r\n";
    out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    out += "Connection: close\r\n\r\n";
    out += body;
    socket->write(out);
    socket->disconnectFromHost();
}

class HttpServer : public QObject {
public:
    HttpServer()
    {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        // Only the loopback address: listening on every interface could
        // bring up the system firewall's question.
        if (!server.listen(QHostAddress::LocalHost, 0))
            qFatal("cannot listen: %s", qPrintable(server.errorString()));
    }

    int port() const { return server.serverPort(); }
    QString url(const QString &path) const { return QStringLiteral("http://127.0.0.1:%1%2").arg(port()).arg(path); }

    std::function<void(const Received &)> handler;
    QList<Received> received;

private:
    void read(QTcpSocket *socket)
    {
        QByteArray &buffer = buffers[socket];
        buffer += socket->readAll();
        for (;;) {
            const qsizetype end = buffer.indexOf("\r\n\r\n");
            if (end < 0)
                return;
            const QList<QByteArray> lines = buffer.left(end).split('\n');
            Received request;
            const QList<QByteArray> first = lines.first().trimmed().split(' ');
            if (first.size() < 2)
                qFatal("bad request line");
            request.method = first[0];
            request.path = first[1];
            qint64 length = 0;
            for (qsizetype i = 1; i < lines.size(); ++i) {
                const QByteArray line = lines[i].trimmed();
                const qsizetype colon = line.indexOf(':');
                if (colon <= 0)
                    continue;
                const QByteArray name = line.left(colon);
                const QByteArray value = line.mid(colon + 1).trimmed();
                request.headers.append({name, value});
                if (name.compare("Content-Length", Qt::CaseInsensitive) == 0)
                    length = value.toLongLong();
            }
            if (buffer.size() < end + 4 + length)
                return;
            request.body = buffer.mid(end + 4, length);
            buffer.remove(0, end + 4 + length);
            request.socket = socket;
            received.append(request);
            if (handler)
                handler(request);
            else
                respond(socket, 200, {}, "ok");
        }
    }

    QTcpServer server;
    QHash<QTcpSocket *, QByteArray> buffers;
};

} // namespace

class TestPluginView : public QObject {
    Q_OBJECT

    // A library on a temporary settings file, its profiles, and what the
    // views asked of MainWindow. Made for each test.
    struct Fixture {
        QTemporaryDir dir;
        DeviceSettings settings{dir.filePath(QStringLiteral("settings.ini"))};
        PluginLibrary library{dir.filePath(QStringLiteral("web/plugins.d")), settings, appVersion()};
        PluginProfiles profiles{[this](const QString &id) { return library.served(id); }};
        int pluginsShown = 0;
        int settingsShown = 0;
        QList<QUrl> untrusted;
        // fetch reaches the local server alone; secrets stay in memory.
        HttpServer server;
        PluginNetwork network{QStringLiteral("MirantePagesTest/1.0"),
                              plugins::FetchPolicy{QStringLiteral("http"), server.port()}};
        FakeSecretStore store;
        PluginSecrets secrets{store, settings};
        PluginAccounts accounts{secrets, settings};
        // What accounts.request asked for, and how to answer it.
        QList<AccountRequest> accountRequests;
        std::function<void(bool)> answerAccount;
        bool accountDialogShows = true;

        // Without the network and the secrets, as in phase 1.
        PluginServices services()
        {
            return PluginServices{&library, &profiles, [this] { ++pluginsShown; }, [this] { ++settingsShown; },
                                  [this](const QUrl &url) { untrusted << url; }};
        }

        PluginServices fullServices()
        {
            PluginServices all = services();
            all.network = &network;
            all.secrets = &secrets;
            all.accounts = &accounts;
            all.requestAccount = [this](const AccountRequest &request, std::function<void(bool)> done) {
                accountRequests << request;
                answerAccount = std::move(done);
                return accountDialogShows;
            };
            return all;
        }

        // A copy of bridge-probe under the temporary folder.
        QString probeCopy(const QString &name = QStringLiteral("probe"))
        {
            const QString target = dir.filePath(name);
            return copyDir(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), target) ? target : QString();
        }

        // Debugging folders need developer mode (decision 0079).
        Fixture() { library.setDeveloperMode(true); }

        // Plugins on, and read.
        bool enable()
        {
            library.setEnabled(true);
            QElapsedTimer timer;
            timer.start();
            while (library.isReading() && timer.elapsed() < kTimeout)
                QTest::qWait(20);
            return !library.isReading();
        }

        // Packs folder and installs it; an error, empty on success.
        QString install(const QString &folder, const QString &fileName)
        {
            const QString file = dir.filePath(fileName);
            if (QString error = plugins::pack(folder, file, appVersion()); !error.isEmpty())
                return error;
            return library.install(library.check(file));
        }
    };

    std::unique_ptr<Fixture> f;

    // bridge-probe from a debugging folder, plugins on.
    QString addProbe()
    {
        const QString folder = f->probeCopy();
        if (folder.isEmpty() || !f->enable() || !f->library.addDebugFolder(folder).isEmpty())
            return {};
        return f->library.debugFolders().value(0);
    }

    // Loads view; its page, once the probe connected.
    PluginPage *loadPage(PluginView &view)
    {
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        return page && waitReady(page) ? page : nullptr;
    }

    QString fetchCall(const QString &key, const QString &path, const QString &options = QStringLiteral("{}"))
    {
        return QStringLiteral("fetchProbe('%1', '%2', %3)").arg(key, f->server.url(path), options);
    }

    // The outcome of the probe's fetch of path on the local server, kept
    // under path.
    QJsonObject fetchOutcome(PluginPage *page, const QString &path, const QString &options = QStringLiteral("{}"))
    {
        return run(page, path, fetchCall(path, path, options));
    }

    // Keeps an account for the local server.
    void addAccount(const QString &name, const QString &token, const QStringList &owners = {},
                    const QString &header = {}, const QString &host = QStringLiteral("127.0.0.1"))
    {
        PluginAccount account;
        account.name = name;
        account.host = host;
        account.owners = owners;
        account.header = header;
        QString error = QStringLiteral("none");
        f->accounts.save(QStringLiteral("ws-1"), account, token, this, [&](const QString &e) { error = e; });
        QTRY_COMPARE(error, QString());
    }

private slots:
    void init()
    {
        f = std::make_unique<Fixture>();
        f->secrets.setWorkspace(QStringLiteral("ws-1"));
    }

    void cleanup()
    {
        // Pages dropped with deleteLater() go before their profiles.
        QTest::qWait(0);
        f.reset();
    }

    void loadShowsThePageAndFinishesOnce()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        QVERIFY(view.isHeavy());
        QVERIFY(!view.isLoaded());
        QVERIFY(view.currentUrl().isEmpty());

        QSignalSpy finished(&view, &ItemView::loadFinished);
        QSignalSpy loaded(&view, &ItemView::loadedChanged);
        view.load();
        QVERIFY(view.isLoaded());
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), true);
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(page);
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);
        QVERIFY(waitReady(page));
        QCOMPARE(page->url(), QUrl(QStringLiteral("mirante-plugin://bridge-probe/")));
        QTest::qWait(200);
        QCOMPARE(finished.count(), 1);

        // Loading what is loaded finishes at once, without a second page.
        view.load();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, kTimeout);
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(view.findChildren<PluginPage *>().size(), 1);
    }

    void unloadDropsThePage()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));

        QSignalSpy loaded(&view, &ItemView::loadedChanged);
        view.unload();
        QVERIFY(!view.isLoaded());
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), false);
        QTRY_VERIFY_WITH_TIMEOUT(!view.findChild<PluginPage *>(), kTimeout);

        // Loads again when asked.
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
    }

    void stoppingShowsThePlaceholderAndRunningLoadsAgain()
    {
        const QString folder = addProbe();
        QVERIFY(!folder.isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));

        QSignalSpy loaded(&view, &ItemView::loadedChanged);
        f->library.removeDebugFolder(folder);
        QTRY_VERIFY_WITH_TIMEOUT(!view.findChild<PluginPage *>(), kTimeout);
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QVERIFY(placeholder);
        QVERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->reason(), QStringLiteral("bridge-probe is not installed on this computer."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Plugins…"));
        // The placeholder stands for the page: the view stays loaded, but
        // holds no page, so the pool of hidden pages lets it go.
        QVERIFY(view.isLoaded());
        QVERIFY(!view.holdsPage());
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), true);

        // Shown, it loads the page as soon as the plugin runs again.
        QVERIFY(f->library.addDebugFolder(folder).isEmpty());
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(page);
        QVERIFY(!placeholder->isVisible());
        QVERIFY(view.holdsPage());
        QVERIFY(waitReady(page));
        QCOMPARE(loaded.count(), 2);
        QCOMPARE(loaded.at(1).at(0).toBool(), true);
    }

    void hiddenPlaceholderUnloadsWhenThePluginRuns()
    {
        QVERIFY(f->enable());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        QVERIFY(view.isLoaded());
        QVERIFY(!view.findChild<PluginPage *>());

        QSignalSpy loaded(&view, &ItemView::loadedChanged);
        QVERIFY(f->library.addDebugFolder(f->probeCopy()).isEmpty());
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), false);
        QVERIFY(!view.isLoaded());
        QVERIFY(!view.findChild<PluginPage *>());
    }

    void installingANewVersionReloadsAShownTab()
    {
        const QString folder = f->probeCopy();
        QVERIFY(f->enable());
        QCOMPARE(f->install(folder, QStringLiteral("v1.mpplugin")), QString());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
        QCOMPARE(info(view.findChild<PluginPage *>()).value(QStringLiteral("pluginVersion")).toString(),
                 QStringLiteral("1.0.0"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);

        QVERIFY(setVersion(folder, QStringLiteral("1.1.0")));
        QCOMPARE(f->install(folder, QStringLiteral("v2.mpplugin")), QString());
        QTRY_VERIFY_WITH_TIMEOUT(onlyPage(view), kTimeout);
        PluginPage *page = onlyPage(view);
        QVERIFY(waitReady(page));
        QCOMPARE(info(page).value(QStringLiteral("pluginVersion")).toString(), QStringLiteral("1.1.0"));
        QVERIFY(view.isLoaded());
        // Nobody waits for that load.
        QTest::qWait(200);
        QCOMPARE(finished.count(), 1);
    }

    void installingANewVersionUnloadsAHiddenTab()
    {
        const QString folder = f->probeCopy();
        QVERIFY(f->enable());
        QCOMPARE(f->install(folder, QStringLiteral("v1.mpplugin")), QString());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);

        QSignalSpy loaded(&view, &ItemView::loadedChanged);
        QVERIFY(setVersion(folder, QStringLiteral("1.1.0")));
        QCOMPARE(f->install(folder, QStringLiteral("v2.mpplugin")), QString());
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), false);
        QVERIFY(!view.isLoaded());
        QTRY_VERIFY_WITH_TIMEOUT(!view.findChild<PluginPage *>(), kTimeout);

        // Showing the tab loads the new version.
        view.show();
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
        QCOMPARE(info(view.findChild<PluginPage *>()).value(QStringLiteral("pluginVersion")).toString(),
                 QStringLiteral("1.1.0"));
    }

    void reloadReadsADebuggingFolderAgain()
    {
        const QString folder = addProbe();
        QVERIFY(!folder.isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));

        QVERIFY(setVersion(folder, QStringLiteral("1.0.1")));
        view.reload();
        QTRY_VERIFY_WITH_TIMEOUT(onlyPage(view), kTimeout);
        PluginPage *page = onlyPage(view);
        QVERIFY(waitReady(page));
        QCOMPARE(info(page).value(QStringLiteral("pluginVersion")).toString(), QStringLiteral("1.0.1"));
    }

    void dataSetUpdatesTheItem()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig({{QStringLiteral("data"), QJsonObject{{QStringLiteral("count"), 1}}}}));
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));
        QSignalSpy used(&f->library, &PluginLibrary::used);

        QCOMPARE(run(page, QStringLiteral("get"), QStringLiteral("run('get', 'data.get')")),
                 succeeded(QJsonObject{{QStringLiteral("count"), 1}}));
        QCOMPARE(run(page, QStringLiteral("set"), QStringLiteral("run('set', 'data.set', {count: 3, tags: ['a']})")),
                 succeeded());
        QCOMPARE(context.updates.size(), 1);
        const QJsonObject data{{QStringLiteral("count"), 3}, {QStringLiteral("tags"), QJsonArray{QStringLiteral("a")}}};
        QCOMPARE(context.stored.value(QStringLiteral("data")).toObject(), data);
        QCOMPARE(context.stored.value(QStringLiteral("pluginVersion")).toString(), QStringLiteral("1.0.0"));
        QCOMPARE(context.stored.value(QStringLiteral("plugin")).toString(), kId);
        QCOMPARE(used.count(), 1);
        QCOMPARE(used.at(0).at(0).toString(), kId);
        QCOMPARE(run(page, QStringLiteral("get2"), QStringLiteral("run('get2', 'data.get')")), succeeded(data));

        // Not an object.
        QCOMPARE(run(page, QStringLiteral("array"), QStringLiteral("run('array', 'data.set', [1, 2])")),
                 failed(QStringLiteral("badRequest")));
        // Over 256 KB as JSON.
        QCOMPARE(run(page, QStringLiteral("big"),
                     QStringLiteral("run('big', 'data.set', {text: 'x'.repeat(256 * 1024)})")),
                 failed(QStringLiteral("tooLarge")));
        QCOMPARE(context.updates.size(), 1);
        QCOMPARE(used.count(), 1);
    }

    void dataSetIsUnavailableWhileTheItemCannotChange()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        context.canUpdate = false;
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));
        QSignalSpy used(&f->library, &PluginLibrary::used);

        QCOMPARE(run(page, QStringLiteral("set"), QStringLiteral("run('set', 'data.set', {count: 3})")),
                 failed(QStringLiteral("unavailable")));
        QVERIFY(context.updates.isEmpty());
        QVERIFY(!context.stored.contains(QStringLiteral("data")));
        QCOMPARE(used.count(), 0);
    }

    void outsideChangesReachThePageButItsOwnWriteDoesNot()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));
        QCOMPARE(eventCount(page), 0);

        // As from another computer.
        context.stored.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("x"), 1}});
        view.configChanged();
        QTRY_COMPARE_WITH_TIMEOUT(eventCount(page), 1, kTimeout);
        QCOMPARE(evaluate(page, QStringLiteral("probe.events[0]")).toString(), QStringLiteral(R"({"x":1})"));

        // The page's own write, which the model reports back.
        QCOMPARE(run(page, QStringLiteral("set"), QStringLiteral("run('set', 'data.set', {y: 2})")), succeeded());
        view.configChanged();
        // Another view key alone, with the same data.
        context.stored.insert(QStringLiteral("pluginVersion"), QStringLiteral("1.0.0"));
        view.configChanged();
        QTest::qWait(300);
        QCOMPARE(eventCount(page), 1);

        // Back to what another computer wrote before: still news to the page.
        context.stored.insert(QStringLiteral("data"), QJsonObject{{QStringLiteral("x"), 1}});
        view.configChanged();
        QTRY_COMPARE_WITH_TIMEOUT(eventCount(page), 2, kTimeout);
    }

    void infoDescribesThePage()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext saved(probeConfig({{QStringLiteral("pluginVersion"), QStringLiteral("0.9.0")}}),
                              QStringLiteral("item-7"));
        PluginView view(saved, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));
        QCOMPARE(info(page), (QJsonObject{{QStringLiteral("pluginId"), kId},
                                          {QStringLiteral("pluginVersion"), QStringLiteral("1.0.0")},
                                          {QStringLiteral("savedByVersion"), QStringLiteral("0.9.0")},
                                          {QStringLiteral("itemId"), QStringLiteral("item-7")},
                                          {QStringLiteral("appVersion"), QStringLiteral("1.5.0")},
                                          {QStringLiteral("apiVersion"), 1}}));

        // Never saved: savedByVersion is null.
        FakeItemContext fresh(probeConfig());
        PluginView freshView(fresh, f->services());
        freshView.load();
        PluginPage *freshPage = freshView.findChild<PluginPage *>();
        QVERIFY(waitReady(freshPage));
        QVERIFY(info(freshPage).value(QStringLiteral("savedByVersion")).isNull());
    }

    void versionBarForANewerVersionInTheWorkspace()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
        auto *bar = view.findChild<QWidget *>(QStringLiteral("pluginVersionBar"));
        QVERIFY(bar);
        QVERIFY(!bar->isVisible());

        f->library.setWorkspacePlugins({listed(QStringLiteral("1.3.0"))});
        QVERIFY(bar->isVisible());
        QCOMPARE(view.findChild<QLabel *>(QStringLiteral("pluginVersionText"))->text(),
                 QStringLiteral("This workspace uses version 1.3.0. This computer has 1.0.0."));
        auto *get = view.findChild<QPushButton *>(QStringLiteral("pluginVersionGet"));
        QVERIFY(get->isVisible());
        get->click();
        QCOMPARE(context.browserOpens,
                 (QList<QList<QUrl>>{{QUrl(QStringLiteral("https://example.com/bridge-probe/"))}}));

        // Equal, older or not a version: no bar.
        for (const QString &version : {QStringLiteral("1.0.0"), QStringLiteral("0.9.0"), QStringLiteral("soon")}) {
            f->library.setWorkspacePlugins({listed(version)});
            QVERIFY2(!bar->isVisible(), qPrintable(version));
        }

        // Closed, it stays hidden until the next load.
        f->library.setWorkspacePlugins({listed(QStringLiteral("1.3.0"))});
        QVERIFY(bar->isVisible());
        view.findChild<QToolButton *>(QStringLiteral("pluginVersionClose"))->click();
        QVERIFY(!bar->isVisible());
        f->library.setWorkspacePlugins({listed(QStringLiteral("1.4.0"))});
        QVERIFY(!bar->isVisible());
        view.unload();
        view.load();
        QVERIFY(bar->isVisible());
        QCOMPARE(view.findChild<QLabel *>(QStringLiteral("pluginVersionText"))->text(),
                 QStringLiteral("This workspace uses version 1.4.0. This computer has 1.0.0."));
    }

    void turnedOffPlaceholder()
    {
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        QVERIFY(view.isLoaded());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QVERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->name(), kId);
        QCOMPARE(placeholder->reason(), QStringLiteral("Plugins are turned off in Settings."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Settings…"));
        QVERIFY(!view.holdsPage());
        placeholder->trigger();
        QCOMPARE(f->settingsShown, 1);
        QCOMPARE(f->pluginsShown, 0);
    }

    void loadingPlaceholderWhileReadingThenThePage()
    {
        const QString folder = f->probeCopy();
        QVERIFY(QDir().mkpath(f->dir.filePath(QStringLiteral("web/plugins.d"))));
        QCOMPARE(plugins::pack(folder, f->dir.filePath(QStringLiteral("web/plugins.d/bridge-probe.mpplugin")),
                               appVersion()),
                 QString());
        f->library.setEnabled(true);
        QVERIFY(f->library.isReading());

        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        QSignalSpy finished(&view, &ItemView::loadFinished);
        view.load();
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QVERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->reason(), QStringLiteral("Loading plugins…"));
        QCOMPARE(placeholder->actionText(), QString());
        QVERIFY(!view.findChild<QPushButton *>(QStringLiteral("pluginAction"))->isVisible());
        QVERIFY(view.isLoaded());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);

        // Reading ends: the shown tab loads its page itself.
        QTRY_VERIFY_WITH_TIMEOUT(view.findChild<PluginPage *>(), kTimeout);
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
        QVERIFY(!placeholder->isVisible());
    }

    void notInstalledPlaceholder()
    {
        QVERIFY(f->enable());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.show();
        view.load();
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QVERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->name(), kId);
        QCOMPARE(placeholder->reason(), QStringLiteral("bridge-probe is not installed on this computer."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Plugins…"));
        placeholder->trigger();
        QCOMPARE(f->pluginsShown, 1);

        // The workspace's list names it, with an address to get it from.
        f->library.setWorkspacePlugins(
            {listed(QStringLiteral("1.2.0"), QStringLiteral("Probe Board"), QStringLiteral("https://example.com/get"))});
        QCOMPARE(placeholder->name(), QStringLiteral("Probe Board"));
        QCOMPARE(placeholder->reason(), QStringLiteral("Probe Board is not installed on this computer."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Get New Version"));
        placeholder->trigger();
        QCOMPARE(f->untrusted, QList<QUrl>{QUrl(QStringLiteral("https://example.com/get"))});
        QVERIFY(context.browserOpens.isEmpty());

        // Without an address.
        f->library.setWorkspacePlugins({listed(QStringLiteral("1.2.0"), QStringLiteral("Probe Board"))});
        QCOMPARE(placeholder->reason(), QStringLiteral("Probe Board is not installed on this computer."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Plugins…"));
    }

    void nullLibraryShowsNotInstalled()
    {
        FakeItemContext context(probeConfig());
        PluginView view(context, PluginServices{});
        view.load();
        QVERIFY(view.isLoaded());
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QCOMPARE(placeholder->reason(), QStringLiteral("bridge-probe is not installed on this computer."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Plugins…"));
        placeholder->trigger();   // without a callback, nothing happens
    }

    void refusedPluginShowsItsReason()
    {
        QVERIFY(!addProbe().isEmpty());
        QVERIFY(f->library.addDebugFolder(f->probeCopy(QStringLiteral("probe-2"))).isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        auto *placeholder = view.findChild<PluginPlaceholder *>();
        QCOMPARE(placeholder->name(), QStringLiteral("Bridge Probe"));
        QCOMPARE(placeholder->reason(), QStringLiteral("Two debugging folders have this plugin's id."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Plugins…"));
        QVERIFY(!view.findChild<PluginPage *>());
    }

    void callsReachTheContext()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));

        QCOMPARE(run(page, QStringLiteral("title"), QStringLiteral("run('title', 'setTitle', 'Open items (4)')")),
                 succeeded());
        QCOMPARE(context.titles, QStringList{QStringLiteral("Open items (4)")});
        QCOMPARE(run(page, QStringLiteral("long"), QStringLiteral("run('long', 'setTitle', 'x'.repeat(201))")),
                 failed(QStringLiteral("badRequest")));
        QCOMPARE(run(page, QStringLiteral("number"), QStringLiteral("run('number', 'setTitle', 5)")),
                 failed(QStringLiteral("badRequest")));
        QCOMPARE(context.titles.size(), 1);

        QCOMPARE(run(page, QStringLiteral("browser"),
                     QStringLiteral("run('browser', 'openInBrowser', 'https://example.com/a')")),
                 succeeded());
        QCOMPARE(context.browserOpens, (QList<QList<QUrl>>{{QUrl(QStringLiteral("https://example.com/a"))}}));
        QCOMPARE(run(page, QStringLiteral("here"), QStringLiteral("run('here', 'openHere', 'http://example.com/b')")),
                 succeeded());
        QCOMPARE(context.temporaryTabs, QList<QUrl>{QUrl(QStringLiteral("http://example.com/b"))});

        const QStringList bad{QStringLiteral("javascript:alert(1)"), QStringLiteral("ftp://example.com/"),
                              QStringLiteral("file:///etc/hosts"), QStringLiteral("https:///nohost"),
                              QStringLiteral("not an address")};
        int n = 0;
        for (const QString &url : bad) {
            for (const QString &method : {QStringLiteral("openInBrowser"), QStringLiteral("openHere")}) {
                const QString key = QStringLiteral("bad%1").arg(++n);
                QCOMPARE(run(page, key, QStringLiteral("run('%1', '%2', '%3')").arg(key, method, url)),
                         failed(QStringLiteral("badRequest")));
            }
        }
        QCOMPARE(context.browserOpens.size(), 1);
        QCOMPARE(context.temporaryTabs.size(), 1);

        // No tab group to open a tab from, as in the Inbox's previews.
        context.addsLinks = false;
        QCOMPARE(run(page, QStringLiteral("inbox"), QStringLiteral("run('inbox', 'openHere', 'https://example.com/')")),
                 failed(QStringLiteral("unavailable")));
        QCOMPARE(context.temporaryTabs.size(), 1);
    }

    void nullServicesAreUnavailableAndAddItemsUnknown()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));

        const QStringList calls{
            QStringLiteral("run('k', 'fetch', 'https://example.com/')"),
            QStringLiteral("run('k', 'fetch', 'https://example.com/', {body: new ArrayBuffer(4)})"),
            QStringLiteral("run('k', 'secrets.get', 'token')"),
            QStringLiteral("run('k', 'secrets.set', 'token', 'x')"),
            QStringLiteral("run('k', 'secrets.remove', 'token')"),
        };
        for (const QString &call : calls)
            QCOMPARE(run(page, QStringLiteral("k"), call), failed(QStringLiteral("unavailable")));
        QCOMPARE(run(page, QStringLiteral("k"), QStringLiteral("run('k', 'addItems', 'inbox', [])")),
                 failed(QStringLiteral("unknownMethod")));
    }

    void fetchAnswersWithEachResponseType()
    {
        QVERIFY(!addProbe().isEmpty());
        f->server.handler = [](const Received &request) {
            const QByteArray path = request.path;
            if (path == "/text")
                respond(request.socket, 200, {{"Content-Type", "text/plain"}, {"X-Twice", "a"}, {"x-twice", "b"}},
                        "h\xc3\xa9llo \xff");
            else if (path == "/json")
                respond(request.socket, 200, {{"Content-Type", "application/json"}}, R"({"n":[1,2]})");
            else if (path == "/number")
                respond(request.socket, 200, {}, "42");
            else if (path == "/bom")
                respond(request.socket, 200, {}, "\xef\xbb\xbf\"x\"");
            else if (path == "/empty")
                respond(request.socket, 204);
            else if (path == "/not-json")
                respond(request.socket, 200, {}, "{not json");
            else if (path == "/bytes")
                respond(request.socket, 200, {}, allBytesRaw());
            else if (path == "/echo")
                respond(request.socket, 200, {}, request.body);
            else
                respond(request.socket, 404, {}, "missing");
        };
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);

        const auto valueOf = [](const QJsonObject &outcome) {
            return outcome.value(QStringLiteral("value")).toObject();
        };
        const QString json = QStringLiteral("{responseType: 'json'}");
        const QString arrayBuffer = QStringLiteral("{responseType: 'arrayBuffer'}");

        // text, the default: UTF-8 with a replacement character for a bad
        // byte; headers in lower case, a repeated one joined.
        const QJsonObject text = fetchOutcome(page, QStringLiteral("/text"));
        QVERIFY2(text.value(QStringLiteral("ok")).toBool(), QJsonDocument(text).toJson().constData());
        QJsonObject value = valueOf(text);
        QCOMPARE(value.value(QStringLiteral("status")).toInt(), 200);
        QCOMPARE(value.value(QStringLiteral("url")).toString(), f->server.url(QStringLiteral("/text")));
        QCOMPARE(value.value(QStringLiteral("body")).toString(), QString::fromUtf8("h\xc3\xa9llo \xef\xbf\xbd"));
        const QJsonObject headers = value.value(QStringLiteral("headers")).toObject();
        QCOMPARE(headers.value(QStringLiteral("content-type")).toString(), QStringLiteral("text/plain"));
        QCOMPARE(headers.value(QStringLiteral("x-twice")).toString(), QStringLiteral("a, b"));
        QCOMPARE(f->server.received.last().method, QByteArray("GET"));

        // An HTTP error resolves.
        value = valueOf(fetchOutcome(page, QStringLiteral("/nothing")));
        QCOMPARE(value.value(QStringLiteral("status")).toInt(), 404);
        QCOMPARE(value.value(QStringLiteral("body")).toString(), QStringLiteral("missing"));

        // json, parsed in the page, also at the top level; a byte order
        // mark is skipped; an empty body is null; text that is not JSON
        // rejects with network.
        const auto jsonBody = [&](const QString &path) {
            return valueOf(fetchOutcome(page, path, json)).value(QStringLiteral("body"));
        };
        QCOMPARE(jsonBody(QStringLiteral("/json")), QJsonValue(QJsonObject{{QStringLiteral("n"), QJsonArray{1, 2}}}));
        QCOMPARE(jsonBody(QStringLiteral("/number")), QJsonValue(42));
        QCOMPARE(jsonBody(QStringLiteral("/bom")), QJsonValue(QStringLiteral("x")));
        value = valueOf(fetchOutcome(page, QStringLiteral("/empty"), json));
        QCOMPARE(value.value(QStringLiteral("status")).toInt(), 204);
        QVERIFY(value.value(QStringLiteral("body")).isNull());
        QCOMPARE(fetchOutcome(page, QStringLiteral("/not-json"), json), failed(QStringLiteral("network")));

        // arrayBuffer: bytes 0 to 255 both ways, through base64.
        value = valueOf(fetchOutcome(page, QStringLiteral("/bytes"), arrayBuffer));
        QCOMPARE(value.value(QStringLiteral("bodyBytes")).toArray(), allBytes());
        QVERIFY(!value.contains(QStringLiteral("body")));
        const QString options = QStringLiteral("{method: 'post', bodyBytes: %1, responseType: 'arrayBuffer'}")
                                    .arg(QString::fromUtf8(QJsonDocument(allBytes()).toJson(QJsonDocument::Compact)));
        value = valueOf(fetchOutcome(page, QStringLiteral("/echo"), options));
        QCOMPARE(value.value(QStringLiteral("bodyBytes")).toArray(), allBytes());
        QCOMPARE(f->server.received.last().method, QByteArray("POST"));
        QCOMPARE(f->server.received.last().body, allBytesRaw());
        QCOMPARE(f->server.received.last().header("Content-Type"), QByteArray("application/octet-stream"));

        // A text body is sent as UTF-8, with the given headers.
        value = valueOf(fetchOutcome(page, QStringLiteral("/echo"),
                                     QStringLiteral("{method: 'PUT', body: '\\u00e9', headers: {'X-Key': 'k1'}}")));
        QCOMPARE(value.value(QStringLiteral("body")).toString(), QString::fromUtf8("\xc3\xa9"));
        QCOMPARE(f->server.received.last().body, QByteArray("\xc3\xa9"));
        QCOMPARE(f->server.received.last().header("X-Key"), QByteArray("k1"));

        // A Headers object sends its entries, and a typed array sends only
        // the bytes it views.
        value = valueOf(fetchOutcome(
            page, QStringLiteral("/echo"),
            QStringLiteral("{method: 'POST', headers: new Headers({'X-Key': 'k2'}),"
                           " body: new Uint8Array([9, 1, 2, 3, 9]).subarray(1, 4)}")));
        QCOMPARE(value.value(QStringLiteral("status")).toInt(), 200);
        QCOMPARE(f->server.received.last().header("X-Key"), QByteArray("k2"));
        QCOMPARE(f->server.received.last().body, QByteArray("\x01\x02\x03"));
        QCOMPARE(f->server.received.last().header("Content-Type"), QByteArray("application/octet-stream"));

        // So does a DataView.
        value = valueOf(fetchOutcome(page, QStringLiteral("/echo"),
                                     QStringLiteral("{method: 'POST', body: new DataView("
                                                    "new Uint8Array([7, 4, 5, 7]).buffer, 1, 2)}")));
        QCOMPARE(value.value(QStringLiteral("status")).toInt(), 200);
        QCOMPARE(f->server.received.last().body, QByteArray("\x04\x05"));
    }

    void refusedFetchesNeverReachTheServer()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        const QString port = QString::number(f->server.port());
        const QString root = f->server.url(QStringLiteral("/"));

        const QList<std::pair<QString, QString>> refused{
            // Not the policy's scheme, then not a listed host or port.
            {QStringLiteral("fetchProbe('k', 'https://127.0.0.1:%1/')").arg(port), QStringLiteral("badRequest")},
            {QStringLiteral("fetchProbe('k', 'http://example.com:%1/')").arg(port), QStringLiteral("hostNotAllowed")},
            {QStringLiteral("fetchProbe('k', 'http://127.0.0.1:1/')"), QStringLiteral("hostNotAllowed")},
            {QStringLiteral("fetchProbe('k', '%1', {headers: {Cookie: '1'}})").arg(root), QStringLiteral("badRequest")},
            {QStringLiteral("fetchProbe('k', '%1', {body: 'x'})").arg(root), QStringLiteral("badRequest")},
            {QStringLiteral("fetchProbe('k', '%1', {timeoutMs: 0})").arg(root), QStringLiteral("badRequest")},
            {QStringLiteral("fetchProbe('k', '%1', {responseType: 'blob'})").arg(root), QStringLiteral("badRequest")},
        };
        for (const auto &[call, code] : refused)
            QCOMPARE(run(page, QStringLiteral("k"), call), failed(code));
        QTest::qWait(100);
        QVERIFY(f->server.received.isEmpty());
    }

    void secretsRoundTrip()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);

        QCOMPARE(run(page, QStringLiteral("none"), QStringLiteral("run('none', 'secrets.get', 'token')")), succeeded());
        QCOMPARE(run(page, QStringLiteral("set"), QStringLiteral("run('set', 'secrets.set', 'token', 'abc')")),
                 succeeded());
        QCOMPARE(run(page, QStringLiteral("get"), QStringLiteral("run('get', 'secrets.get', 'token')")),
                 succeeded(QStringLiteral("abc")));
        // Kept for the workspace the page opened in.
        QCOMPARE(f->store.values.size(), 1);
        QVERIFY2(f->store.values.keys().first().endsWith(QStringLiteral("/ws-1/bridge-probe/token")),
                 qPrintable(f->store.values.keys().first()));

        // A workspace opened later does not change the page's.
        f->secrets.setWorkspace(QStringLiteral("ws-2"));
        QCOMPARE(run(page, QStringLiteral("get2"), QStringLiteral("run('get2', 'secrets.get', 'token')")),
                 succeeded(QStringLiteral("abc")));

        QCOMPARE(run(page, QStringLiteral("remove"), QStringLiteral("run('remove', 'secrets.remove', 'token')")),
                 succeeded());
        QVERIFY(f->store.values.isEmpty());
        QCOMPARE(run(page, QStringLiteral("gone"), QStringLiteral("run('gone', 'secrets.get', 'token')")), succeeded());

        // Bad names and values.
        QCOMPARE(run(page, QStringLiteral("slash"), QStringLiteral("run('slash', 'secrets.set', 'a/b', 'x')")),
                 failed(QStringLiteral("badRequest")));
        QCOMPARE(run(page, QStringLiteral("number"), QStringLiteral("run('number', 'secrets.set', 'token', 5)")),
                 failed(QStringLiteral("badRequest")));
        QCOMPARE(run(page, QStringLiteral("noname"), QStringLiteral("run('noname', 'secrets.get')")),
                 failed(QStringLiteral("badRequest")));

        // A store that cannot be used.
        f->store.unavailable = true;
        QCOMPARE(run(page, QStringLiteral("down"), QStringLiteral("run('down', 'secrets.get', 'token')")),
                 failed(QStringLiteral("unavailable")));
    }

    void callsWithoutTheirPermissionAreNotPermitted()
    {
        const QString folder = f->probeCopy();
        QVERIFY(removeFromManifest(folder, QStringLiteral("permissions")));
        QVERIFY(f->enable());
        QCOMPARE(f->library.addDebugFolder(folder), QString());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);

        const QStringList calls{
            fetchCall(QStringLiteral("k"), QStringLiteral("/")),
            QStringLiteral("run('k', 'secrets.get', 'token')"),
            QStringLiteral("run('k', 'secrets.set', 'token', 'x')"),
            QStringLiteral("run('k', 'secrets.remove', 'token')"),
            QStringLiteral("run('k', 'tabs.list')"),
            QStringLiteral("run('k', 'accounts.list')"),
            QStringLiteral("run('k', 'accounts.request', '127.0.0.1')"),
        };
        for (const QString &call : calls)
            QCOMPARE(run(page, QStringLiteral("k"), call), failed(QStringLiteral("notPermitted")));
        QTest::qWait(100);
        QVERIFY(f->server.received.isEmpty());
        QCOMPARE(f->store.calls, 0);
    }

    void tabsListAndItsChanges()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        context.tabs = TabList{QStringLiteral("Reviews"), false,
                               {{QStringLiteral("i1"), QStringLiteral("web"), QStringLiteral("REVIEW:"),
                                 QStringLiteral("MR"), QStringLiteral("https://gitlab.com/mr/1")},
                                {QStringLiteral("i2"), QStringLiteral("markdown"), {}, QStringLiteral("Notes"), {}}}};
        PluginView view(context, f->services());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        auto *bridge = view.findChild<PluginBridge *>();
        QVERIFY(bridge);
        QSignalSpy events(bridge, &PluginBridge::pageEvent);

        // Told of the same list: the page hears nothing.
        view.tabListChanged();
        QTest::qWait(100);
        QCOMPARE(events.count(), 0);

        const QJsonObject first{{QStringLiteral("itemId"), QStringLiteral("i1")},
                                {QStringLiteral("kind"), QStringLiteral("web")},
                                {QStringLiteral("titlePrefix"), QStringLiteral("REVIEW:")},
                                {QStringLiteral("title"), QStringLiteral("MR")},
                                {QStringLiteral("url"), QStringLiteral("https://gitlab.com/mr/1")}};
        const QJsonObject note{{QStringLiteral("itemId"), QStringLiteral("i2")},
                               {QStringLiteral("kind"), QStringLiteral("markdown")},
                               {QStringLiteral("titlePrefix"), QString()},
                               {QStringLiteral("title"), QStringLiteral("Notes")},
                               {QStringLiteral("url"), QJsonValue::Null}};
        const QJsonObject group{{QStringLiteral("name"), QStringLiteral("Reviews")}, {QStringLiteral("focus"), false}};
        const QJsonObject list{{QStringLiteral("group"), group}, {QStringLiteral("tabs"), QJsonArray{first, note}}};
        QCOMPARE(run(page, QStringLiteral("k"), QStringLiteral("run('k', 'tabs.list')")), succeeded(list));

        // Two changes at once give one event, with the last list.
        context.tabs->groupName = QStringLiteral("Passing");
        view.tabListChanged();
        context.tabs->groupName = QStringLiteral("Reviews");
        context.tabs->tabs.pop_back();
        view.tabListChanged();
        const QString got = waitText(page, QStringLiteral("probe.tabEvents[0] || ''"));
        const QJsonObject shorter{{QStringLiteral("group"), group}, {QStringLiteral("tabs"), QJsonArray{first}}};
        QCOMPARE(QJsonDocument::fromJson(got.toUtf8()).object(), shorter);
        QTest::qWait(100);
        QCOMPARE(events.count(), 1);

        // Without a tab group: unavailable, and no event.
        context.tabs.reset();
        view.tabListChanged();
        QCOMPARE(run(page, QStringLiteral("k"), QStringLiteral("run('k', 'tabs.list')")),
                 failed(QStringLiteral("unavailable")));
        QCOMPARE(events.count(), 1);
    }

    void fetchWithAnAccount()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        const QString acme = QStringLiteral("{account: 'acme'}");

        // None yet: refused before anything is sent.
        QCOMPARE(fetchOutcome(page, QStringLiteral("/a"), acme), failed(QStringLiteral("noAccount")));
        QVERIFY(f->server.received.isEmpty());

        addAccount(QStringLiteral("Personal"), QStringLiteral("token-one"));
        addAccount(QStringLiteral("Work"), QStringLiteral("token-two"), {QStringLiteral("acme")},
                   QStringLiteral("PRIVATE-TOKEN"));
        const auto sent = [&](const QString &path, const QString &options) {
            f->server.received.clear();
            const QJsonObject outcome = fetchOutcome(page, path, options);
            if (!outcome.value(QStringLiteral("ok")).toBool() || f->server.received.size() != 1)
                return QStringLiteral("failed");
            // The answer tells the page nothing of the token.
            if (QJsonDocument(outcome).toJson().contains("token-"))
                return QStringLiteral("leaked");
            const Received &request = f->server.received.first();
            return QString::fromUtf8(request.header("Authorization") + '|' + request.header("PRIVATE-TOKEN"));
        };
        QCOMPARE(sent(QStringLiteral("/b"), QStringLiteral("{account: true}")), QStringLiteral("Bearer token-one|"));
        QCOMPARE(sent(QStringLiteral("/c"), QStringLiteral("{account: 'Acme/site'}")), QStringLiteral("|token-two"));
        QCOMPARE(sent(QStringLiteral("/d"), QStringLiteral("{account: 'other'}")), QStringLiteral("Bearer token-one|"));
        QCOMPARE(sent(QStringLiteral("/e"), QStringLiteral("{}")), QStringLiteral("|"));

        f->server.received.clear();
        QCOMPARE(fetchOutcome(page, QStringLiteral("/f"),
                              QStringLiteral("{account: 'acme', headers: {'private-token': 'x'}}")),
                 failed(QStringLiteral("badRequest")));
        QCOMPARE(fetchOutcome(page, QStringLiteral("/g"), QStringLiteral("{account: 3}")),
                 failed(QStringLiteral("badRequest")));
        QVERIFY(f->server.received.isEmpty());

        // The token went missing from the key store.
        f->store.values.clear();
        QCOMPARE(fetchOutcome(page, QStringLiteral("/h"), acme), failed(QStringLiteral("noAccount")));
    }

    void accountsListAndChanges()
    {
        QVERIFY(!addProbe().isEmpty());
        addAccount(QStringLiteral("Personal"), QStringLiteral("token-one"));
        addAccount(QStringLiteral("Elsewhere"), QStringLiteral("token-x"), {}, {}, QStringLiteral("example.com"));
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        // Only the manifest's hosts, and no token.
        const QJsonObject personal{{QStringLiteral("host"), QStringLiteral("127.0.0.1")},
                                   {QStringLiteral("name"), QStringLiteral("Personal")},
                                   {QStringLiteral("owners"), QJsonArray()}};
        QCOMPARE(run(page, QStringLiteral("k"), QStringLiteral("run('k', 'accounts.list')")),
                 succeeded(QJsonArray{personal}));

        QSignalSpy events(view.findChild<PluginBridge *>(), &PluginBridge::pageEvent);
        addAccount(QStringLiteral("More"), QStringLiteral("token-y"), {QStringLiteral("o")}, {},
                   QStringLiteral("example.com"));
        QCOMPARE(events.count(), 0);
        addAccount(QStringLiteral("Work"), QStringLiteral("token-two"), {QStringLiteral("acme")});
        const QJsonObject work{{QStringLiteral("host"), QStringLiteral("127.0.0.1")},
                               {QStringLiteral("name"), QStringLiteral("Work")},
                               {QStringLiteral("owners"), QJsonArray{QStringLiteral("acme")}}};
        const QString got = waitText(page, QStringLiteral("probe.accountEvents[0] || ''"));
        QCOMPARE(QJsonDocument::fromJson(got.toUtf8()).array(), (QJsonArray{personal, work}));
        QCOMPARE(events.count(), 1);
    }

    void accountsRequest()
    {
        FakeItemContext context(probeConfig());
        const QStringList both{QStringLiteral("fetch"), QStringLiteral("accounts")};
        PluginBridge bridge(context, probeSnapshot(both), f->fullServices());
        QSignalSpy replies(&bridge, &PluginBridge::reply);
        const auto last = [&] { return replies.constLast().at(1).toJsonObject(); };
        const auto code = [&] { return last().value(QStringLiteral("code")).toString(); };
        const QString method = QStringLiteral("accounts.request");
        const QString host = QStringLiteral("host");
        const QJsonObject good{{host, QStringLiteral("127.0.0.1")},
                               {QStringLiteral("owner"), QStringLiteral("acme")},
                               {QStringLiteral("header"), QStringLiteral("PRIVATE-TOKEN")},
                               {QStringLiteral("help"), QStringLiteral("read_api")}};

        bridge.call(1, method, {});
        QCOMPARE(code(), QStringLiteral("badRequest"));
        bridge.call(2, method, {{host, QStringLiteral("example.com")}});
        QCOMPARE(code(), QStringLiteral("hostNotAllowed"));
        QJsonObject bad = good;
        bad.insert(QStringLiteral("header"), QStringLiteral("Cookie"));
        bridge.call(3, method, bad);
        QCOMPARE(code(), QStringLiteral("badRequest"));
        bad = good;
        bad.insert(QStringLiteral("help"), QString(501, u'a'));
        bridge.call(4, method, bad);
        QCOMPARE(code(), QStringLiteral("badRequest"));
        QVERIFY(f->accountRequests.isEmpty());

        // Hidden: no dialog.
        bool shown = false;
        bridge.setShown([&] { return shown; });
        bridge.call(5, method, good);
        QCOMPARE(code(), QStringLiteral("unavailable"));
        QVERIFY(f->accountRequests.isEmpty());

        shown = true;
        bridge.call(6, method, good);
        QCOMPARE(replies.count(), 5);   // waits for the user
        QCOMPARE(f->accountRequests.size(), 1);
        QCOMPARE(f->accountRequests.first().workspaceId, QStringLiteral("ws-1"));
        QCOMPARE(f->accountRequests.first().owner, QStringLiteral("acme"));
        QCOMPARE(f->accountRequests.first().header, QStringLiteral("PRIVATE-TOKEN"));
        f->answerAccount(true);
        QCOMPARE(last().value(QStringLiteral("value")), QJsonValue(true));

        // Another dialog is open.
        f->accountDialogShows = false;
        bridge.call(7, method, good);
        QCOMPARE(code(), QStringLiteral("unavailable"));

        // Answered after the page went: dropped.
        f->accountDialogShows = true;
        bridge.call(8, method, good);
        bridge.close();
        const int before = int(replies.count());
        f->answerAccount(false);
        QCOMPARE(replies.count(), before);
    }

    void accountsNeedTheirPermissionAndService()
    {
        FakeItemContext context(probeConfig());
        const auto codeOf = [](PluginBridge &bridge, const QString &method, const QJsonObject &args) {
            QSignalSpy replies(&bridge, &PluginBridge::reply);
            bridge.call(1, method, args);
            return replies.isEmpty() ? QStringLiteral("none")
                                     : replies.at(0).at(1).toJsonObject().value(QStringLiteral("code")).toString();
        };
        const QJsonObject withAccount{{QStringLiteral("url"), f->server.url(QStringLiteral("/"))},
                                      {QStringLiteral("account"), true}};
        PluginBridge fetchOnly(context, probeSnapshot({QStringLiteral("fetch")}), f->fullServices());
        QCOMPARE(codeOf(fetchOnly, QStringLiteral("fetch"), withAccount), QStringLiteral("notPermitted"));

        PluginServices without = f->fullServices();
        without.accounts = nullptr;
        PluginBridge bridge(context, probeSnapshot({QStringLiteral("fetch"), QStringLiteral("accounts")}), without);
        QCOMPARE(codeOf(bridge, QStringLiteral("fetch"), withAccount), QStringLiteral("unavailable"));
        QCOMPARE(codeOf(bridge, QStringLiteral("accounts.list"), {}), QStringLiteral("unavailable"));
        QVERIFY(f->server.received.isEmpty());
    }

    void tabsChangeOnlyWithThePermissionAndWhileOpen()
    {
        FakeItemContext context(probeConfig());
        context.tabs = TabList{QStringLiteral("Reviews"), false, {}};
        PluginBridge without(context, probeSnapshot({QStringLiteral("fetch")}), f->services());
        PluginBridge closed(context, probeSnapshot({QStringLiteral("tabs")}), f->services());
        PluginBridge open(context, probeSnapshot({QStringLiteral("tabs")}), f->services());
        QSignalSpy withoutEvents(&without, &PluginBridge::pageEvent);
        QSignalSpy closedEvents(&closed, &PluginBridge::pageEvent);
        QSignalSpy openEvents(&open, &PluginBridge::pageEvent);
        context.tabs->groupName = QStringLiteral("Other");
        without.tabListChanged();
        closed.tabListChanged();
        open.tabListChanged();
        closed.close();   // with its event still waiting
        QTRY_COMPARE_WITH_TIMEOUT(openEvents.count(), 1, kTimeout);
        QCOMPARE(openEvents.at(0).at(0).toString(), QStringLiteral("tabsChanged"));
        QCOMPARE(withoutEvents.count(), 0);
        QCOMPARE(closedEvents.count(), 0);
    }

    void unloadingDropsARequestHeldOpen()
    {
        QVERIFY(!addProbe().isEmpty());
        f->server.handler = [](const Received &) {};   // never answers
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        auto *bridge = view.findChild<PluginBridge *>();
        QVERIFY(bridge);
        QSignalSpy replies(bridge, &PluginBridge::reply);

        evaluate(page, fetchCall(QStringLiteral("held"), QStringLiteral("/held")));
        QTRY_COMPARE_WITH_TIMEOUT(f->server.received.size(), 1, kTimeout);
        QCOMPARE(f->network.runningCount(kId), 1);

        view.unload();
        QCOMPARE(f->network.runningCount(kId), 0);
        QTRY_VERIFY_WITH_TIMEOUT(f->server.received.first().socket.isNull(), kTimeout);
        QTRY_VERIFY_WITH_TIMEOUT(!view.findChild<PluginPage *>(), kTimeout);
        QCOMPARE(replies.count(), 0);
    }

    void bridgeDropsAnswersOnceClosedOrDestroyed()
    {
        f->server.handler = [](const Received &) {};   // never answers
        FakeItemContext context(probeConfig());
        const PluginSnapshotPtr snapshot = probeSnapshot({QStringLiteral("fetch"), QStringLiteral("secrets")});
        const QJsonObject held{{QStringLiteral("url"), f->server.url(QStringLiteral("/held"))}};

        // Closed: the request is cancelled, and the secret's answer, still
        // on its way, is dropped.
        PluginBridge closed(context, snapshot, f->fullServices());
        QSignalSpy closedReplies(&closed, &PluginBridge::reply);
        closed.call(1, QStringLiteral("fetch"), held);
        QCOMPARE(f->network.runningCount(kId), 1);
        QTRY_COMPARE_WITH_TIMEOUT(f->server.received.size(), 1, kTimeout);
        // The store answers on a later turn of the event loop, after close().
        closed.call(2, QStringLiteral("secrets.get"), {{QStringLiteral("name"), QStringLiteral("token")}});
        closed.close();
        QCOMPARE(f->network.runningCount(kId), 0);
        QTRY_VERIFY_WITH_TIMEOUT(f->server.received.at(0).socket.isNull(), kTimeout);
        QTRY_COMPARE_WITH_TIMEOUT(f->store.calls, 1, kTimeout);
        QTest::qWait(100);
        QCOMPARE(closedReplies.count(), 0);
        // Calls after close() are ignored.
        closed.call(3, QStringLiteral("secrets.get"), {{QStringLiteral("name"), QStringLiteral("token")}});
        QTest::qWait(100);
        QCOMPARE(closedReplies.count(), 0);
        QCOMPARE(f->store.calls, 1);

        // Destroyed: the request is cancelled.
        auto destroyed = std::make_unique<PluginBridge>(context, snapshot, f->fullServices());
        destroyed->call(1, QStringLiteral("fetch"), held);
        QTRY_COMPARE_WITH_TIMEOUT(f->server.received.size(), 2, kTimeout);
        destroyed.reset();
        QCOMPARE(f->network.runningCount(kId), 0);
        QTRY_VERIFY_WITH_TIMEOUT(f->server.received.at(1).socket.isNull(), kTimeout);
    }

    void themeChangedOncePerPaletteChange()
    {
        const QPalette original = QApplication::palette();
        FakeItemContext context(probeConfig());
        PluginBridge bridge(context, probeSnapshot({}), PluginServices{});
        QSignalSpy events(&bridge, &PluginBridge::pageEvent);

        // A change of appearance can change the palette more than once in
        // one turn of the event loop: the page hears of it once.
        QPalette changed = original;
        changed.setColor(QPalette::Highlight, QColor(0x12, 0x34, 0x56));
        QApplication::setPalette(changed);
        changed.setColor(QPalette::Window, QColor(0x20, 0x20, 0x20));
        QApplication::setPalette(changed);
        QTRY_COMPARE_WITH_TIMEOUT(events.count(), 1, kTimeout);
        QCOMPARE(events.at(0).at(0).toString(), QStringLiteral("themeChanged"));
        QCOMPARE(events.at(0).at(1).toJsonObject(), QJsonObject());
        QTest::qWait(50);
        QCOMPARE(events.count(), 1);

        bridge.close();
        QApplication::setPalette(original);
        QTest::qWait(50);
        QCOMPARE(events.count(), 1);
    }

    void apiReloadsTheThemeStyleSheet()
    {
        const QPalette original = QApplication::palette();
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->fullServices());
        PluginPage *page = loadPage(view);
        QVERIFY(page);
        // The theme's link, and one to another sheet, which stays as it is.
        evaluate(page, QStringLiteral("for (const href of ['/_mirante/theme-1.css', 'other.css']) {"
                                      "  const link = document.createElement('link');"
                                      "  link.rel = 'stylesheet'; link.href = href;"
                                      "  document.head.append(link);"
                                      "} true;"));
        const QString hrefs = QStringLiteral(
            "Array.from(document.querySelectorAll('link')).map((l) => l.getAttribute('href')).join(' ')");
        QCOMPARE(evaluate(page, hrefs).toString(), QStringLiteral("/_mirante/theme-1.css other.css"));

        QPalette changed = original;
        changed.setColor(QPalette::Highlight, QColor(0x65, 0x43, 0x21));
        QApplication::setPalette(changed);
        QTRY_COMPARE_WITH_TIMEOUT(evaluate(page, hrefs).toString(),
                                  QStringLiteral("mirante-plugin://bridge-probe/_mirante/theme-1.css?load=1 other.css"),
                                  kTimeout);
        QApplication::setPalette(original);
        QTRY_VERIFY_WITH_TIMEOUT(evaluate(page, hrefs).toString().contains(QStringLiteral("?load=2")), kTimeout);
    }

    void bridgeChecksThePermissionBeforeServicesAndArguments()
    {
        FakeItemContext context(probeConfig());
        const auto codeOf = [](PluginBridge &bridge, const QString &method, const QJsonObject &args) {
            QSignalSpy replies(&bridge, &PluginBridge::reply);
            bridge.call(1, method, args);
            if (replies.count() != 1)
                return QStringLiteral("none");
            return replies.at(0).at(1).toJsonObject().value(QStringLiteral("code")).toString();
        };
        const QStringList methods{QStringLiteral("fetch"), QStringLiteral("secrets.get"),
                                  QStringLiteral("secrets.set"), QStringLiteral("secrets.remove")};

        // No permissions: notPermitted, whatever the arguments or services.
        PluginBridge none(context, probeSnapshot({}), PluginServices{});
        for (const QString &method : methods)
            QCOMPARE(codeOf(none, method, {}), QStringLiteral("notPermitted"));
        QSignalSpy replies(&none, &PluginBridge::reply);
        none.call(1, QStringLiteral("fetch"), {});
        QCOMPARE(replies.at(0).at(1).toJsonObject().value(QStringLiteral("message")).toString(),
                 QStringLiteral("This plugin did not ask for the fetch permission."));
        none.call(2, QStringLiteral("secrets.get"), {});
        QCOMPARE(replies.at(1).at(1).toJsonObject().value(QStringLiteral("message")).toString(),
                 QStringLiteral("This plugin did not ask for the secrets permission."));

        // One permission covers only its calls.
        PluginBridge fetchOnly(context, probeSnapshot({QStringLiteral("fetch")}), f->fullServices());
        QCOMPARE(codeOf(fetchOnly, QStringLiteral("fetch"), {}), QStringLiteral("badRequest"));
        QCOMPARE(codeOf(fetchOnly, QStringLiteral("secrets.get"), {{QStringLiteral("name"), QStringLiteral("a")}}),
                 QStringLiteral("notPermitted"));
        PluginBridge secretsOnly(context, probeSnapshot({QStringLiteral("secrets")}), f->fullServices());
        QCOMPARE(codeOf(secretsOnly, QStringLiteral("fetch"), {}), QStringLiteral("notPermitted"));
        QCOMPARE(codeOf(secretsOnly, QStringLiteral("secrets.get"), {}), QStringLiteral("badRequest"));

        // Permitted, without the services: unavailable, before the arguments.
        PluginBridge noServices(context, probeSnapshot({QStringLiteral("fetch"), QStringLiteral("secrets")}),
                                PluginServices{});
        for (const QString &method : methods)
            QCOMPARE(codeOf(noServices, method, {}), QStringLiteral("unavailable"));
    }

    void bridgeRateLimitCountsFetch()
    {
        FakeItemContext context(probeConfig());
        PluginBridge bridge(context, probeSnapshot({QStringLiteral("fetch")}), f->fullServices());
        QSignalSpy replies(&bridge, &PluginBridge::reply);
        // Refused at once, as hostNotAllowed, so only the rate is counted.
        const QJsonObject args{{QStringLiteral("url"), QStringLiteral("http://example.com:%1/").arg(f->server.port())}};
        for (int i = 0; i < 150; ++i)
            bridge.call(i, QStringLiteral("fetch"), args);
        int refused = 0, limited = 0;
        for (const QList<QVariant> &reply : std::as_const(replies)) {
            const QString code = reply.at(1).toJsonObject().value(QStringLiteral("code")).toString();
            if (code == QLatin1String("hostNotAllowed"))
                ++refused;
            else if (code == QLatin1String("rateLimited"))
                ++limited;
        }
        QVERIFY2(refused >= 100 && refused < 120, qPrintable(QString::number(refused)));
        QCOMPARE(refused + limited, 150);
        QVERIFY(f->server.received.isEmpty());
    }

    void bridgeRefusesUnknownMethodsAndBadArguments()
    {
        FakeItemContext context(probeConfig());
        PluginBridge bridge(context, mpPluginTestSnapshot(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), kId),
                            PluginServices{});
        QSignalSpy replies(&bridge, &PluginBridge::reply);
        const auto code = [&](int id) {
            for (const QList<QVariant> &reply : std::as_const(replies)) {
                if (reply.at(0).toInt() == id)
                    return reply.at(1).toJsonObject().value(QStringLiteral("code")).toString();
            }
            return QStringLiteral("none");
        };

        bridge.call(1, QStringLiteral("nope"), {});
        bridge.call(2, QStringLiteral("fetch"), {{QStringLiteral("url"), QStringLiteral("https://example.com/")}});
        bridge.call(3, QStringLiteral("data.set"), {});
        bridge.call(4, QStringLiteral("data.set"), {{QStringLiteral("data"), QStringLiteral("text")}});
        bridge.call(5, QStringLiteral("setTitle"), {});
        bridge.call(6, QStringLiteral("openInBrowser"), {{QStringLiteral("url"), 3}});
        bridge.call(7, QStringLiteral("data.get"), {});
        QCOMPARE(replies.count(), 7);
        QCOMPARE(code(1), QStringLiteral("unknownMethod"));
        // The test snapshot asks for no permission.
        QCOMPARE(code(2), QStringLiteral("notPermitted"));
        QCOMPARE(code(3), QStringLiteral("badRequest"));
        QCOMPARE(code(4), QStringLiteral("badRequest"));
        QCOMPARE(code(5), QStringLiteral("badRequest"));
        QCOMPARE(code(6), QStringLiteral("badRequest"));
        QCOMPARE(replies.at(6).at(1).toJsonObject(), succeeded(QJsonObject()));
        // Every refusal carries a message for the plugin's author.
        QVERIFY(!replies.at(0).at(1).toJsonObject().value(QStringLiteral("message")).toString().isEmpty());
    }

    void bridgeRateLimit()
    {
        FakeItemContext context(probeConfig());
        PluginBridge bridge(context, mpPluginTestSnapshot(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), kId),
                            PluginServices{});
        QSignalSpy replies(&bridge, &PluginBridge::reply);
        for (int i = 0; i < 150; ++i)
            bridge.call(i, QStringLiteral("data.get"), {});
        int ok = 0, limited = 0;
        for (const QList<QVariant> &reply : std::as_const(replies)) {
            const QJsonObject result = reply.at(1).toJsonObject();
            if (result.value(QStringLiteral("ok")).toBool())
                ++ok;
            else if (result.value(QStringLiteral("code")).toString() == QLatin1String("rateLimited"))
                ++limited;
        }
        // A burst of 100, and a little more as the bucket fills again.
        QVERIFY2(ok >= 100 && ok < 120, qPrintable(QString::number(ok)));
        QCOMPARE(ok + limited, 150);

        // A second later the bucket has filled again.
        QTest::qWait(1100);
        replies.clear();
        for (int i = 0; i < 40; ++i)
            bridge.call(i, QStringLiteral("data.get"), {});
        for (const QList<QVariant> &reply : std::as_const(replies))
            QVERIFY(reply.at(1).toJsonObject().value(QStringLiteral("ok")).toBool());
    }

    void pageRateLimit()
    {
        QVERIFY(!addProbe().isEmpty());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        PluginPage *page = view.findChild<PluginPage *>();
        QVERIFY(waitReady(page));

        const QJsonObject counts = run(page, QStringLiteral("burst"), QStringLiteral("burst('burst', 200)"));
        const int ok = counts.value(QStringLiteral("ok")).toInt();
        const int limited = counts.value(QStringLiteral("rateLimited")).toInt();
        QCOMPARE(ok + limited, 200);
        QVERIFY2(ok >= 100, qPrintable(QString::number(ok)));
        QVERIFY2(limited > 0, qPrintable(QString::number(limited)));
    }

    void inspectForDebuggingFoldersOnly()
    {
        const QString folder = f->probeCopy();
        QVERIFY(f->enable());
        QCOMPARE(f->install(folder, QStringLiteral("v1.mpplugin")), QString());
        FakeItemContext context(probeConfig());
        PluginView view(context, f->services());
        view.load();
        QVERIFY(waitReady(view.findChild<PluginPage *>()));
        QMenu installedMenu;
        view.fillTabMenu(&installedMenu);
        QVERIFY(installedMenu.actions().isEmpty());

        // The debugging folder replaces the installed file: the hidden
        // view unloads, and loads it when shown.
        QVERIFY(f->library.addDebugFolder(f->probeCopy(QStringLiteral("debug"))).isEmpty());
        QVERIFY(!view.isLoaded());
        view.show();
        view.load();
        QTRY_VERIFY_WITH_TIMEOUT(onlyPage(view), kTimeout);
        PluginPage *page = onlyPage(view);
        QVERIFY(waitReady(page));
        QMenu menu;
        view.fillTabMenu(&menu);
        QCOMPARE(menu.actions().size(), 1);
        QCOMPARE(menu.actions().at(0)->text(), QStringLiteral("Inspect"));
        menu.actions().at(0)->trigger();
        QVERIFY(page->devToolsPage());
        QCOMPARE(page->devToolsPage()->profile(), f->profiles.devToolsProfile());

        // Unloaded: nothing to inspect.
        view.unload();
        QMenu unloadedMenu;
        view.fillTabMenu(&unloadedMenu);
        QVERIFY(unloadedMenu.actions().isEmpty());
    }
};

MP_PLUGIN_TEST_MAIN(TestPluginView)
#include "tst_plugin_view.moc"
