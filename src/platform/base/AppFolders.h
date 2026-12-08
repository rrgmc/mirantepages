#pragma once

#include <QString>

namespace mirantepages::platform {

// Where a package puts the built Chrome extension, from the app's own folder,
// QCoreApplication::applicationDirPath(). See decision 0029 and
// docs/browser-extension.md#installing-the-extension.
//
// macOS: when appDir ends in ".app/Contents/MacOS", the bundle's
// Contents/Resources/extension. Otherwise, and on Windows and Linux, the
// folder "extension" beside appDir: appDir/../extension, cleaned.
QString packagedExtensionFolder(const QString &appDir);

// The folder Install the Extension… shows: the packaged folder when it holds
// a manifest.json; else the source tree's extension/dist when it holds one,
// from the compile definition MP_EXTENSION_DIST_DIR, so a build from the
// source tree points Chrome at what `task extension` builds; else the
// packaged folder, which the dialog then reports as missing.
QString extensionFolder(const QString &appDir);

// Whether appDir is in a place macOS or the user's download will not keep:
// a read-only disk image under /Volumes/, or a path App Translocation made,
// which holds "/AppTranslocation/". A writable disk under /Volumes/ is not
// temporary. The dialog then says to move the app to
// Applications first. False on Windows and Linux.
bool runsFromTemporaryPlace(const QString &appDir);

} // namespace mirantepages::platform
