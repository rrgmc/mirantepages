// Windows and Linux do not need the guard; macOS has AccessibilityGuard_macos.cpp.
#include "platform/AccessibilityGuard.h"

namespace mirantepages::platform {

bool installAccessibilityGuard()
{
    return false;
}

} // namespace mirantepages::platform
