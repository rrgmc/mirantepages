// Adapted from mirante-core src/platform/ActiveSpace.h.
#pragma once

#include <QList>

class QWidget;

namespace mirantepages::platform {

// On macOS, makes the given windows appear on the current desktop (Space)
// the next time they are shown, instead of on the desktop they were on when
// they were hidden. The windows keep the normal behaviour once they are on
// screen. Call it before showing them. On Windows and Linux it does nothing.
// See docs/ui.md#tray-and-global-hotkey.
void showOnActiveSpace(const QList<QWidget *> &windows);

// On macOS, makes the window come to the current desktop (Space) each time
// the app is activated, as by the tray, the global hotkey or the Dock,
// instead of switching to the desktop the window is on. Without it, a window
// left open on another desktop takes the user there. While the app is in
// front, the user can still move the window to another desktop. Call it once
// the window has been shown; later calls do nothing. On Windows and Linux it
// does nothing.
// Adapted from favdir src/ui/MacApp.mm moveToActiveSpace.
void followActiveSpace(QWidget *window);

// On macOS, makes the system's colour picker, which QColorDialog shows, open
// on the current desktop (Space). macOS keeps one colour picker for the app
// and shows it again on the desktop it was last on, which takes the user
// there while the picker blocks the app's other windows. Call it before
// QColorDialog::getColor. On Windows and Linux it does nothing.
void showColourPanelOnActiveSpace();

} // namespace mirantepages::platform
