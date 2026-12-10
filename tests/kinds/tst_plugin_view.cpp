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
// refusals with their codes; the rate limit; and Inspect.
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
#include "web/PluginPage.h"
#include "web/PluginProfiles.h"

#include "../support/PluginTestMain.h"
#include "FakeItemContext.h"

#include <QAction>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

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

        PluginServices services()
        {
            return PluginServices{&library, &profiles, [this] { ++pluginsShown; }, [this] { ++settingsShown; },
                                  [this](const QUrl &url) { untrusted << url; }};
        }

        // A copy of bridge-probe under the temporary folder.
        QString probeCopy(const QString &name = QStringLiteral("probe"))
        {
            const QString target = dir.filePath(name);
            return copyDir(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), target) ? target : QString();
        }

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

private slots:
    void init() { f = std::make_unique<Fixture>(); }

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

    void laterCallsAreUnknown()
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
            QStringLiteral("run('k', 'addItems', 'inbox', [])"),
        };
        for (const QString &call : calls)
            QCOMPARE(run(page, QStringLiteral("k"), call), failed(QStringLiteral("unknownMethod")));
    }

    void bridgeRefusesUnknownMethodsAndBadArguments()
    {
        FakeItemContext context(probeConfig());
        PluginBridge bridge(context, mpPluginTestSnapshot(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), kId),
                            nullptr);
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
        QCOMPARE(code(2), QStringLiteral("unknownMethod"));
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
                            nullptr);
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
