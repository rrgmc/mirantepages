#pragma once

class QColor;
class QWidget;

namespace mirantepages::platform {

// Paints the window's title bar in colour, with its title in text, black or
// white. An invalid colour gives it the system's look again. Call it once the
// window has been shown, and again when it shows, since the system's window
// may be a new one. On Windows it needs Windows 11; before it, and on Linux,
// where the window manager draws the title bar, nothing happens.
void setTitleBarColour(QWidget *window, const QColor &colour, const QColor &text);

} // namespace mirantepages::platform
