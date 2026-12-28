# 0082. A click on the Dock icon can hide the app

- Status: Superseded in part by 0112
- Date: 2026-12-11

## Context

On macOS, a click on the Dock icon of a running app brings it to the front. Nothing on macOS hides an app from the Dock. The user wants the Dock icon to show and hide the app, as the tray icon and the global hotkey do ([decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md)).

Every Dock click on a running app sends the reopen Apple event, which the tray already handles to bring a hidden window back. The event does not say whether the app was active before the click. A click on an app that is not active first makes it active, then sends the event.

## Decision

- **A device setting, off by default:** "Clicking the Dock icon hides Mirante Pages when it is in front", stored as `window/dockClickHides`. Settings… shows it only on macOS, and only when the tray is present.
- **When it is on, a Dock click hides the app to the tray** if the app was already active and its main window is shown and not minimised. It hides as the tray and the hotkey hide it, with the same Dock behaviour ([decision 0063](0063-a-pinned-app-stays-in-the-dock-while-hidden.md)). An open modal dialog stays, as with the hotkey.
- **The app tells a click on an active app by time.** It notes when it last became active. A reopen event within half a second of that is the click that activated it, so the app does not hide.

## Alternatives

- **Always on.** Apple's guidelines describe no Dock click that hides an app, so most Mac users would not expect it.
- **Minimise instead of hide.** The next Dock click would then need to restore that window, and the pages would stay loaded, unlike a hidden app.
- **Replace Qt's application delegate** to use `applicationShouldHandleReopen:hasVisibleWindows:`. It carries the same information as the Apple event the tray already handles, and Qt owns that delegate.

## Consequences

- Opening the app again from the Finder while it is in front also hides it, since macOS sends the same event.
- A Dock click that comes within half a second of the app becoming active, such as right after Command-Tab, does not hide it.
- Windows and Linux are unchanged.
