// Windows has NativeWindowPlace_windows.cpp. Elsewhere Qt's place is the one
// the log shows.
#include "platform/NativeWindowPlace.h"

#include <QtGlobal>

namespace mirantepages::platform {

QString describeNativeWindowPlace(QWidget *window)
{
    Q_UNUSED(window);
    return {};
}

} // namespace mirantepages::platform
