#include "platform/base/RealPath.h"

#include <QFileInfo>

namespace mirantepages::platform {

// Here symbolic links are the only links, and Qt follows them.
QString realPath(const QString &path) { return path.isEmpty() ? QString() : QFileInfo(path).canonicalFilePath(); }

} // namespace mirantepages::platform
