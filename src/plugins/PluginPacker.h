#pragma once

#include "plugins/PluginVersion.h"

#include <QString>

namespace mirantepages::plugins {

// Checks the folder with readFolder(), then writes it to target through
// QSaveFile: entries sorted by name, deflated at level 6, with the DOS time
// 1980-01-01 00:00, so packing the same files twice gives the same bytes.
// Returns an error for people, empty on success. On an error the target is
// untouched.
QString pack(const QString &dir, const QString &target, const PluginVersion &appVersion);

} // namespace mirantepages::plugins
