# M7 Plugins, phase 1: checks by hand

Run each on macOS, Windows and Linux, in a release build, with a workspace opened by a second instance (`--workspace`, `--settings`, `--web-data`) as the second computer. The plugin is `tests/data/plugins/hello/`: a page that shows `app.info`, a counter kept in `data`, a field that sets the title, and two links using `openInBrowser` and `openHere`. The code plan is [m7-plugins.md](m7-plugins.md).

## The setting

- [ ] On a new settings file, Settings shows the Plugins group with "Experimental" after its title and "Turn on plugins" off, and File > Plugins… is disabled. The `+` menus have no plugin entries.
- [ ] Checking "Turn on plugins" changes nothing until OK; Cancel leaves plugins off. After OK, File > Plugins… is enabled, without a restart.
- [ ] With a plugin tab open, turning plugins off shows "Plugins are turned off in Settings." in the tab; its **Settings…** opens Settings. The item keeps its counter, and turning plugins on again brings the page back.

## Debugging folders

Since [decision 0079](../decisions/0079-plugin-developer-mode.md), debugging folders need "Plugin developer mode" checked in Settings, on the instance that adds them.

- [ ] Added as a debugging folder on the first instance, `hello` shows **Debugging** in the Plugins dialog, appears in the `+` menu of the toolbar, of the tab group's `+` button and of the empty tab strip, and opens in a tab.
- [ ] A debugging folder inside the workspace folder, or reached through a symbolic link into it, is refused with "inside a workspace folder".
- [ ] Editing `index.html` and choosing Reload shows the change.
- [ ] Inspect opens developer tools for the debugging folder's tab, and console messages reach the app's log.

## The page

- [ ] The counter survives closing and reopening the tab group, and restarting the app.
- [ ] Restarting with a plugin tab shown: it may show "Loading plugins…" for a moment, then the page, without clicking the tab again. A plugin tab in another tab group loads when that tab group is shown.
- [ ] The title follows `setTitle` until the item is renamed.
- [ ] The `openInBrowser` link opens in the browser, and the `openHere` link in a temporary tab; a plain `<a href="https://…">` does nothing.
- [ ] The item's sidebar row and tab show the plugin's icon.

## Installing and the workspace

- [ ] Pack writes `hello.mpplugin` where chosen.
- [ ] Making the first `hello` item adds `hello` to `plugins` in `workspace.mirantepages`.
- [ ] On the second instance, with plugins on and `hello` not installed, opening the workspace shows the bar naming it, once. The Plugins dialog lists it under "Used by this workspace" as Not installed. Its tab shows "Hello is not installed on this computer." with **Get New Version**, which shows the address's host before opening it.
- [ ] On the second instance with plugins off, opening the workspace shows no bar; turning plugins on in Settings then shows it, once.
- [ ] **Install Plugin…** with `hello.mpplugin` on the second instance says **Install**, and the tab turns into the page. Changing the counter on one instance updates the open page on the other without reloading it.
- [ ] Packing version 1.1.0 and installing it on the first instance, which has only the debugging folder, says **Install**, and raises the list's version. The second instance shows the bar on its next opening of the workspace, and the version bar on the plugin's tab with **Get New Version**; the page still runs.
- [ ] Installing 1.1.0 on the second instance says **Update from 1.0.0 to 1.1.0**, and removes both bars at once. Installing the same file again says **Reinstall**; installing 1.0.0 says **Downgrade** and asks again.
- [ ] Uninstalling shows "not installed" in the open tab, and the item keeps its counter for when it is installed again.
- [ ] **Remove from Workspace** drops the entry, after saying how many items use it; making another `hello` item adds it again.

## Memory and loading

- [ ] Unloading by the hidden page limit, and staged loading of a tab group with several plugin tabs, behave as with web pages.
- [ ] Minimising the window freezes a plugin page, and it comes back when the window shows.

## Results

The boxes are ticked once every system passes.

- **macOS 26, 2026-12-10**, with the release build of master at 744841c and two instances on a copy of the sample workspace. Every check passes, with these notes:
  - The notice bar stayed after the plugins it named were installed. Fixed by having the bar follow the library while it shows; checked again by hand with the fix.
  - Freezing a minimised window does not freeze a plugin page while its Inspect window is open, as for web pages: Chromium keeps a page with open developer tools active.
  - With a hidden page limit of 1, staged loading stops once the limit is reached, so plugin tabs may wait until shown; with the default limit they load one after another.
  - Every plugin page load writes "Unrecognized Content-Security-Policy directive 'webrtc'" to the log for a debugging folder. The plan keeps the directive.
  - Once, choosing a file with Command-Shift-G in the Install Plugin file dialog seemed to stop taking clicks for a moment. Not reproduced; it may belong to the system's file dialog.
- **Windows 11, 2026-12-11**, with the release build of master at 1c86de9, started from `build\release\bin`, and two instances on a copy of the sample workspace. Every check passes but one, with these notes:
  - **Fails:** a directory junction outside the workspace folder that points into it is accepted as a debugging folder; a symbolic link is refused. Qt 6 does not count a junction as a symbolic link, and `QFileInfo::canonicalFilePath()` does not follow it, so the check compares the junction's own path. To fix.
  - Adding that junction, which points at a copy of `hello`, made two debugging folders with one id. The Plugins dialog then shows one row, with the first folder, so the second cannot be selected or removed by itself: removing the first and then the second was the way out. To fix.
  - Unloading a plugin page with its Inspect window open logs "failed to transition from Active to Discarded state: DevTools open", as Chromium keeps a page with open developer tools active, as on macOS.
  - The "webrtc" Content-Security-Policy message is in the log for a debugging folder, as on macOS.
  - Nothing shows whether an item's title follows the page or was set by hand, and a renamed item cannot go back to following it. That is the design, for web pages too; a change is to be proposed.
- **Linux**: not checked yet.
