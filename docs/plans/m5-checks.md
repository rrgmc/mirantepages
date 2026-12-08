# M5 checks by hand

These are the checks for [milestone M5](../roadmap.md#m5-finishing-and-release) that tests cannot make. Run the first sections on macOS, with Qt 6.10.3, in a release build, on a copy of the sample:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
cp -R resources/sample /tmp/m5-workspace
task run PRESET=release -- --workspace /tmp/m5-workspace
```

The package sections need the packages that the release workflow builds, on each system.

Tick each box, or note what is wrong next to it. On macOS, `Ctrl` below means Command.

## New workspace

- [ ] File > New Workspace… (`Ctrl+N`) asks for a folder, then a name filled in with the folder's name. The new workspace opens with one group, "Default", and its name in the window title.
- [ ] Choosing a folder that is already a workspace opens it without asking for a name.
- [ ] The folder holds `workspace.mirantepages` and, after a change, the group's file.

## Switcher

- [ ] `Ctrl+K` shows the switcher near the top of the window, with the focus in its field. It lists tab groups and pages.
- [ ] Typing part of a tab group's name, of a page's title or of its address narrows the list. Matched letters of a name or title are bold.
- [ ] Up, Down, Page Up and Page Down move the selection. `Enter` opens the tab group, at the page for a page. A click does the same.
- [ ] `Escape`, or a click outside it, hides the switcher.
- [ ] A tab group of a done task is listed dimmed, after open ones. Nothing from the trash is listed.
- [ ] In a detached window, `Ctrl+K` shows the switcher over that window. Choosing a tab group open in the main window shows it there.
- [ ] `Ctrl+K` works while a page has the focus.

## Keyboard shortcuts

- [ ] `Ctrl+T` adds a page with its address field focused. `Ctrl+W` asks to remove the current tab; `Ctrl+Shift+W` removes it without asking, with the Undo bar.
- [ ] `Ctrl+Tab` and `Ctrl+Shift+Tab` move between tabs (Control+Tab on macOS). `Ctrl+1` to `Ctrl+8` select a tab, `Ctrl+9` the last one.
- [ ] `Ctrl+S` keeps a temporary tab.
- [ ] `Ctrl+F` finds in the page. `Ctrl++`, `Ctrl+-` and `Ctrl+0` zoom. `Ctrl+Shift+O` opens the page in the browser.
- [ ] `Ctrl+E` switches a note between Edit and Preview.
- [ ] In the sidebar, `Enter` opens the selected tab group, `F2` edits the selected row, and `Delete` (and `Backspace` on macOS) deletes it.
- [ ] In the Inbox list, `M` opens Move to… and `Delete` (and `Backspace` on macOS) deletes the selected entries. In a preview tab, neither key does.
- [ ] Each shortcut above works while a page has the focus, except editing keys in a text field of the page.

## Freezing pages

Open a tab group with a page that changes on its own, such as `https://time.is`, and note the time it shows.

- [ ] Minimise the window for a minute and restore it. The page catches up only after it shows again: its clock jumps, rather than having run while hidden.
- [ ] Hide the app with `Cmd+H` for a minute and show it again. The same happens, in the main window and in a detached window.
- [ ] A page that plays sound, such as a video, keeps playing while the window is minimised.
- [ ] After showing the window again, pages respond, scroll and load as before. Text typed into a form before hiding is still there.

## Tray and global hotkey

See [decision 0034](../decisions/0034-tray-global-hotkey-and-start-at-sign-in.md). On each system:

- [ ] The tray icon shows: a black or white bookmark in the macOS menu bar, matching its light or dark mode; the app icon elsewhere. A click hides the app, a second click shows it.
- [ ] The tray's menu has Show Mirante Pages, Settings… and Quit, and each works. On macOS a right click or a Control-click opens it.
- [ ] Control+Shift+S on macOS, Alt+Shift+S elsewhere, hides the app while it is in front, and brings it back from another app. On macOS the Dock icon goes while hidden and comes back.
- [ ] A detached window hides and comes back with the main window. With `https://time.is` open, as in [freezing pages](#freezing-pages), its clock jumps after a minute in the tray, rather than having run while hidden.
- [ ] Settings > Window: Clear empties the hotkey, and after OK the hotkey does nothing. A new hotkey works after OK. A hotkey another app holds shows a message after OK, and an error under the field when Settings… opens again.
- [ ] With "Closing the window keeps Mirante Pages running in the tray" off, closing the window quits. With it on, closing hides the app, and File > Quit, `Cmd+Q` and the tray's Quit quit.
- [ ] "Start Mirante Pages when I sign in", from the installed app: after signing out and in, the app runs hidden in the tray. On macOS, System Settings > General > Login Items lists it; on Windows the Run key holds `"…\mirantepages.exe" --hidden`; on Linux `~/.config/autostart/mirantepages.desktop` exists. Turning it off removes the entry.
- [ ] While hidden, starting the app again, or Open in App from the extension, brings the window back.

## Install the Extension…

- [ ] Settings > Install the Extension… names `extension/dist` in a build from the source tree, and the package's folder in an installed app. Show Folder opens it. Copy Address puts `chrome://extensions` on the clipboard.
- [ ] Loading that folder unpacked gives the id `dnhfgobemfcoaoakclcnjdgeiiilgkgg`, and the extension connects.
- [ ] Started from the mounted disk image, the dialog says to move the app to Applications first.

## The icon

- [ ] The app's icon is the extension's: a blue rounded square with a white bookmark, in the Dock and the Finder on macOS, in the taskbar and the Start menu on Windows, in the menu and the window on Ubuntu.
- [ ] On macOS the icon is as large as other apps' icons in the Dock.

## Release setup, once

- [ ] In the repository's settings on GitHub, the environment `release` admits tags `v*` only, and holds the secrets `MACOS_CERTIFICATE_P12`, `MACOS_CERTIFICATE_PASSWORD`, `NOTARY_API_KEY`, `NOTARY_API_KEY_ID` and `NOTARY_API_ISSUER`.
- [ ] Pushing a version tag, such as `v0.1.0-rc.2`, makes a draft prerelease with the three packages and notes, and the macOS job signs with the Developer ID and notarises. Publish the final release only after the checks below pass.

## macOS package

On a Mac other than the one that built it, download the `.dmg` with a browser, so that it is quarantined.

- [ ] The disk image opens with no warning. `spctl -a -vvv -t open --context context:primary-signature` on it, and `spctl -a -vvv` on the app, say "Notarized Developer ID". `xcrun stapler validate` on the image passes.
- [ ] `codesign -dvvv "/Applications/Mirante Pages.app/Contents/MacOS/mirantepages-host"` shows the runtime flag and the team.
- [ ] Dragged to Applications, the app starts. Pages load and run JavaScript.
- [ ] Sign-in works as in Mirante (the open M3 item).
- [ ] Settings shows the host registered at `/Applications/Mirante Pages.app/Contents/MacOS/mirantepages-host`. The extension loads from `Contents/Resources/extension` and connects. Start Mirante Pages in the popup starts the app.
- [ ] On an Intel Mac, if one is at hand, the app runs.

## Windows package

- [ ] SmartScreen warns about the unsigned setup; More info > Run anyway goes on. The setup shows the icon and installs into `Program Files\Mirante Pages`.
- [ ] The Start menu entry has the icon. "Run Mirante Pages" at the end of the setup starts the app as the user, not as administrator.
- [ ] The registry key `HKCU\Software\Google\Chrome\NativeMessagingHosts\com.rrgmc.mirantepages` names the manifest, whose `path` is `…\Mirante Pages\bin\mirantepages-host.exe`.
- [ ] The extension loads from `…\Mirante Pages\extension` and connects. Start Mirante Pages works.
- [ ] Sign-in works as in Mirante (the open M3 item).
- [ ] A second setup of the same or a newer version installs over the first. Uninstall removes the files.

## Ubuntu package

- [ ] `sudo apt install ./mirantepages_0.1.0_amd64.deb` installs it with its dependencies.
- [ ] The menu entry and the window have the icon. `mirantepages` starts it from a terminal.
- [ ] Pages load with Chromium's sandbox on, without `QTWEBENGINE_DISABLE_SANDBOX`.
- [ ] The host's manifest names `/opt/mirantepages/bin/mirantepages-host`. The extension loads from `/opt/mirantepages/extension` and connects. Start Mirante Pages works.
- [ ] `sudo apt remove mirantepages` removes the package and its AppArmor profile.

## Every package

- [ ] Settings and the popup show the same version, with no "Reload the extension" message.
