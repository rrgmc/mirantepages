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

// On macOS, makes a window that is on screen come to the current desktop
// (Space) when the app brings itself to the front, as for the tray, the global
// hotkey, a second start or the extension, instead of switching to the desktop
// the window is on. Call it just before raising and activating the window. The
// window keeps the normal behaviour a moment after the app is in front, so
// Command-Tab and the Dock still switch to the window's desktop, as for other
// apps, and the user can move the window to another desktop. On Windows and
// Linux it does nothing.
void bringToActiveSpace(QWidget *window);

// On macOS, makes the system's colour picker, which QColorDialog shows, open
// on the current desktop (Space). macOS keeps one colour picker for the app
// and shows it again on the desktop it was last on, which takes the user
// there while the picker blocks the app's other windows. Call it before
// QColorDialog::getColor. On Windows and Linux it does nothing.
void showColourPanelOnActiveSpace();

} // namespace mirantepages::platform
