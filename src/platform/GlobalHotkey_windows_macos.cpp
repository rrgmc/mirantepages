// Adapted from mirante-core src/platform/GlobalHotkey.cpp.
#include "platform/GlobalHotkey.h"

#include <QHotkey>

namespace mirantepages::platform {

bool GlobalHotkey::isSupported() { return QHotkey::isPlatformSupported(); }

} // namespace mirantepages::platform
