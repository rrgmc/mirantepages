// Adapted from mirante-core src/platform/Platform.h, its setAppIcon().
#pragma once

namespace mirantepages::platform {

// Sets the window icon of every window from the PNG files compiled in as
// :/app/mirantepages-<size>.png. Does nothing on macOS, where the bundle's
// .icns is the icon. Call it once, after the QApplication is made.
void setAppIcon();

} // namespace mirantepages::platform
