// Tests PluginKind: its members; the new-item choices, one per plugin that
// runs, with its name, icon, config and title, and none without a library
// or while plugins are off; the default title; no address accepted; the
// views it makes, which show the "not installed" placeholder without a
// library and the "turned off" one while plugins are off; turning plugins
// off unloads a loaded page, and turning them on lets a shown tab load, or
// unloads a hidden one so that showing it loads.
#include "core/DeviceSettings.h"
#include "kinds/plugin/PluginKind.h"
#include "kinds/plugin/PluginPlaceholder.h"
#include "kinds/plugin/PluginView.h"
#include "plugins/PluginLibrary.h"
#include "web/PluginPage.h"
#include "web/PluginProfiles.h"

#include "../support/PluginTestMain.h"
#include "FakeItemContext.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace mirantepages;

namespace {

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

QJsonObject probeConfig() { return {{QStringLiteral("plugin"), kId}}; }

} // namespace

class TestPluginKind : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<DeviceSettings> settings;
    std::unique_ptr<PluginLibrary> library;
    std::unique_ptr<PluginProfiles> profiles;

    // A copy of a test plugin under the temporary folder, added as a
    // debugging folder.
    bool addPlugin(const QString &name, const QString &copy = {})
    {
        const QString target = dir->filePath(copy.isEmpty() ? name : copy);
        return copyDir(QStringLiteral(MP_TEST_DATA_DIR "/plugins/") + name, target)
               && library->addDebugFolder(target).isEmpty();
    }

    PluginServices services() const { return PluginServices{library.get(), profiles.get(), {}, {}, {}}; }

private slots:
    void init()
    {
        dir = std::make_unique<QTemporaryDir>();
        settings = std::make_unique<DeviceSettings>(dir->filePath(QStringLiteral("settings.ini")));
        settings->setPluginDeveloperMode(true);   // for the debugging folders
        library = std::make_unique<PluginLibrary>(dir->filePath(QStringLiteral("web/plugins.d")), *settings,
                                                  appVersion());
        PluginLibrary *lib = library.get();
        profiles = std::make_unique<PluginProfiles>([lib](const QString &id) { return lib->served(id); });
        library->setEnabled(true);
        QVERIFY(!library->isReading());
    }

    void cleanup()
    {
        // Pages dropped with deleteLater() go before their profiles.
        QTest::qWait(0);
        profiles.reset();
        library.reset();
        settings.reset();
        dir.reset();
    }

    void members()
    {
        const PluginKind kind(services());
        QCOMPARE(kind.id(), QStringLiteral("plugin"));
        QCOMPARE(kind.name(), QStringLiteral("Plugin"));
        QCOMPARE(kind.iconName(), QStringLiteral("plugin"));
        QCOMPARE(kind.viewKeys(), (QStringList{QStringLiteral("data"), QStringLiteral("pluginVersion")}));
        QVERIFY(!kind.usesProfile());
        QCOMPARE(kind.newConfig(), QJsonObject());
        QCOMPARE(kind.services().library, library.get());
    }

    void noAddressAccepted()
    {
        const PluginKind kind(services());
        QVERIFY(!kind.acceptsUrl(QUrl(QStringLiteral("https://example.com/"))));
        QVERIFY(!kind.acceptsUrl(QUrl(QStringLiteral("mirante-plugin://bridge-probe/"))));
        QCOMPARE(kind.configFromUrl(QUrl(QStringLiteral("https://example.com/"))), QJsonObject());
        QCOMPARE(kind.address(probeConfig()), QString());
    }

    void choicesListRunningPluginsOnly()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        QVERIFY(addPlugin(QStringLiteral("minimal")));
        // A folder whose manifest is broken is refused.
        const QString broken = dir->filePath(QStringLiteral("broken"));
        QVERIFY(QDir().mkpath(broken));
        QFile manifest(broken + QStringLiteral("/manifest.json"));
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write("{");
        manifest.close();
        QVERIFY(library->addDebugFolder(broken).isEmpty());

        const PluginKind kind(services());
        std::vector<NewItemChoice> choices = kind.newItemChoices();
        QCOMPARE(choices.size(), size_t(2));
        // Sorted by name.
        const NewItemChoice &probe = choices[0];
        QCOMPARE(probe.kindId, QStringLiteral("plugin"));
        QCOMPARE(probe.name, QStringLiteral("Bridge Probe"));
        QCOMPARE(probe.title, QStringLiteral("Bridge Probe"));
        QCOMPARE(probe.config, probeConfig());
        QVERIFY(!probe.icon.isNull());
        QCOMPARE(choices[1].name, QStringLiteral("Minimal"));
        QCOMPARE(choices[1].config, (QJsonObject{{QStringLiteral("plugin"), QStringLiteral("minimal")}}));
        // Without an icon of its own, the menus use the kind's.
        QVERIFY(choices[1].icon.isNull());

        // Two folders of one id: that plugin does not run.
        QVERIFY(addPlugin(QStringLiteral("minimal"), QStringLiteral("minimal-2")));
        choices = kind.newItemChoices();
        QCOMPARE(choices.size(), size_t(1));
        QCOMPARE(choices[0].name, QStringLiteral("Bridge Probe"));
    }

    void anIconThatDoesNotDecodeIsNull()
    {
        const QString folder = dir->filePath(QStringLiteral("bad-icon"));
        QVERIFY(copyDir(QStringLiteral(MP_TEST_DATA_DIR "/plugins/bridge-probe"), folder));
        QFile icon(folder + QStringLiteral("/icon.png"));
        QVERIFY(icon.open(QIODevice::WriteOnly | QIODevice::Truncate));
        icon.write("not an image");
        icon.close();
        QVERIFY(library->addDebugFolder(folder).isEmpty());

        const std::vector<NewItemChoice> choices = PluginKind(services()).newItemChoices();
        QCOMPARE(choices.size(), size_t(1));
        QVERIFY(choices[0].icon.isNull());
    }

    void noChoicesWithoutALibraryOrWhileOff()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        QVERIFY(PluginKind(PluginServices{}).newItemChoices().empty());
        const PluginKind kind(services());
        QCOMPARE(kind.newItemChoices().size(), size_t(1));
        library->setEnabled(false);
        QVERIFY(kind.newItemChoices().empty());
    }

    void defaultTitle()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        QCOMPARE(PluginKind(services()).defaultTitle(probeConfig()), QStringLiteral("Bridge Probe"));
        // Not on this computer, or no library: the id.
        QCOMPARE(PluginKind(services()).defaultTitle({{QStringLiteral("plugin"), QStringLiteral("other")}}),
                 QStringLiteral("other"));
        QCOMPARE(PluginKind(PluginServices{}).defaultTitle(probeConfig()), kId);
        QCOMPARE(PluginKind(services()).defaultTitle({}), QString());
    }

    void nullLibraryViewShowsNotInstalled()
    {
        const PluginKind kind{PluginServices{}};
        FakeItemContext context(probeConfig());
        std::unique_ptr<ItemView> view(kind.createView(context));
        QVERIFY(qobject_cast<PluginView *>(view.get()));
        QVERIFY(view->isHeavy());
        QVERIFY(!view->isLoaded());
        QVERIFY(view->toolbar() == nullptr);

        QSignalSpy finished(view.get(), &ItemView::loadFinished);
        view->load();
        QVERIFY(view->isLoaded());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);
        auto *placeholder = view->findChild<PluginPlaceholder *>();
        QVERIFY(placeholder);
        QCOMPARE(placeholder->reason(), QStringLiteral("bridge-probe is not installed on this computer."));
        QVERIFY(!view->findChild<PluginPage *>());
    }

    void offViewShowsTurnedOff()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        library->setEnabled(false);
        const PluginKind kind(services());
        FakeItemContext context(probeConfig());
        std::unique_ptr<ItemView> view(kind.createView(context));
        view->load();
        auto *placeholder = view->findChild<PluginPlaceholder *>();
        QCOMPARE(placeholder->reason(), QStringLiteral("Plugins are turned off in Settings."));
        QCOMPARE(placeholder->actionText(), QStringLiteral("Settings…"));
        QVERIFY(!view->findChild<PluginPage *>());
    }

    void turningOffUnloadsAndOnLoadsAShownTab()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        const PluginKind kind(services());
        FakeItemContext context(probeConfig());
        std::unique_ptr<ItemView> view(kind.createView(context));
        view->show();
        QSignalSpy finished(view.get(), &ItemView::loadFinished);
        view->load();
        QVERIFY(view->findChild<PluginPage *>());
        QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, kTimeout);

        library->setEnabled(false);
        QTRY_VERIFY_WITH_TIMEOUT(!view->findChild<PluginPage *>(), kTimeout);
        auto *placeholder = view->findChild<PluginPlaceholder *>();
        QVERIFY(placeholder->isVisible());
        QCOMPARE(placeholder->reason(), QStringLiteral("Plugins are turned off in Settings."));
        QVERIFY(view->isLoaded());

        library->setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(view->findChild<PluginPage *>(), kTimeout);
        QVERIFY(!placeholder->isVisible());
        QVERIFY(view->isLoaded());
    }

    void turningOnUnloadsAHiddenTab()
    {
        QVERIFY(addPlugin(QStringLiteral("bridge-probe")));
        library->setEnabled(false);
        const PluginKind kind(services());
        FakeItemContext context(probeConfig());
        std::unique_ptr<ItemView> view(kind.createView(context));
        view->load();
        QVERIFY(view->isLoaded());

        QSignalSpy loaded(view.get(), &ItemView::loadedChanged);
        library->setEnabled(true);
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(loaded.at(0).at(0).toBool(), false);
        QVERIFY(!view->isLoaded());

        // Showing the tab loads it.
        view->show();
        view->load();
        QVERIFY(view->findChild<PluginPage *>());
    }
};

MP_PLUGIN_TEST_MAIN(TestPluginKind)
#include "tst_plugin_kind.moc"
