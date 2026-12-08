// Windows has CurrentDesktop_windows.cpp. macOS moves windows between Spaces
// in ActiveSpace_macos.mm instead; Linux leaves this to the desktop.
#include "platform/CurrentDesktop.h"

#include <QtGlobal>

namespace mirantepages::platform {

void moveToCurrentDesktop(QWidget *window)
{
    Q_UNUSED(window);
}

bool isOnCurrentDesktop(QWidget *window)
{
    Q_UNUSED(window);
    return true;
}

void installDialogsOnOwnersDesktop() {}

} // namespace mirantepages::platform
