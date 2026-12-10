#include "plugins/PluginManifest.h"

namespace mirantepages {

// Part A fills this in.
ManifestResult parseManifest(const QByteArray &json, const QSet<QString> &files, const PluginVersion &appVersion)
{
    (void)json;
    (void)files;
    (void)appVersion;
    return {std::nullopt, QStringLiteral("not implemented")};
}

bool isPluginId(const QString &id)
{
    (void)id;
    return false;
}

} // namespace mirantepages
