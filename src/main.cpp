// Adapted from mirante-core src/main.cpp.
#include "Version.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"
#include "platform/AttachedDialogs.h"
#include "platform/DialogScreens.h"
#include "ui/AppStyle.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>

#include <memory>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral(MP_APP_NAME));
    QApplication::setOrganizationName(QStringLiteral(MP_ORGANISATION));
    QApplication::setApplicationVersion(QStringLiteral(MP_VERSION));
    QApplication::setStyle(new mirantepages::AppStyle);
    // On macOS, dialogs stay attached to their window.
    mirantepages::platform::installAttachedDialogs();
    // On Windows, dialogs open on the screen of their window.
    mirantepages::platform::installDialogScreens();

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
    parser.process(app);

    mirantepages::Model model;
    mirantepages::Store store(model);
    // The device settings come after the application and organisation names,
    // which choose where QSettings keeps them.
    const auto ownedSettings = parser.isSet(settingsOption)
        ? std::make_unique<mirantepages::DeviceSettings>(parser.value(settingsOption))
        : std::make_unique<mirantepages::DeviceSettings>();
    mirantepages::DeviceSettings &settings = *ownedSettings;
    mirantepages::KindRegistry kinds;
    mirantepages::registerKinds(kinds);

    mirantepages::MainWindow window(model, store, settings, kinds);
    // The folder given with --workspace, else the last workspace used on this
    // computer if it is still a workspace, else the sample.
    window.openStartWorkspace(parser.isSet(workspaceOption) ? parser.value(workspaceOption) : QString());
    window.show();
    return QApplication::exec();
}
