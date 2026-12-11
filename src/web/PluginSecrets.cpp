#include "web/PluginSecrets.h"

#include "core/DeviceSettings.h"
#include "web/SecretStore.h"

namespace mirantepages {

// Skeleton: part B of docs/plans/m8-plugins-network.md implements this.

struct PluginSecrets::Private {
    Private(SecretStore &s, DeviceSettings &ds) : store(s), settings(ds) {}
    SecretStore &store;
    DeviceSettings &settings;
    QString workspace;
};

PluginSecrets::PluginSecrets(SecretStore &store, DeviceSettings &settings, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>(store, settings))
{
}

PluginSecrets::~PluginSecrets() = default;

void PluginSecrets::setWorkspace(const QString &workspaceId) { d->workspace = workspaceId; }

QString PluginSecrets::workspace() const { return d->workspace; }

void PluginSecrets::get(const QString &workspaceId, const QString &pluginId, const QString &name, QObject *owner,
                        std::function<void(const SecretAnswer &)> done)
{
    (void)workspaceId;
    (void)pluginId;
    (void)name;
    (void)owner;
    (void)done;
}

void PluginSecrets::set(const QString &workspaceId, const QString &pluginId, const QString &name,
                        const QString &value, QObject *owner, std::function<void(const SecretAnswer &)> done)
{
    (void)workspaceId;
    (void)pluginId;
    (void)name;
    (void)value;
    (void)owner;
    (void)done;
}

void PluginSecrets::remove(const QString &workspaceId, const QString &pluginId, const QString &name,
                           QObject *owner, std::function<void(const SecretAnswer &)> done)
{
    (void)workspaceId;
    (void)pluginId;
    (void)name;
    (void)owner;
    (void)done;
}

bool PluginSecrets::hasSecrets(const QString &pluginId) const
{
    return !d->settings.pluginSecretWorkspaces(pluginId).isEmpty();
}

QStringList PluginSecrets::pluginsWithSecrets() const { return d->settings.pluginsWithSecretNames(); }

void PluginSecrets::forget(const QString &pluginId, QObject *owner, std::function<void(const QString &error)> done)
{
    (void)pluginId;
    (void)owner;
    (void)done;
}

} // namespace mirantepages
