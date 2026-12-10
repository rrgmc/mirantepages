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

- **macOS.** When the app brings itself to the front, for the tray, the global hotkey, a second start or the extension, the main window gets `NSWindowCollectionBehaviorMoveToActiveSpace` just before it is raised (`platform::bringToActiveSpace`), so it comes to the current Space. Its modal dialogs are attached to it as child windows and come with it. The behaviour is removed a moment after the app becomes active, or after two seconds if it does not, because macOS brings a window that has it back to the active Space when the user moves it to another one. Command-Tab and the Dock activate the app without it, so they switch to the window's Space, as for other apps.
- **Windows.** Bringing the app to the front moves the main window to the current virtual desktop with `IVirtualDesktopManager` (`platform::moveToCurrentDesktop`). Windows has no call that names the current desktop, so it is read from another application's window on it: the foreground window, else the topmost visible one, else a hidden window made for the purpose. A dialog that opens on another desktop than its window's is moved to its window's (`platform::installDialogsOnOwnersDesktop`).
- **The tray icon on Windows.** A click on it makes the taskbar the foreground window, so the app cannot tell whether it was in front. A click hides the app when its window shows on the current virtual desktop, and brings it to the front otherwise.

## Alternatives

- **On macOS, removing the behaviour right after the call that activates the app**, as for hidden windows. Activation happens after that call, so the behaviour would be gone before AppKit reads it. It is removed once the app is active instead.
- **On macOS, giving the window the behaviour whenever the app is in the background**, as the app first did. Command-Tab then brought the window to the current Space instead of switching to its Space, unlike every other app. Moving the window to another Space in Mission Control while another app was in front did not work: macOS brought it back.
- **On macOS, keeping the behaviour on the window all the time**, as favdir does. The user could not move the window to another Space: it went back to the Space they moved it from.
- **On macOS, showing the window on every Space** (`CanJoinAllSpaces`). The window would stay in view on every desktop, even when the user is working in another app.
- **On Windows, the window that was in the foreground before showing**, as favdir did first. After a click on the tray icon or on the empty desktop, that window is the taskbar or the desktop, which belong to no virtual desktop.

## Consequences

- On macOS the tray, the global hotkey, a second start and the extension move the window to the current Space. Command-Tab and the Dock switch to the window's Space instead.
- On macOS the user can move the window to another Space at any time, except during the moment after the app brings itself to the front.
- On Windows, activating the app with Alt+Tab or the taskbar still switches to the window's virtual desktop, as Windows does for every app.
- Linux is unchanged.
