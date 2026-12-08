// Adapted from mirante-core src/platform/Foreground.h.
#pragma once

namespace mirantepages::platform {

// Whether a window of this app is the one the user is working in. On Windows
// this asks the system, because Qt's activation state can lag behind when
// another application took the foreground. The global hotkey uses it to choose
// between hiding the app and bringing it to the front.
bool appIsInFront();

} // namespace mirantepages::platform
