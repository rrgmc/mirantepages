// Adapted from mirante-core src/platform/Foreground.cpp.
#include "platform/Foreground.h"

#include <QApplication>

namespace mirantepages::platform {

bool appIsInFront() { return QApplication::activeWindow() != nullptr; }

void allowOthersToTakeForeground() {}

bool trayClickTakesForeground() { return false; }

} // namespace mirantepages::platform
