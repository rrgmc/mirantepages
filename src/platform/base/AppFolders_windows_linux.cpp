#include "platform/base/AppFolders.h"

namespace mirantepages::platform {

// Only macOS starts apps from a disk image or a translocated copy.
bool runsFromTemporaryPlace(const QString &) { return false; }

} // namespace mirantepages::platform
