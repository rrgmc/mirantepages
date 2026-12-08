# 0034. A tray icon, a global hotkey and starting at sign-in, as in Mirante

- Status: Proposed
- Date: 2026-12-08

## Context

Mirante Pages had no tray. Closing the main window quit the app, and the app came back only by starting it again. The user wants the Window options of Mirante's settings in Mirante Pages: a global hotkey, "Closing the window keeps Mirante running in the tray" and "Start Mirante when I sign in". Mirante's decisions 0075, 0076, 0106, 0107 and 0108 describe how Mirante does this.

## Decision

- **A tray icon** in the Windows notification area, the macOS menu bar or the Linux system tray. A click shows or hides the app. Its menu has Show Mirante Pages, Settings… and Quit. On macOS it is a native status item, copied from Mirante, because `QSystemTrayIcon` aborts on recent macOS when clicked, a bug fixed only in Qt 6.12. The menu bar icon is a bookmark, drawn as a template image. While hidden, the app leaves the Dock.
- **Closing the window quits by default,** as before and as in Mirante's decision 0107. The device setting `window/closeToTray`, "Closing the window keeps Mirante Pages running in the tray", makes a close hide the app instead. File > Quit and the tray's Quit always quit.
- **Hiding** saves the edits, the window's place and the open tabs, then hides the main window and the other open windows, such as detached windows. They come back together. The pages of every hidden window freeze, as [decision 0029](0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md) does for a minimised window. An open modal dialog is never hidden; the hotkey and the tray bring it to the front instead.
- **A global hotkey** shows or hides the app. If a window of the app is in front, it hides the app. Otherwise it brings the app to the front. Settings… can change or clear it. It uses QHotkey 1.5.0, fetched at configure time and built static, as Mirante does.
- **The default hotkey is Control+Shift+S on macOS and Alt+Shift+S elsewhere.** Mirante uses D and favdir uses F with the same keys, so the three apps can run side by side, and the keys stay under the left hand. On macOS this is the physical Control key, which Qt calls Meta.
- **"Start Mirante Pages when I sign in"** is kept by the system, not by the device settings: the per-user Run key value `Mirante Pages` on Windows, `SMAppService.mainAppService` on macOS, and `~/.config/autostart/mirantepages.desktop` on Linux. Started at sign-in, the app stays hidden in the tray until it is called. Windows and Linux pass `--hidden`; macOS tells from the launch event. With no tray after a minute, the window shows minimised.
- **The setup does not offer starting at sign-in.** Mirante's Windows setup has a checkbox for it on its last page. Settings… is enough here, and it keeps the NSIS template as it is.
- **A failed hotkey registration** shows in a message after OK in Settings…, under the field when Settings… opens again, and in the log. Mirante Pages has no status bar to show it in.

## Alternatives

- **Hide to the tray by default.** Mirante tried this first and the user asked for the opposite (Mirante's decision 0107).
- **Mirante's default, Control+Shift+D.** Mirante and Mirante Pages would hold the same keys, and the second app to start could not register them.
- **The sign-in choice as a device setting applied at each start.** The system's own list would disagree with it after a change made there.
- **The sign-in checkbox in the Windows setup.** More NSIS code for an option Settings… already has.

## Consequences

- A running Mirante Pages may now have no visible window. The tray, the hotkey, a second start and the extension's openInApp bring it back.
- A test run beside the user's own Mirante Pages cannot register the same hotkey. Settings… says so; everything else works.
- A development build that turns on starting at sign-in points the entry at its own executable, until the option is turned on again from the installed app.
- Linux builds need the X11 headers (`libx11-dev`) for QHotkey.
