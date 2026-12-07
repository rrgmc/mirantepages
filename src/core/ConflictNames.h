// Adapted from mirante-core src/core/ConflictNames.h.
#pragma once

#include <QString>

namespace mirantepages::conflicts {

// For a conflict copy such as "<uuid> (conflicted copy).json", the original file
// name "<uuid>.json". Empty for a file that is not a conflict copy.
QString originalOf(const QString &fileName);

} // namespace mirantepages::conflicts
