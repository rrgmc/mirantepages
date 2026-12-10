#pragma once

#include <QString>
#include <QVariantList>

namespace mirantepages::platform {

// True when the Dock keeps this app: one of persistentApps has both its bundle
// identifier and its bundle path. persistentApps is the value of the key
// persistent-apps in the Dock's preferences, com.apple.dock, as a list of maps.
// In each entry, tile-data holds bundle-identifier and file-data. file-data
// holds _CFURLString, with _CFURLStringType 15 for a file URL or 0 for a path.
// The key is not documented, so anything unexpected counts as not kept.
//
// Only Tray_macos.mm reads the Dock's preferences. The matching is shared
// code, so it is tested on every system. See
// docs/decisions/0063-a-pinned-app-stays-in-the-dock-while-hidden.md.
bool dockKeepsApp(const QVariantList &persistentApps, const QString &bundleIdentifier, const QString &bundlePath);

} // namespace mirantepages::platform
