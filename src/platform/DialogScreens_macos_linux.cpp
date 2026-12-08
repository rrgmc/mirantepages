// Adapted from mirante-core src/platform/DialogScreens.cpp. Only Windows needs
// the fix; elsewhere Qt opens a dialog on its window's screen.
#include "platform/DialogScreens.h"

namespace mirantepages::platform {

void installDialogScreens() {}

} // namespace mirantepages::platform
