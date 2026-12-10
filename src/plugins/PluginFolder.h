#pragma once

#include "plugins/PluginSnapshot.h"
#include "plugins/PluginVersion.h"

#include <QString>

namespace mirantepages::plugins {

// Reads a debugging folder into a snapshot, with the archive's rules and
// limits, skipping names that start with "." and refusing symbolic links.
// Names use "/" on every system. Never null: a refused folder gives a
// snapshot with error set.
PluginSnapshotPtr readFolder(const QString &dir, const PluginVersion &appVersion);

} // namespace mirantepages::plugins
