#include "plugins/PluginArchive.h"

namespace mirantepages::plugins {

// Part A fills this in.
PluginSnapshotPtr readArchive(const QByteArray &bytes, const QString &path, const PluginVersion &appVersion)
{
    (void)bytes;
    (void)appVersion;
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->path = path;
    snapshot->error = QStringLiteral("not implemented");
    return snapshot;
}

} // namespace mirantepages::plugins
