# M4 checks by hand

These are the checks for [milestone M4](../roadmap.md#m4-browser-extension) that tests cannot make. Run them in Google Chrome on macOS, Windows and Linux, with Qt 6.10.3, in a release build, on a copy of the sample. On macOS:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
task extension
cp -R resources/sample /tmp/m4-workspace
task run PRESET=release -- --workspace /tmp/m4-workspace
```

On Windows, in a Developer PowerShell for VS 2022. `task run` starts the copy in `build\release\bin`, which Chrome can start the host of ([decision 0028](../decisions/0028-bin-folder-as-in-mirante.md)):

```powershell
$env:QT_ROOT_DIR = "C:\Qt\6.10.3\msvc2022_64"
task build PRESET=release
task extension
Copy-Item -Recurse resources\sample "$env:TEMP\m4-workspace"
task run PRESET=release -- --workspace "$env:TEMP\m4-workspace"
```

Then in Chrome open `chrome://extensions`, turn on **Developer mode**, choose **Load unpacked** and pick `extension/dist`. The extension's id must be `dnhfgobemfcoaoakclcnjdgeiiilgkgg`.

Tick each box, or note what is wrong next to it.

Every box passed on macOS on 2026-12-07. The milestone was closed before the checks on Windows and Linux, which are still to run, on `master`.

On Windows, a script standing in for Chrome, on 2026-12-07, started `build\release\bin\mirantepages-host.exe` with no Qt on `PATH`. `startApp` started the app, `hello` and `listDestinations` were answered, the registry key named the host in `bin`, and the host's output closed when it exited, with the app still running. That found two faults, now fixed: the host was not next to the app in a Windows build, and the app kept Chrome's pipes open. The boxes below still wait for Chrome on Windows.

## Host registration

- [x] After the first start, the host's manifest exists (macOS `~/Library/Application Support/Google/Chrome/NativeMessagingHosts/com.rrgmc.mirantepages.json`; Linux `~/.config/google-chrome/NativeMessagingHosts/`; Windows the registry key `HKCU\Software\Google\Chrome\NativeMessagingHosts\com.rrgmc.mirantepages`). Its `path` is the `mirantepages-host` next to the app.
- [x] Settings shows the host as registered and the extension as connected, with its version.
- [x] Unregister removes the manifest, and the popup then says the helper is not registered. After a restart of the app it stays unregistered. Register writes it again.
- [x] Moving the build folder, or editing the manifest's `path` by hand, and starting the app again rewrites the manifest.
- [x] With a second instance started with `--web-data` and `--settings`, Settings in that instance says another Mirante Pages serves the extension, and the first one keeps serving it.

## Sending from Chrome

- [x] The popup lists recent tab groups, then the tree of groups, projects, active tasks and tab groups. Done and archived tasks and the trash are not in it.
- [x] Search narrows the list as you type, by tab group name and by path. Arrow keys and Enter send.
- [x] With one tab, "This tab" is chosen. With several tabs selected, "N selected tabs" is chosen. With the tab in a Chrome tab group, the tab group is chosen.
- [x] Clicking a tab group sends at once. The popup says "Sent N pages to …" with Open in app, then closes after two seconds. The pages appear at the end of that tab group in the app, with their titles, and the tab group comes first in Recent.
- [x] Open in app opens that tab group in the app and brings the app to the front.
- [x] "New tab group…" under a task asks for a name. Sending a Chrome tab group fills in its name, and the new tab group has the Chrome group's colour.
- [x] Send to Inbox puts the pages in the Inbox. Pages from a Chrome tab group carry its name as the suggested name when filed.
- [x] A `chrome://` tab is not sent and is counted as skipped.
- [x] The context menu on a page, on a link and on the toolbar button sends to the Inbox. On a link, the link's address is sent.
- [x] `Alt+Shift+S` sends the current tab to the Inbox. The shortcut can be changed at `chrome://extensions/shortcuts`.
- [x] With the sample opened as read-only (`--workspace` not given and no last workspace), sending says the workspace cannot be changed.

## When the app is not running

- [x] Quit the app. The popup says Mirante Pages is not running, with Start Mirante Pages and Send to Inbox.
- [x] Send to Inbox twice. The badge shows how many pages wait.
- [x] Start Mirante Pages starts the app. The waiting pages arrive in the Inbox once, and the badge goes away.
- [x] Quit Chrome and start it again while the app runs. The extension connects again without anything to do.

## Opening in Chrome

- [x] With the extension connected, a page's Open in Browser opens it in Chrome's last focused window and brings Chrome to the front. The menu says "Open in Browser (Chrome)".
- [x] A tab group's Open in Browser opens its web pages as a new Chrome tab group with the same name and colour.
- [x] With the extension disabled at `chrome://extensions`, the menu says "Open in Browser" and pages open in the system's default browser.

## Importing Chrome's tab groups

- [x] Import Tab Groups… opens the import page in a tab. It lists every open Chrome tab group in all windows, with colour, name, tab count and window.
- [x] A group whose name matches a tab group in the app says so.
- [x] Importing two checked groups, one to a task and one to the Inbox, makes a new tab group with the same name and colour, and Inbox entries with the group's name suggested. Each row is marked done. Chrome's tab groups are unchanged.

## Versions

- [x] Change `VERSION` to `0.1.1` and build the app, but not the extension: Settings and the popup say to reload the extension at `chrome://extensions`. Put `VERSION` back afterwards.
