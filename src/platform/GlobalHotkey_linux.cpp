// Adapted from mirante-core src/platform/GlobalHotkey.cpp, its Linux check.
#include "platform/GlobalHotkey.h"

#include <QGuiApplication>
#include <QHotkey>

namespace mirantepages::platform {

bool GlobalHotkey::isSupported()
{
    // Qt's offscreen platform says it has X11, but without an X server its
    // display is null, and QHotkey crashes on it. QHotkey also says Wayland
    // is not supported.
    if (QGuiApplication::platformName() == QLatin1String("offscreen"))
        return false;
    return QHotkey::isPlatformSupported();
}

} // namespace mirantepages::platform
