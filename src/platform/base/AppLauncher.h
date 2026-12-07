#pragma once

#include <QString>

namespace mirantepages::platform {

// What the native messaging host starts when the extension asks for
// startApp: the app's executable, which is next to the host. hostDir is the
// host's own folder, QCoreApplication::applicationDirPath().
//
// macOS: when hostDir ends in ".app/Contents/MacOS", the bundle, opened with
// /usr/bin/open so the app starts as an app; otherwise hostDir/mirantepages.
// Windows: hostDir/mirantepages.exe. Linux: hostDir/mirantepages.
// See docs/plans/m4-browser-extension.md#applauncher.
QString appExecutable(const QString &hostDir);

// Starts the app detached. False when it could not be started.
bool launchApp(const QString &hostDir);

// What executables' names end in: ".exe" on Windows, else nothing.
QString executableSuffix();

} // namespace mirantepages::platform
