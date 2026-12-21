// Adapted from favdir src/ui/WindowPlacement.h.
#pragma once

#include <QList>
#include <QMargins>
#include <QRect>
#include <QString>

// Where the main window goes for each monitor setup. A monitor switched off,
// or taken by a KVM switch, leaves the system, which moves the windows onto
// the monitors left; and Qt's saveGeometry() names the window's monitor by
// its place in the list of screens, which changes when a monitor leaves and
// returns. So the main window keeps one place per monitor setup and puts it
// on the screens there are. See
// docs/decisions/0101-the-window-keeps-a-place-per-monitor-setup.md.
namespace mirantepages::windowplacement {

// Names a monitor setup by the geometry of each screen, sorted, so that the
// same screens give the same name in any order: "2560x1080-2560+0,3440x1440+0+0".
QString setupKey(const QList<QRect> &screens);

// Where a window saved at `saved` (its geometry without the frame) goes on
// screens whose free areas are `available`, the primary screen's first.
// `frame` is the frame's width on each side. The window stays on the screen
// that holds its centre, else on the one it overlaps most; one on no screen
// is centred on the primary screen. It is made smaller if it does not fit,
// and moved so that its frame is inside that screen.
QRect placed(const QRect &saved, const QList<QRect> &available, const QMargins &frame);

} // namespace mirantepages::windowplacement
