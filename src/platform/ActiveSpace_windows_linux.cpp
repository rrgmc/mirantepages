// Adapted from mirante-core src/platform/ActiveSpace.cpp. Windows and Linux
// show a window on the current desktop by themselves; macOS has
// ActiveSpace_macos.mm.
#include "platform/ActiveSpace.h"

namespace mirantepages::platform {

void showOnActiveSpace(const QList<QWidget *> &windows)
{
    Q_UNUSED(windows);
}

void bringToActiveSpace(QWidget *window)
{
    Q_UNUSED(window);
}

void showColourPanelOnActiveSpace() {}

} // namespace mirantepages::platform
