// Adapted from mirante-core src/platform/Platform.h, its setAppIcon().
#pragma once

namespace mirantepages::platform {

// Sets the window icon of every window from the PNG files compiled in as
// :/app/mirantepages-<size>.png. Does nothing on macOS, where the bundle's
// .icns is the icon. On Linux it also names the desktop file,
// mirantepages.desktop, so Wayland matches the windows to it. Call it once,
// after the QApplication is made.
void setAppIcon();

} // namespace mirantepages::platform
