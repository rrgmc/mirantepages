// Adapted from favdir src/ui/WinDesktop.h.
#pragma once

class QWidget;

namespace mirantepages::platform {

// Windows virtual desktops. A window keeps the virtual desktop it was on, so
// bringing it to the front from another desktop, or showing it again from the
// tray, leaves it and its dialogs out of sight on the old one. On macOS,
// ActiveSpace.h does this for Spaces. See docs/ui.md#tray-and-global-hotkey.

// Moves the window to the virtual desktop the user is looking at, and
// activates it there if it moved. Call it once the window shows. Windows shows
// every virtual desktop on all monitors at once, so there is one current
// desktop. It is read from another application's window on it: the foreground
// window, else the topmost visible one, else a window made for the purpose.
// Elsewhere it does nothing.
void moveToCurrentDesktop(QWidget *window);

// Whether the window is on the virtual desktop the user is looking at. True
// outside Windows.
bool isOnCurrentDesktop(QWidget *window);

// Keeps every dialog on the virtual desktop of the window that owns it: a
// dialog that opens on another desktop is moved to its owner's and activated.
// main.cpp calls it once, after the QApplication exists. Elsewhere it does
// nothing.
void installDialogsOnOwnersDesktop();

} // namespace mirantepages::platform
