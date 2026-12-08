// Adapted from mirante-core src/platform/LoginItem.cpp: what Windows and
// Linux share. Their sign-in entries pass --hidden, so they need no approval
// and no launch event. macOS has LoginItem_macos.mm.
#include "platform/LoginItem.h"

namespace mirantepages::platform::loginitem {

bool isSupported() { return true; }

bool needsApproval() { return false; }

void openSystemSettings() {}

void whenLaunched(std::function<void(bool)> callback) { callback(false); }

} // namespace mirantepages::platform::loginitem
