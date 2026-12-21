# 0101. The main window keeps a place per monitor setup

- Status: Proposed
- Date: 2026-12-21

## Context

The main window's place was saved with Qt's `saveGeometry()` and put back at start with `restoreGeometry()`. Those bytes hold the window's rectangle and the number of its screen in `QGuiApplication::screens()`. A monitor switched off, or taken by a KVM switch, leaves the system, and when it returns the order of the screens can change. `restoreGeometry()` then finds the wrong screen and moves a window that does not fit it onto that screen, shrunk. It was seen with a wide monitor and a smaller one left of it: a window saved on the wide one opened shrunk on the smaller one after a monitor left and came back.

While a monitor is away, Windows moves every window onto the monitors left, hidden ones too, and does not move hidden ones back. A place saved then belongs to the monitors left, not to the full setup. Hiding to the tray already returns the window to where it was hidden ([pull request 112](https://github.com/rrgmc/mirantepages/pull/112)); this decision is about the place saved for the next start.

## Decision

- **One place per monitor setup.** A setup is named by the geometry of every screen, sorted: `2560x1080-2560+0,3440x1440+0+0`. For each, the device settings keep the window's normal geometry, without the frame, and whether it is maximised, under `window/placements/<setup>`; `window/lastSetup` names the setup saved last. A setup never seen starts from the last one.
- **Put on the screens there are.** `windowplacement::placed()`, a function of rectangles only, puts the saved rectangle on the screen that holds its centre, else on the one it overlaps most, else centred on the primary screen; it makes the window smaller if it does not fit, then moves its frame inside that screen's free area. It is tested with a screen at negative coordinates. This is what favdir's `WindowPlacement` does, and the personal-ai-shared Qt 6 guide describes.
- **No save while hidden after the setup changed.** The system may have moved the window. Hidden to the tray with the same setup, the place saved is the one the window was hidden at. Brought back from the tray after the setup changed, the window goes to the place saved for the setup there is now.
- **Older settings.** The `saveGeometry()` bytes of version 1.11.1 and earlier are read at start while no place is saved, and removed at the first save.

## Alternatives

- **Keep `restoreGeometry()` and check its result.** The bytes name the screen by its number, which is what goes stale; checking afterwards cannot tell which monitor was meant.
- **Save the screen's name with the rectangle.** Monitors of one model can share a name, and a KVM switch can report a different one; the geometry of the screens names the setup the place was saved for.
- **One place for all setups, kept on the screens there are.** A window saved on a monitor that is away would move to the primary screen and be saved there, losing its place for when the monitor returns.

## Consequences

- The settings gain one entry per monitor setup the app has run on; there are few.
- A window on a monitor that has gone opens on the primary screen, centred.
- Fullscreen is not kept; the main window has no fullscreen mode.
