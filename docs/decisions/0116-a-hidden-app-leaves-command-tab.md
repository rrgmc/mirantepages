# 0116. A hidden app leaves Command-Tab, also when kept in the Dock

- Status: Accepted
- Date: 2027-01-01
- Supersedes: [0063](0063-a-pinned-app-stays-in-the-dock-while-hidden.md)

## Context

Since [decision 0063](0063-a-pinned-app-stays-in-the-dock-while-hidden.md), an app that the user keeps in the Dock stayed a regular app while hidden to the tray, so that the Dock kept the dot of a running app. A regular app is also in the Command-Tab switcher, and in window switchers such as AltTab. The user closed the window and still found the app there, unlike Mirante, favdir and High Raven, which always leave it.

macOS ties the two together: a regular app has the dot and the place in Command-Tab, and an accessory app has neither.

## Decision

- **The app always becomes an accessory while hidden to the tray,** whether or not the user keeps it in the Dock. It leaves Command-Tab, as [decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md) first had it.
- **A kept icon stays in the Dock without its dot.** A click on it brings the window back.
- **The app no longer reads the Dock's preferences,** so `DockPins` is removed.
- **Minimizing is unchanged.** A minimized window stays in Command-Tab, as macOS does for every app.

## Alternatives

- **A setting to keep the dot.** One more option to explain, for a mark that the menu bar icon already replaces.
- **Hide to the tray when minimized too,** as High Raven can. The user chose to keep the minimize of macOS, as in favdir and Mirante.

## Consequences

- The Dock no longer shows that a hidden app runs. The menu bar icon does.
- Command-Tab no longer brings a hidden app back. The Dock, the menu bar icon, the global hotkey and a second start do.
- The app no longer depends on `persistent-apps`, an undocumented key.
