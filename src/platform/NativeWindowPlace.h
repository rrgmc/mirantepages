#pragma once

#include <QString>

class QWidget;

namespace mirantepages::platform {

// The window's place as the system has it, for the window-place log: on
// Windows its frame rectangle, whether it is shown, maximised or minimised,
// and the monitor that holds it, such as
// "(163,140)-(1980,1217) hidden on \\.\DISPLAY1". Qt's own idea of the place
// can lag behind the system's. Empty elsewhere, or before the window has a
// native window. See docs/ui.md#tray-and-global-hotkey.
QString describeNativeWindowPlace(QWidget *window);

} // namespace mirantepages::platform
