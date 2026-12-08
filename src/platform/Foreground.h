// Adapted from mirante-core src/platform/Foreground.h.
#pragma once

namespace mirantepages::platform {

// Whether a window of this app is the one the user is working in. On Windows
// this asks the system, because Qt's activation state can lag behind when
// another application took the foreground. The global hotkey uses it to choose
// between hiding the app and bringing it to the front.
bool appIsInFront();

// Lets the running app take the foreground when a later start hands over to
// it, such as for a link. Windows gives the right to the process the user
// started, the later start, so it passes it on. Nothing elsewhere.
void allowOthersToTakeForeground();

// Whether a click on the tray icon takes the foreground from this app, so
// appIsInFront() cannot tell whether the click should hide it. True on
// Windows, where the click makes the taskbar the foreground window.
bool trayClickTakesForeground();

} // namespace mirantepages::platform
