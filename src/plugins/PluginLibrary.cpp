#include "plugins/PluginLibrary.h"

#include "core/DeviceSettings.h"

namespace mirantepages {

// Part A fills this in.

QString pluginStateReason(const PluginEntry &entry)
{
    (void)entry;
    return {};
}

struct PluginLibrary::Private {
    QString folder;
    DeviceSettings &settings;
    PluginVersion appVersion;
    bool enabled = false;
};

PluginLibrary::PluginLibrary(QString folder, DeviceSettings &settings, PluginVersion appVersion, QObject *parent)
    : QObject(parent), d(new Private{std::move(folder), settings, std::move(appVersion)})
{
}

PluginLibrary::~PluginLibrary() = default;

void PluginLibrary::setEnabled(bool on)
{
    d->enabled = on;
    emit changed();
}

bool PluginLibrary::isEnabled() const { return d->enabled; }
std::vector<PluginEntry> PluginLibrary::all() const { return {}; }
std::optional<PluginEntry> PluginLibrary::find(const QString &) const { return std::nullopt; }
PluginSnapshotPtr PluginLibrary::snapshotForLoad(const QString &) { return nullptr; }
PluginSnapshotPtr PluginLibrary::served(const QString &) const { return nullptr; }
bool PluginLibrary::isReading() const { return false; }

InstallCheck PluginLibrary::check(const QString &) const
{
    InstallCheck result;
    result.error = QStringLiteral("not implemented");
    return result;
}

QString PluginLibrary::install(const InstallCheck &) { return QStringLiteral("not implemented"); }
QString PluginLibrary::uninstall(const QString &) { return QStringLiteral("not implemented"); }
QStringList PluginLibrary::debugFolders() const { return d->settings.debugPluginFolders(); }
QString PluginLibrary::addDebugFolder(const QString &) { return QStringLiteral("not implemented"); }
void PluginLibrary::removeDebugFolder(const QString &) {}
void PluginLibrary::setKnownWorkspaces(const QStringList &) {}
void PluginLibrary::setWorkspacePlugins(const std::vector<WorkspacePlugin> &) {}
std::vector<PluginLibrary::WorkspaceUse> PluginLibrary::workspaceUses() const { return {}; }
std::optional<PluginVersion> PluginLibrary::newerInWorkspace(const QString &) const { return std::nullopt; }
void PluginLibrary::noteUsed(const QString &) {}
PluginVersion PluginLibrary::appVersion() const { return d->appVersion; }

} // namespace mirantepages
