# 0044. On macOS the main window follows the current Space

- Status: Proposed
- Date: 2026-12-08

## Context

macOS calls each desktop a Space. When an app is activated, AppKit switches to the Space its window is on. The app already gives windows hidden to the tray `NSWindowCollectionBehaviorMoveToActiveSpace` while they are shown again, and then removes it, as Mirante does ([decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md)). A window left open on another Space still took the user there when they brought the app to the front with the tray, the global hotkey, the Dock or the extension.

favdir, the user's other desktop app, had the same problem and fixed it by keeping the behaviour on its window.

## Decision

The main window keeps `NSWindowCollectionBehaviorMoveToActiveSpace` from the time it is first shown, as favdir's does (`platform::followActiveSpace`). Whenever the app is activated, the window comes to the current Space. Its modal dialogs are attached to it as child windows and come with it.

## Alternatives

- **Setting the behaviour only for the moment of activation**, as for hidden windows. Activation happens after the call that asks for it, so the behaviour would be removed before AppKit reads it.
- **Showing the window on every Space** (`CanJoinAllSpaces`). The window would stay in view on every desktop, even when the user is working in another app.

## Consequences

- The window can no longer be kept on a Space of its own: activating the app from another Space, even with Command-Tab, moves the window there.
- Windows and Linux are unchanged. favdir also moves its window to the current virtual desktop on Windows; that is not ported yet.
