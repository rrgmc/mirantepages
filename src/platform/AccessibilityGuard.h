#pragma once

namespace mirantepages::platform {

// On macOS, stops a crash in Qt's accessibility bridge. When an app that
// reads other apps' windows asks for a web page's element, Qt's Cocoa plugin
// (QMacAccessibilityElement, Qt 6.10.3) builds the element of a table cell
// from the cell's table and position, and checks neither. Qt WebEngine can
// give a cell without its table, and the app crashes. The guard makes Qt
// return no element for a cell without its table, or with a position outside
// it. On Windows and Linux it does nothing. See docs/external-bugs.md and
// decision 0065.

// Installs the guard. main.cpp calls it once, after the QApplication exists,
// so that Qt's Cocoa plugin is loaded. Returns whether the guard is in place:
// false on Windows and Linux, and on macOS when the plugin is not loaded, as
// under the offscreen platform, or when Qt no longer has the method it wraps.
// Later calls return the first call's result once it is true.
bool installAccessibilityGuard();

} // namespace mirantepages::platform
