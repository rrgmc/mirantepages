// Adapted from mirante-core src/platform/Foreground.cpp, its Windows part.
#include "platform/Foreground.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mirantepages::platform {

// Qt's activation state can lag behind when another application took the
// foreground, so this asks the system.
bool appIsInFront()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

void allowOthersToTakeForeground() { AllowSetForegroundWindow(ASFW_ANY); }

bool trayClickTakesForeground() { return true; }

} // namespace mirantepages::platform
