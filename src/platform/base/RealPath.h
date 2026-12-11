#pragma once

#include <QString>

namespace mirantepages::platform {

// The absolute path of an existing file or folder with every link in it
// followed, with '/' separators: symbolic links everywhere, and on Windows
// also directory junctions and drives made with subst, which
// QFileInfo::canonicalFilePath() leaves as they are. Empty when the path
// does not exist. Implemented in RealPath_<system>.cpp.
QString realPath(const QString &path);

} // namespace mirantepages::platform
