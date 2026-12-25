# 0109. Settings can give the window's frame a colour

- Status: Accepted
- Date: 2026-12-25

## Context

With many windows open, Mirante Pages looks like any other window, since it takes the system's colours. Slack, for example, is easy to find because its frame has a colour of its own. The user asked for the same: a colour for the window, but not for its body.

## Decision

Settings, in its Window section, has **Window colour**: None (the default) or any colour. It paints the frame: the title bar, the menu bar inside the window, the toolbar and the sidebar. "Colour the sidebar's tree too" leaves the tree out when it is off.

- It is kept in `DeviceSettings` under `window/colour` as `#rrggbb`, with no key for None.
- "Colour the sidebar's tree too" is on by default. It is kept under `window/colourOnTree`.
- Only the frame's widgets get a palette with the colour (`framecolour::palette()`). The application's palette stays as it is.
- The colour is used as chosen, in light and dark appearance. The text on it is black or white, by contrast.
- `platform::setTitleBarColour()` paints the title bar: with a transparent title bar over the window's background on macOS, and with the desktop window manager's caption colour on Windows 11.

## Alternatives

- **Change `QPalette::Window` of the application.** Every dialog, tab strip and page toolbar would take the colour too, and the group colours mixed into it would no longer be recognisable.
- **A light tint instead of the colour itself.** It would look calmer, but it would not stand out among other windows, which is the purpose.
- **Draw the title bar in the app.** It would work on Linux too, but the app would have to copy the behaviour of every system's title bar.

## Consequences

- The window is easy to find, also in Mission Control and the task switcher.
- A new widget on the frame must take its colours from its own palette, not from `QApplication::palette()`.
- The title bar keeps the system's colour on Windows 10 and Linux.
