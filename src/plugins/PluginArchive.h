#pragma once

#include "plugins/PluginSnapshot.h"
#include "plugins/PluginVersion.h"

#include <QByteArray>
#include <QString>

namespace mirantepages::plugins {

// The limits of docs/research/plugin-system.md#archive-rules.
inline constexpr qint64 kMaxArchiveBytes = 20 * 1024 * 1024;
inline constexpr int kMaxEntries = 2000;
inline constexpr qint64 kMaxEntryBytes = 20 * 1024 * 1024;
inline constexpr qint64 kMaxTotalBytes = 100 * 1024 * 1024;
inline constexpr int kMaxNameBytes = 512;
inline constexpr qint64 kMaxIconBytes = 256 * 1024;

// Reads an archive already in memory, by the archive rules, and checks its
// manifest. Never touches the disk. path is kept in the snapshot. Never null:
// a refused archive gives a snapshot with error set.
PluginSnapshotPtr readArchive(const QByteArray &bytes, const QString &path, const PluginVersion &appVersion);

} // namespace mirantepages::plugins
