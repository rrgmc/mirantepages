#include "platform/base/AppFolders.h"

namespace mirantepages::platform {

// Stubs for T0; T5 implements them.
QString packagedExtensionFolder(const QString &appDir) { return appDir; }
QString extensionFolder(const QString &appDir) { return packagedExtensionFolder(appDir); }
bool runsFromTemporaryPlace(const QString &) { return false; }

} // namespace mirantepages::platform
