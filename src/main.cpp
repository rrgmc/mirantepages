// Adapted from mirante-core src/main.cpp.
#include "Version.h"
#include "bridge/BrowserOpener.h"
#include "kinds/plugin/PluginServices.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginVersion.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "host/ExtensionNames.h"
#include "kinds/KindRegistry.h"
#include "platform/AccessibilityGuard.h"
#include "platform/AppIcon.h"
#include "platform/AttachedDialogs.h"
#include "platform/CurrentDesktop.h"
#include "platform/DialogScreens.h"
#include "platform/Foreground.h"
#include "platform/LoginItem.h"
#include "platform/WorkingFolder.h"
#include "platform/base/HostRegistration.h"
#include "ui/AppStyle.h"
#include "ui/MainWindow.h"
#include "ui/OpenedAddresses.h"
#include "ui/UpdateChecks.h"
#include "web/IconCache.h"
#include "web/KeychainStore.h"
#include "web/PageUnloader.h"
#include "web/PluginNetwork.h"
#include "web/PluginProfiles.h"
#include "web/PluginAccounts.h"
#include "web/PluginSecrets.h"
#include "web/PluginScheme.h"
#include "web/DownloadList.h"
#include "web/ProfileManager.h"
#include "web/SingleInstance.h"
#include "web/ViewPool.h"

#include <QApplication>
#include <QStyleHints>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QStandardPaths>
#include <QUrl>

#include <memory>
#include <utility>

namespace {

// The folder of a workspace given as its folder or its workspace file, as an
// absolute path. Empty stays empty.
QString workspaceFolder(const QString &path)
{
    if (path.isEmpty())
        return {};
    const QFileInfo info(path);
    return info.isFile() ? info.absolutePath() : info.absoluteFilePath();
}

} // namespace

int main(int argc, char *argv[])
{
    // Qt WebEngine asks for shared OpenGL contexts, set before the application.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    // The plugins' scheme must be registered before the application, also
    // while plugins are off; an unused scheme costs nothing.
    mirantepages::plugins::registerScheme();
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral(MP_APP_NAME));
    QApplication::setOrganizationName(QStringLiteral(MP_ORGANISATION));
    QApplication::setApplicationVersion(QStringLiteral(MP_VERSION));
    // The window icon on Windows and Linux, and the desktop file on Linux;
    // macOS uses the bundle's icon.
    mirantepages::platform::setAppIcon();
    QApplication::setStyle(new mirantepages::AppStyle);
    // On macOS, dialogs stay attached to their window.
    mirantepages::platform::installAttachedDialogs();
    // On Windows, dialogs open on the screen and the virtual desktop of their
    // window.
    mirantepages::platform::installDialogScreens();
    mirantepages::platform::installDialogsOnOwnersDesktop();
    // On macOS, a web page's table cell without its table no longer crashes
    // Qt's accessibility bridge.
    mirantepages::platform::installAccessibilityGuard();

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption workspaceOption(QStringLiteral("workspace"),
                                             QApplication::translate("main", "Opens the workspace in <folder>."),
                                             QStringLiteral("folder"));
    parser.addOption(workspaceOption);
    const QCommandLineOption settingsOption(
        QStringLiteral("settings"),
        QApplication::translate("main",
                                "Keeps this computer's settings in the INI <file> instead, so two instances "
                                "on one computer keep separate settings."),
        QStringLiteral("file"));
    parser.addOption(settingsOption);
    const QCommandLineOption webDataOption(
        QStringLiteral("web-data"),
        QApplication::translate("main",
                                "Keeps the web logins in <folder> instead, so two instances on one computer "
                                "can run at once."),
        QStringLiteral("folder"));
    parser.addOption(webDataOption);
    const QCommandLineOption hiddenOption(
        QStringLiteral("hidden"),
        QApplication::translate("main", "Starts hidden in the tray, as at sign-in. Starting Mirante Pages again "
                                        "shows the window."));
    parser.addOption(hiddenOption);
    const QCommandLineOption quitOption(
        QStringLiteral("quit"),
        QApplication::translate("main", "Asks the running Mirante Pages to save and quit, and waits until it has, "
                                        "for up to ten seconds. The Windows setup uses it."));
    parser.addOption(quitOption);
    // Everything after the first address is an address too, so a link
    // cannot pass options such as --workspace. Windows also puts "--" before
    // the link it passes.
    parser.setOptionsAfterPositionalArgumentsMode(QCommandLineParser::ParseAsPositionalArguments);
    parser.addPositionalArgument(
        QStringLiteral("addresses"),
        QApplication::translate("main", "Web addresses to add to a tab group, chosen in a dialog."),
        QStringLiteral("[address...]"));
    parser.process(app);

    // Web addresses opened from outside the app: the http and https ones on
    // the command line, as Windows and Linux pass a link to their browser,
    // and the links macOS sends as file open events. They wait for the
    // window. See docs/decisions/0042-open-links-as-a-browser.md.
    mirantepages::OpenedAddresses opened;
    app.installEventFilter(&opened);
    const QList<QUrl> addresses = mirantepages::OpenedAddresses::webAddresses(parser.positionalArguments());

    // --- One instance per web data folder -------------------------------
    // Two processes must not use the same web logins at once. A later start
    // hands its --workspace and its addresses over to the running instance
    // and exits. See
    // docs/web-views.md#profiles.
    const QString webDataFolder = parser.isSet(webDataOption)
        ? QFileInfo(parser.value(webDataOption)).absoluteFilePath()
        : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/profiles");
    // Before the setup replaces the files, the running instance saves and
    // quits; the setup then ends whatever is left. This start takes no lock
    // and makes nothing. See
    // docs/decisions/0053-the-windows-setup-closes-the-running-app.md.
    if (parser.isSet(quitOption))
        return mirantepages::SingleInstance::askToQuit(webDataFolder) ? 0 : 1;
    const QString requested = parser.isSet(workspaceOption) ? workspaceFolder(parser.value(workspaceOption)) : QString();
    const QString settingsFile =
        parser.isSet(settingsOption) ? QFileInfo(parser.value(settingsOption)).absoluteFilePath() : QString();
    // On Windows, Qt WebEngine does not start in C:\Windows\System32, where
    // Explorer starts an app by its path. The paths above are absolute now.
    // See docs/external-bugs.md.
    mirantepages::platform::moveToAppFolder();
    mirantepages::SingleInstance instance(webDataFolder);
    if (!instance.tryLock()) {
        // The running app may take the foreground, which Windows gives to
        // this start only.
        mirantepages::platform::allowOthersToTakeForeground();
        if (instance.heldElsewhere() && instance.handOver(requested, addresses))
            return 0;
        // The holder may have quit meanwhile.
        if (!instance.tryLock()) {
            QMessageBox::critical(
                nullptr, QStringLiteral(MP_APP_NAME),
                instance.heldElsewhere()
                    ? QCoreApplication::translate("main",
                                                  "Mirante Pages is already running with the web data folder %1, "
                                                  "but it does not answer. Close it, or wait for it, and start "
                                                  "Mirante Pages again.")
                          .arg(QDir::toNativeSeparators(webDataFolder))
                    : QCoreApplication::translate("main", "Mirante Pages cannot use the web data folder %1.")
                          .arg(QDir::toNativeSeparators(webDataFolder)));
            return 1;
        }
    }
    // --- End of one instance per web data folder ------------------------

    mirantepages::Model model;
    mirantepages::Store store(model);
    // The device settings come after the application and organisation names,
    // which choose where QSettings keeps them.
    const auto ownedSettings = !settingsFile.isEmpty()
        ? std::make_unique<mirantepages::DeviceSettings>(settingsFile)
        : std::make_unique<mirantepages::DeviceSettings>();
    mirantepages::DeviceSettings &settings = *ownedSettings;
    // Light or dark, as chosen in Settings, before any window shows.
    QGuiApplication::styleHints()->setColorScheme(settings.appearance());
    // The plugins of this computer, in plugins.d of the web data folder,
    // read now when plugins are on. The library and the profiles are made
    // before the views and the window, so they outlive every plugin page.
    // Pages are served the snapshot their view loaded, never one read per
    // request. See docs/plans/m7-plugins.md#5-wiring-by-the-coordinator.
    mirantepages::PluginLibrary pluginLibrary(webDataFolder + QStringLiteral("/plugins.d"), settings,
                                              *mirantepages::PluginVersion::parse(QStringLiteral(MP_VERSION)));
    pluginLibrary.setEnabled(settings.pluginsEnabled());
    mirantepages::PluginProfiles pluginProfiles(
        [&pluginLibrary](const QString &id) { return pluginLibrary.served(id); });
    // The API's fetch and secrets. Made whether plugins are on or off: they
    // hold no thread and touch neither the network nor the key store until a
    // page calls them. The service name names entries in the key store, so
    // it is never translated. See docs/plans/m8-plugins-network.md#maincpp.
    mirantepages::KeychainStore keychain(QStringLiteral("Mirante Pages plugins"));
    mirantepages::PluginSecrets pluginSecrets(keychain, settings);
    mirantepages::PluginAccounts pluginAccounts(pluginSecrets, settings);
    mirantepages::PluginNetwork pluginNetwork(pluginProfiles.userAgent());

    // The kinds are made before the window, so the plugin kind's callbacks
    // reach it through a pointer set once it exists.
    QPointer<mirantepages::MainWindow> mainWindow;
    mirantepages::PluginServices pluginServices;
    pluginServices.library = &pluginLibrary;
    pluginServices.profiles = &pluginProfiles;
    pluginServices.network = &pluginNetwork;
    pluginServices.secrets = &pluginSecrets;
    pluginServices.accounts = &pluginAccounts;
    pluginServices.requestAccount = [&mainWindow](const mirantepages::AccountRequest &request,
                                                  std::function<void(bool)> done) {
        return mainWindow && mainWindow->requestAccount(request, std::move(done));
    };
    pluginServices.showPlugins = [&mainWindow] {
        if (mainWindow)
            mainWindow->showPlugins();
    };
    pluginServices.showSettings = [&mainWindow] {
        if (mainWindow)
            mainWindow->showPluginSettings();
    };
    pluginServices.openUntrustedUrl = [&mainWindow](const QUrl &url) {
        if (mainWindow)
            mainWindow->openUntrustedUrl(url);
    };
    mirantepages::KindRegistry kinds;
    mirantepages::registerKinds(kinds, pluginServices);

    // The services of pages outlive the window, and with it every page that
    // uses them, so they are made before it.
    // Every download, kept in the web data folder, so a second copy started
    // with --web-data keeps its own. Made before the profiles, so it outlives
    // their downloads. See docs/web-views.md#downloads.
    mirantepages::DownloadList downloads(webDataFolder + QStringLiteral("/downloads.json"));
    mirantepages::ProfileManager profiles(webDataFolder);
    QObject::connect(&profiles, &mirantepages::ProfileManager::downloadAccepted, &downloads,
                     &mirantepages::DownloadList::add);
    mirantepages::ViewPool pool;
    pool.setLimit(settings.hiddenPageLimit());
    mirantepages::PageUnloader unloader;
    const QDir localData(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    // Up to 1.8 the icons were kept by host alone in icons/, where one page
    // could give all its host's pages its own icon (decision 0091).
    if (localData.exists(QStringLiteral("icons")))
        QDir(localData.filePath(QStringLiteral("icons"))).removeRecursively();
    mirantepages::IconCache icons(localData.filePath(QStringLiteral("page-icons")));
    mirantepages::BrowserOpener opener;
    mirantepages::WebServices web;
    web.profiles = &profiles;
    web.pool = &pool;
    web.unloader = &unloader;
    web.icons = &icons;
    web.opener = &opener;
    web.downloads = &downloads;

    // The extension's server. Only the first instance on this computer gets
    // its name; the others leave the extension to it.
    mirantepages::ExtensionServer server(model, settings);
    server.setStore(&store);
    server.listen();
    opener.setExtension(&server);

    // The native messaging host's manifest for Chrome, which names the host
    // next to this executable. Unless Unregister in Settings turned it off,
    // a missing manifest, or one for another path after the app moved, is
    // written again. Only the instance that serves the extension registers,
    // so a second copy started with --web-data does not point Chrome to its
    // own host. See docs/browser-extension.md#installing-the-host.
    mirantepages::platform::HostRegistration registration(
        QString::fromLatin1(mirantepages::extension::kHostName),
        QString::fromLatin1(mirantepages::extension::kExtensionId),
        QCoreApplication::applicationDirPath() + QLatin1Char('/') + mirantepages::extension::hostExecutableName());
    if (server.isListening() && !settings.hostRegistrationOff()) {
        using State = mirantepages::platform::HostRegistration::State;
        const State state = registration.state();
        QString error;
        if ((state == State::NotRegistered || state == State::OtherPath) && !registration.registerHost(&error))
            qWarning("Cannot register the native messaging host: %s", qPrintable(error));
    }

    // Whether a newer version is out, from the latest release's update.json
    // on GitHub, at most once a day. MIRANTEPAGES_UPDATE_MANIFEST names
    // another manifest instead, such as a file:// address, to try the check
    // by hand. See docs/ui.md#updates.
    mirantepages::UpdateChecks::Options updateOptions = mirantepages::UpdateChecks::appOptions();
    const QString otherManifest = qEnvironmentVariable("MIRANTEPAGES_UPDATE_MANIFEST");
    if (!otherManifest.isEmpty())
        updateOptions.manifestUrl = QUrl::fromUserInput(otherManifest);
    mirantepages::UpdateChecks updates(settings, std::move(updateOptions));

    mirantepages::MainWindow window(model, store, settings, kinds, web);
    mainWindow = &window;
    window.setExtension(&server, &registration);
    window.setUpdateChecks(&updates);
    window.setPlugins(&pluginLibrary, &pluginSecrets, &pluginAccounts);
    // Where the window goes, to find out why it sometimes shows on another
    // monitor. See docs/ui.md#tray-and-global-hotkey.
    window.setWindowPlaceLog(webDataFolder + QStringLiteral("/window-places.log"));
    // A copy started with --web-data, such as a build being tried, says so in
    // its title and tray, and leaves starting at sign-in to the usual one.
    // See docs/decisions/0102-a-copy-with-its-own-web-data-says-so.md.
    if (parser.isSet(webDataOption))
        window.setOwnWebDataFolder(webDataFolder);
    // Pending writes reach the disk before the app quits.
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &store, &mirantepages::Store::flush);
    // The folder given with --workspace, else the last workspace used on this
    // computer if it is still a workspace, else the sample.
    window.openStartWorkspace(requested);
    // Started at sign-in, the window waits in the tray until it is called.
    // Windows and Linux pass --hidden; a macOS login item gets no arguments,
    // so the launch event tells. See
    // docs/decisions/0034-tray-global-hotkey-and-start-at-sign-in.md.
    const bool hidden = parser.isSet(hiddenOption);
    mirantepages::platform::loginitem::whenLaunched([&window, hidden](bool atSignIn) {
        if (hidden || atSignIn)
            window.startHidden();
        else
            window.show();
    });
    window.startTrayAndHotkey();
    updates.start();

    // The addresses go to the destination picker once the window is ready.
    opened.add(addresses);
    opened.setHandler([&window](const QList<QUrl> &urls) { window.addOpenedPages(urls); });

    // A later start handed over: open its workspace, if it gave one, and come
    // to the front. A dialog may hold entities of the open workspace, so the
    // workspace is not switched under it. The workspace already open is not
    // opened again. Its addresses wait for the picker.
    QObject::connect(&instance, &mirantepages::SingleInstance::activationRequested, &window,
                     [&window, &opened](const QString &folder, const QList<QUrl> &urls) {
                         const QString wanted = workspaceFolder(folder);
                         const bool other = !wanted.isEmpty()
                             && QDir(wanted).absolutePath() != QDir(window.workspace()).absolutePath();
                         if (other && !QApplication::activeModalWidget())
                             window.openWorkspace(wanted);
                         window.bringToFront();
                         opened.add(urls);
                     });
    // A start with --quit: quit as from the tray's Quit, which saves first.
    // The instance, and with it the connection that start waits on, goes
    // last, after everything else is saved and closed.
    QObject::connect(&instance, &mirantepages::SingleInstance::quitRequested, &app, &QCoreApplication::quit,
                     Qt::QueuedConnection);

    return QApplication::exec();
}
