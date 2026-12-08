# 0044. The main window comes to the current desktop

- Status: Proposed
- Date: 2026-12-08

## Context

macOS calls each desktop a Space; Windows calls it a virtual desktop. Both keep a window on the desktop it was on.

- **macOS.** When an app is activated, AppKit switches to the Space its window is on. The app already gives windows hidden to the tray `NSWindowCollectionBehaviorMoveToActiveSpace` while they are shown again, and then removes it, as Mirante does ([decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md)). A window left open on another Space still took the user there when they brought the app to the front with the tray, the global hotkey, the Dock or the extension.
- **Windows.** A window shown again from the tray, or brought to the front, stays on its virtual desktop, out of sight. So do the dialogs it opens.

favdir, the user's other desktop app, had the same problems and fixed them on both systems.

## Decision

The app does as favdir does.

- **macOS.** Once the main window is first shown, it has `NSWindowCollectionBehaviorMoveToActiveSpace` while the app is in the background (`platform::followActiveSpace`). Whenever the app is activated, the window comes to the current Space. Its modal dialogs are attached to it as child windows and come with it. The behaviour is removed a moment after the app becomes active, because macOS brings a window that has it back to the active Space when the user moves it to another one.
- **Windows.** Bringing the app to the front moves the main window to the current virtual desktop with `IVirtualDesktopManager` (`platform::moveToCurrentDesktop`). Windows has no call that names the current desktop, so it is read from another application's window on it: the foreground window, else the topmost visible one, else a hidden window made for the purpose. A dialog that opens on another desktop than its window's is moved to its window's (`platform::installDialogsOnOwnersDesktop`).
- **The tray icon on Windows.** A click on it makes the taskbar the foreground window, so the app cannot tell whether it was in front. A click hides the app when its window shows on the current virtual desktop, and brings it to the front otherwise.

## Alternatives

- **On macOS, setting the behaviour only for the moment of activation**, as for hidden windows. Activation happens after the call that asks for it, so the behaviour would be removed before AppKit reads it.
- **On macOS, keeping the behaviour on the window all the time**, as favdir does. The user could not move the window to another Space: it went back to the Space they moved it from.
- **On macOS, showing the window on every Space** (`CanJoinAllSpaces`). The window would stay in view on every desktop, even when the user is working in another app.
- **On Windows, the window that was in the foreground before showing**, as favdir did first. After a click on the tray icon or on the empty desktop, that window is the taskbar or the desktop, which belong to no virtual desktop.

## Consequences

- On macOS the window can no longer be kept on a Space of its own: activating the app from another Space, even with Command-Tab, moves the window there.
- On macOS the user can move the window to another Space while the app is in front. Moving it in Mission Control while another app is in front may not work.
- On Windows, activating the app with Alt+Tab or the taskbar still switches to the window's virtual desktop, as Windows does for every app.
- Linux is unchanged.
