#pragma once

#include "plugins/PluginVersion.h"

#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <optional>

namespace mirantepages {

// A plugin's manifest.json, checked. See
// docs/research/plugin-system.md#manifest.
struct PluginManifest {
    int manifestVersion = 0;
    QString id, name, entry, icon;   // icon may be empty
    PluginVersion version;
    std::optional<PluginVersion> minAppVersion;
    QUrl updateUrl;                  // may be empty
    QStringList hosts, permissions;  // as written, checked
    QJsonObject raw;                 // the whole object, unknown fields included
};

struct ManifestResult {
    std::optional<PluginManifest> manifest;
    QString error;   // for people, when manifest is empty
};

// Checks every rule of the manifest. files: the names of the plugin's file
// entries, to check that entry and icon name one. The icon's size limit is
// checked by the readers, which know the sizes. appVersion: this app's
// version, for minAppVersion.
ManifestResult parseManifest(const QByteArray &json, const QSet<QString> &files, const PluginVersion &appVersion);

// The id rule of manifests and of the workspace's plugin list:
// ^[a-z0-9][a-z0-9-]{0,63}$.
bool isPluginId(const QString &id);

// The rule of a manifest's hosts: a host name in lower case with at least
// one dot, without a port, scheme, path or wildcard.
bool isPluginHost(const QString &host);

} // namespace mirantepages
