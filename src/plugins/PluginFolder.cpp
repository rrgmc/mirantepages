#include "plugins/PluginFolder.h"

namespace mirantepages::plugins {

// Part A fills this in.
PluginSnapshotPtr readFolder(const QString &dir, const PluginVersion &appVersion)
{
    (void)appVersion;
    auto snapshot = std::make_shared<PluginSnapshot>();
    snapshot->source = PluginSnapshot::Source::Debugging;
    snapshot->path = dir;
    snapshot->error = QStringLiteral("not implemented");
    return snapshot;
}

} // namespace mirantepages::plugins
