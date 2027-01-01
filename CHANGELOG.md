# Changelog

All notable changes to Mirante Pages are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the versions follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.20.2] - 2027-01-01

### Changed

- On macOS, Mirante Pages leaves Command-Tab while it is hidden in the menu bar, also when you keep it in the Dock. Its Dock icon then has no dot, and a click on it brings the window back.

### Fixed

- On macOS, a click on the Dock icon brings a minimized window back. A maximized window that was minimized comes back maximized.

## [1.20.1] - 2026-12-30

### Changed

- After an update of the app, the Chrome extension updates itself. You no longer have to reload it at `chrome://extensions`. The first update to this version still needs it, or a restart of Chrome.

## [1.20.0] - 2026-12-29

### Added

- The right-click menu of a group, a project and the Focus heading in the sidebar has "Expand All Children" and "Collapse All Children", which open or close every row under it, at all levels.

### Changed

- Collapse All (`F8`) also closes the tab groups of the tasks, so a task opened again shows them closed.

### Fixed

- A tab group, task or project closed in the sidebar no longer opens again by itself after a change elsewhere in the workspace, when it holds the last selected row.

## [1.19.0] - 2026-12-29

### Fixed

- Google's sign-in pages no longer refuse the app with "This browser or app may not be secure": they now see that it uses Qt WebEngine. On macOS, choose "Try another way" when Google asks for a passkey.

## [1.18.1] - 2026-12-28

### Fixed

- On macOS, a click on the Dock icon no longer hides the window it has just shown, or hides the app when another app was in front.
- After a long time hidden, the window shows at once, and its pages load after it.

## [1.18.0] - 2026-12-26

### Changed

- The settings window has tabs: General, Appearance, Pages, Downloads, Extension and Plugins.
- All text in the app now uses US English spelling, such as "Color" and "Canceled".

## [1.17.0] - 2026-12-25

### Added

- Settings has Markdown text size, for the editor and the preview of Markdown notes.
- Settings has Window colour, which paints the title bar, the toolbar and the sidebar, so the window is easy to tell from others. It offers soft and muted dark colours, or any other. The sidebar's tree can keep the system's colours.

## [1.16.0] - 2026-12-24

### Added

- A Copy Address button beside the address field copies the page's address to the clipboard.

### Changed

- The tooltip of an item in the sidebar shows its full address under its title.

### Fixed

- A double-click in the address field selects the whole word, also when the mouse moves a little during the click.

## [1.15.0] - 2026-12-23

### Changed

- In "Move to…" and "Add to", the recent destinations show their project, before the task and the tab group.

### Fixed

- On macOS, a sideways swipe on a touchpad over the tabs scrolls them when they do not fit.
- On macOS, resting the pointer on the menu bar icon no longer brings the hidden app to the front.

## [1.14.0] - 2026-12-22

### Added

- Plugins can share accounts: enter a token for a host such as GitHub or GitLab once, in **Accounts…** in the Plugins dialog, and every plugin that asks for the new `accounts` permission can use it there without seeing it. A host can have several accounts, each for its own users, organizations or groups.
- Plugins can list the tabs of their tab group, with each tab's title and saved address, and follow its changes. A plugin must ask for the new `tabs` permission, which the install dialog explains.

### Fixed

- The fields of the item editing dialog are no longer squeezed on macOS: the dialog opens tall enough for its Icon and Shortcut rows.

## [1.13.0] - 2026-12-21

### Added

- An item can have a shortcut key combination that opens it from any window of the app, set in Edit Item…. A new Shortcuts tab in Favorites lists which items have shortcuts, and what they are.
- An item can have a title prefix, such as "REVIEW" or "TESTING", set in Edit Item… and shown before its title. Changing it does not rename the item, so a title that follows its page goes on following it.

## [1.12.1] - 2026-12-21

### Fixed

- Version 1.12.0 was not released, because its Linux package could not be made. This version makes the Linux package again and carries the changes listed under [1.12.0](CHANGELOG.md#1120---2026-12-21).

## [1.12.0] - 2026-12-21

### Changed

- An instance started with `--web-data`, such as a build being tried, names its web data folder in the window title and the tray, and does not offer to start at sign-in.

### Fixed

- A WebP image chosen as an item's icon shows: the app's packages now carry the reader for WebP images, without which the icon was blank.
- Dialogs with wrapped text, such as the editing dialogs once they show a message, are tall enough for it and for their buttons, also with the larger controls of macOS.
- The window opens on the monitor it was closed on, at its size, after a monitor was switched off or taken by a KVM switch and came back, instead of shrunk onto another monitor. It keeps its place for each set of monitors.
- The window, brought back from the tray, returns to its own monitor after that monitor was switched off or taken by a KVM switch, instead of showing on another one.

## [1.11.1] - 2026-12-17

### Changed

- In the "Add to" picker, the note that a page is already saved is now on amber, like a warning. Clicking it, or its Show button, opens the place that holds the page instead of adding it again.

## [1.11.0] - 2026-12-17

### Added

- Move to Focus ▸, in the menu of an item in a focus tab group, moves it to another focus tab group.

### Changed

- Pages added to a tab group from another app or from the browser extension are selected in the sidebar, with their task and project expanded. Open in app, after sending from the extension, shows the first page sent.

## [1.10.1] - 2026-12-16

### Added

- The "Add to" picker for links from other apps says where the links are saved already, as the extension's popup does.
- File > Find Duplicate Pages… lists the pages saved more than once, in tab groups and the Inbox, and goes to each copy or removes the extra ones.

### Changed

- Show Selected in Sidebar (F5) on an item of a focus tab group reveals the item in its tab group, as Show in Sidebar does. An Inbox entry still shows under the focus tab group.

## [1.10.0] - 2026-12-15

### Added

- The extension's popup says at the top when the page is saved already, with Show in App, which shows the saved page's tab in the app.
- Show Selected in Sidebar (F5) on a temporary tab whose page is saved elsewhere selects that saved item's row.
- The focus tab group dialog chooses the group the focus tab group belongs to, so focus tab groups made with All Groups can show under one group.
- A History menu lists the items changed and opened last, and Back and Forward buttons in the toolbar go back to the tab groups and tabs shown before.
- History > Switch to Last Tab (`` Ctrl+` ``, `` Control+` `` on macOS) goes between the current tab and the one shown before it.

### Changed

- Temporary tabs have an amber background, so they stand out from the items' tabs.
- The mouse wheel over the tabs scrolls them sideways when they do not fit, instead of switching tabs.

### Fixed

- The extension's popup now says where the pages to send are saved already; the note never showed before.
- Show Selected in Sidebar (F5), pressed outside the sidebar, shows the row of the page you are looking at, not a row selected earlier in the sidebar.
- A tab group or focus tab group that shows no longer stays on screen after it moves out of the chosen group.
- On macOS, a quick click on the Dock icon after it hid Mirante Pages shows the window again, instead of making it flash and hide.

## [1.9.0] - 2026-12-13

### Added

- A Downloads window lists every download, from any window, as Chrome's downloads page does: progress, Pause, Resume and Cancel, opening the file, Show in Folder, a search and Clear All. View > Downloads (`Ctrl+J`, `Command+Option+L` on macOS) and a toolbar button that shows during downloads open it.
- Settings can choose the folder downloads go to, with Change… and Use Default, as Chrome's Location does.

### Changed

- Downloads go straight to the download folder, as in Chrome, and a taken name gets a number, such as "report (1).pdf". "Ask where to save each file" in Settings brings back the save dialog.

## [1.8.1] - 2026-12-12

### Changed

- A middle click (or Ctrl+click) on a link now shows the new tab at once; Shift+middle click opens it behind the current tab.

### Fixed

- One page's icon no longer shows on every page of its site: a GitHub repository whose CI failed no longer gives all GitHub items its red icon. Each page keeps its own icon, so tabs show the generic icon once until their pages load again.

## [1.8.0] - 2026-12-12

### Added

- A web page item can open only in the browser: turn on Open Only in Browser in the tab's menu or on the item dialog's Advanced tab, and its tab shows Open in Browser, and Open in Chrome while the extension is connected, instead of the page. For sites that do not work in the app, such as Google pages with a personal Google account.

### Changed

- Save this page asks for confirmation before it replaces the saved address.
- **Open in Browser** now always opens pages in the default browser. While the Chrome extension is connected, **Open in Chrome** opens them in Chrome, a whole tab group as a Chrome tab group.
- The item dialog of a web page has an Advanced tab for the mobile version, the newer Chrome version and the Reload row; the title, address, icon and profile stay on General.

### Fixed

- In a focus tab group, Report Newer Chrome Version now works for the pages of Inbox entries.
- Changing a setting that makes a tab's view again, such as its profile, no longer loads the page of the tab next to it.

## [1.7.0] - 2026-12-12

### Added

- View > Choose Group… (`Ctrl+Shift+G`) opens the toolbar's group box from the keyboard, and View > Show All Groups (`Ctrl+Shift+0`) shows every group again.
- A group box in the toolbar shows one group at a time. The sidebar, the Inbox, Favorites, Recent, the Trash, Go To…, the destination picker and the browser extension then show only that group, and new Inbox entries and focus tab groups belong to it.

## [1.6.1] - 2026-12-11

### Fixed

- On Windows, "Run Mirante Pages" at the end of the setup starts the app. Before, the app ended at once when it was started there, or from anything else that started it in the Windows system folder.

## [1.6.0] - 2026-12-11

### Added

- On macOS, a setting can make a click on the Dock icon hide Mirante Pages when it is in front.
- An item in a focus tab group shows a dot in that focus tab group's colour at the right of its row in the sidebar, and its tooltip names the focus tab group.
- Plugin pages can use a style kit that the app serves, so they look like the app and follow its light or dark appearance. The Hello example uses it.
- A Recent view, after Favorites in the sidebar, lists the items changed last and, in a second tab, the items opened last on this computer. Go to Recent is in the View menu, with `Ctrl+Shift+4` (`Control+Shift+4` on macOS).

### Changed

- An item added to a focus tab group stays shown in its own tab group, with a page of its own, instead of "Open in Focus".
- The menu of a tab or an item row already in a focus tab group has Remove from Focus instead of Add to Focus.
- Plugins are no longer marked experimental. They stay off by default: turn them on in Settings.

### Fixed

- Fixed a crash on macOS when a page was opened from the browser extension, or the app was brought to the front from outside it.

## [1.5.1] - 2026-12-11

### Changed

- "Plugin developer mode", in the Plugins group of Settings and off by default, now gates debugging folders, Pack and Inspect. Turn it on to keep running plugins from debugging folders.

### Fixed

- The first tab added to an empty tab group loads at once. Before, a plugin tab there stayed blank until another tab was shown and then it again.
- On Windows, a debugging folder reached through a directory junction into a workspace folder is refused, as one reached through a symbolic link already was.
- When two debugging folders have the same plugin id, the Plugins dialog lists each of them, so either can be removed.

## [1.5.0] - 2026-12-11

### Added

- Experimental plugins: web pages in zip files, installed on each computer, turned on in Settings.
- Experimental plugins can make HTTPS requests to the hosts they name, and keep secrets in the system's key store. The Plugins dialog can forget a plugin's secrets, also when uninstalling it.
- File > Plugins… opens the Plugins dialog while plugins are on.

## [1.4.2] - 2026-12-10

### Changed

- Settings is shorter: the explanation of each option is now in its tooltip.

### Fixed

- On macOS, Command-Tab and the Dock switch to the desktop the window is on, as for other apps, instead of moving the window to the current desktop. The tray and the global hotkey still bring it to the current desktop.
- On macOS, the window can be moved to another desktop in Mission Control while another app is in front; before, it sometimes went back.
- Show Selected in Sidebar (F5) now works in the Inbox, Favorites, the Trash and focus tab groups: it reveals what the view shows.

## [1.4.1] - 2026-12-10

### Changed

- 1.4.0 was not published. 1.4.1 is the first release with the changes listed under 1.4.0.

## [1.4.0] - 2026-12-10

### Added

- The Trash's row in the sidebar has a menu with Open and Empty Trash….
- View > Focus Page (`Ctrl+Shift+B`, `Command+Shift+B` on macOS) moves the keyboard focus into the shown page, a note's editor or preview, or the list of the Inbox, Favorites or the Trash.
- A web page can reload on its own every few seconds or minutes, while it is loaded: set "Reload: Every" in its Edit dialog.
- A link opened from another app can go to the Inbox: the "Add to" picker offers the Inbox first.
- Every page, focus tab groups' too, unloads when the window stays hidden in the tray, minimised or with the app for 5 minutes, to free memory. Settings… changes the delay or turns it off.

### Changed

- On macOS, an app kept in the Dock stays there while hidden to the tray, so the Dock still shows that it is running.
- The View menu is in groups: the sidebar, where to go, where the keyboard focus goes, then expanding and collapsing all the tree or the selected row. Its Inbox, Favorites and Trash commands read Go to Inbox, Go to Favorites and Go to Trash.
- The "Add to" picker for links from other apps starts at the Inbox instead of the shown tab group.
- Show Selected in Sidebar moves from `F3` to `F5`, and Collapse All but Selected moves from `F5` to `F6`.

### Fixed

- The app no longer crashes on macOS when you click in some web pages while another app reads windows through accessibility, such as a window manager or a screen reader.
- A double-click that collapses a tab group near the end of the sidebar no longer opens the edit dialog of the item that scrolls under the mouse.

## [1.3.0] - 2026-12-10

### Added

- The extension's popup says where the pages to send are saved already, and marks the tab groups that hold them.
- View > Inbox (`Ctrl+Shift+1`), View > Favorites (`Ctrl+Shift+2`) and View > Trash (`Ctrl+Shift+3`) open them from the keyboard. On macOS they are `Command+Shift+1`, `Command+Shift+2` and `Control+Shift+3`.

### Changed

- Sites can no longer ask to show notifications: their requests are denied without a question.

### Fixed

- The current tab shows a page's icon in its own colours, instead of in black or white.
- Tabs of unloaded pages no longer have a faded icon; they look as other tabs do.

## [1.2.0] - 2026-12-10

### Added

- Mark pages as favorites with "Add to Favorites" in the menu of a tab or of a page in the sidebar. The Favorites row, after the Inbox, lists them with the tab group each one is in, and opens a page in its tab group.
- Focus tab groups gather pages from any tab group to work on them together. Add a page with "Add to Focus" in its tab's menu; its page stays loaded, and closing its tab there leaves it in its own tab group.
- A toolbar across the top of the window shows and hides the sidebar, makes new pages, notes, groups, projects, tasks and tab groups, opens the Inbox and Settings, and has a search field that opens Go To….
- "Rename to Page Title" in the menus of a tab and of its item in the sidebar gives the item the title of the page it shows.
- Go To… (Ctrl+K) also finds tasks. Choosing one selects it in the sidebar and gives the sidebar the keyboard focus.
- The Trash list selects several rows, so Restore and Delete Permanently… act on all of them, and its right-click menu holds Empty Trash…. Details…, or a double-click, shows what a trashed project or task held, with its pages' titles and addresses, without restoring it.
- `F7` expands and `F8` collapses the sidebar, as its header buttons do.
- `F5` collapses the sidebar except the selected row and its parents, in two steps: tasks, then projects.
- `F3` shows the selected row in the sidebar, expanding its parents.
- The switcher (`Ctrl+K`) now selects the chosen tab group or item in the sidebar.
- `Shift+F7` and `Shift+F8` expand and collapse everything under the selected sidebar row.
- `Ctrl+Shift+E` (`Command+Shift+E` on macOS) moves the focus to the sidebar, and `Escape` there moves it back to the page.
- `Alt+Up` and `Alt+Down` (`Option` on macOS) move the selected sidebar rows up and down.
- `Ctrl+D` (`Command+D` on macOS) in the sidebar marks the selected tasks done, or active again.
- Show Done and Archived Tasks has the key `Ctrl+Shift+H` (`Command+Shift+H` on macOS).

### Changed

- The breadcrumb stands out from the toolbar: it sits on a band of the group's colour, and the shown tab group's name on a pill of its own colour.
- A click on the tab group's name in the breadcrumb now shows it in the sidebar, as the other parts of the breadcrumb do. Its menu opens with a right click.
- A link opened from another app offers the shown tab group first, else the tab group selected in the sidebar, or the tab group of the selected item, so `Enter` adds it there.
- The `»` button before the breadcrumb is gone; the toolbar's Sidebar button brings back a hidden sidebar.
- Reporting a newer Chrome version is now a setting of each web page, under Report Newer Chrome Version in the tab's menu and in the page's dialog, instead of a setting of the profile. Sites that break when they see a newer version, such as GitLab, keep working in the same profile. The page reports about the current Chrome version by itself. If you turned on the profile setting, turn on the new one for the pages that need it.

### Removed

- The profile settings dialog (Profiles > Manage Profiles… > Settings…). Its only setting moved to each web page.

## [1.1.0] - 2026-12-09

### Added

- Each profile has settings, under Profiles > Manage Profiles… > Settings…. The first one reports a newer Chrome version to sites, for sites such as Slack that refuse the engine's Chrome 134.

### Fixed

- The Windows setup no longer stops because a file is in use when Mirante Pages is running: it closes the app, and the extension's helper, before it replaces the files. From the next upgrade on, the app first saves its open tabs and window.

## [1.0.0] - 2026-12-09

### Added

- File > Show Workspace Folder opens the workspace's folder in Explorer, Finder or the file manager.
- Mirante Pages tells you when a newer version is out. Once a day it looks at the latest release on GitHub, and a bar above the tabs offers Download, What's New and Skip This Version; it never downloads anything by itself. Help > Check for Updates… looks at once, and Settings can turn the daily check off.

### Fixed

- The selected row of the switcher (`Ctrl+K`) is readable on Windows: its text was pale on a pale highlight.
- With Settings > Hidden pages kept loaded at 0, a link that a page opens in a background tab no longer risks crashing the app.

## [0.13.1] - 2026-12-08

### Added

- A page's menu has "Add Link to Tab Group" on a link, which adds the link as a page of the tab group without opening a temporary tab.
- A task's context menu has Collapse Other Tasks, which collapses the other tasks of its group.
- The sidebar, the switcher and the Inbox show each page's own icon, as tabs do.
- An item can have an icon of its own: a brand logo, such as Jira or GitLab, or an image file. The item dialog can also set it for every page of the item's host.
- Settings has "Show the pages' own icons", to show the app's line icons instead.
- Double-clicking an item in the sidebar opens its edit dialog, as double-clicking its tab does.
- The sidebar tints the row of the shown tab group's current tab, or of the Inbox or the Trash, so it can be found after selecting another row. A collapsed row that hides it takes the tint instead.
- Double-clicking a tab opens its item's edit dialog.
- A task's context menu has Expand Tab Groups and Collapse Tab Groups, which open or close all of its tab groups.

### Changed

- "Open link in new window" in a page's menu is now "Open Link in Browser", and opens the link in the browser. Shift+click on a link does the same.
- Tasks and tab groups are easier to tell apart in the sidebar: task names are in a medium weight, and an expanded tab group has a line in its colour along its items.
- Temporary tabs open at the end of the tab strip, after a separator, instead of next to the tab that opened them. Keep still puts the new page next to the page it came from.

### Removed

- The extension's popup no longer offers "New tab group…" under each task, which kept the list short. Create the tab group in the app, then send to it.
- The File > Open Sample Workspace menu item is gone. The app still shows the sample when no workspace is open.

### Fixed

- On macOS, the colour picker that "Other…" opens now shows on the current desktop. Before, it could open on another desktop, switch to it, and leave the app unresponsive until it was closed.

## [0.12.0] - 2026-12-08

### Added

- A task can have a colour. It shows as a small square in the sidebar and before the task's name in the breadcrumb.
- A tab group can have any colour, chosen with "Other…". Opened in Chrome, it takes the nearest Chrome colour.

### Changed

- Hovering over an item in the sidebar shows its whole title instead of its address.

### Fixed

- Pages added from Chrome with the extension keep the title Chrome showed, instead of taking the page's title when they load.
- On macOS, the window can be moved to another desktop again. Since 0.11.0 it went back to the desktop it was moved from.

## [0.11.0] - 2026-12-08

### Added

- Settings has an Appearance choice: the same as the system, light or dark.
- While a page loads, a moving line runs along the top of the page and the Reload icon turns.

### Changed

- The breadcrumb is larger. The group, project and task are muted, and the tab group's name is bold, so it stands out.

### Fixed

- On macOS, bringing the app to the front from another desktop now moves its window to that desktop, instead of switching to the desktop the window was left on.
- On Windows, showing the app from the tray or with the global hotkey now moves its window to the current virtual desktop, and its dialogs open on the window's desktop.
- On Windows, a click on the tray icon now hides the app when its window shows, instead of bringing it to the front again.
- On macOS the app icon no longer shows as coloured noise at small sizes, such as in Finder lists and on screens that are not Retina.

## [0.10.0] - 2026-12-08

### Added

- A web page tab can show its site's mobile version, from Mobile Version in the tab's context menu or from the item dialog.
- Reset Zoom in the tab's context menu returns the selected pages to 100 %, loaded or not.
- PDF files open in their tab instead of asking where to save them.
- Several sidebar rows of one kind can be selected with Ctrl+click (Command+click on macOS) and Shift+click, then dragged, deleted or moved together. Their menu holds the commands they share.
- An item's menu in the sidebar has Reload, Back to Saved, Copy Address and Open in Browser, as its tab's menu does, for one item or several.
- The Menu key, or Shift+F10, opens the menu of the current sidebar row.
- Mirante Pages can be chosen as a browser: on macOS, in apps such as Choosy; on Windows, in Default apps; on Linux, as a web browser. A link opened in it asks for a tab group and adds the page there.

### Changed

- The main window shows one tab group at a time, with a breadcrumb of its group, project and task above its tabs, in place of a top tab for every tab group opened. Tab groups shown earlier stay loaded, so going back to one keeps its pages.
- F4 hides and shows the sidebar, instead of Ctrl+B (Cmd+B on macOS).
- Tabs of items have no close button, and a middle click, `Ctrl+W` and the tab's menu no longer remove an item. Items are removed in the sidebar only, with "Remove Item…". Temporary tabs still close with a middle click, `Ctrl+W` or their menu.

### Removed

- Tab groups can no longer move to their own window.
- `Ctrl+Shift+W`, which removed a tab's item without asking.

### Fixed

- On macOS, the window that asks where to save a download, or which file to open, no longer shows a small empty window beside it.
- The sidebar's drop line no longer stays at an earlier place while the mouse is over a row that does not take the drop, where nothing would be dropped.
- Undo after removing a note from the sidebar brings back its last typing.

## [0.9.1] - 2026-12-08

### Fixed

- 0.9.0 was never published, because its Linux and macOS builds failed. This version brings its changes, listed under 0.9.0.

## [0.9.0] - 2026-12-08

### Added

- View > Sidebar (Ctrl+B), or the « button in its header, hides and shows the sidebar.
- Several tabs can be selected with Ctrl+click and Shift+click, as in Chrome, then dragged together, closed, moved, reloaded or sent back to their saved addresses at once.
- The tab menu of a web page has Reload and Back to Saved.
- A tray icon and a global hotkey (Control+Shift+S on macOS, Alt+Shift+S elsewhere) show or hide the app. Settings > Window can change the hotkey, keep the app running in the tray when its window closes, and start it at sign-in.

### Changed

- A new app and extension icon: the letter M drawn as two peaks under an amber bookmark, in teal.
- The sidebar is more compact: less indentation, a header of buttons only, and small markers for projects and tasks.
- The sidebar indents each level 16 pixels instead of 20, so pages deep in the tree keep more room for their titles.

### Fixed

- Tabs start at the left of their bar on macOS, as on Windows and Linux, instead of sitting in its middle.

## [0.8.0] - 2026-12-08

The first version. Mirante Pages keeps the web pages of each piece of work together, and opens them as tabs.

### Added

- File > New Workspace… makes a workspace in a folder of your choice.
- Groups, projects, tasks and tab groups, with colours, task states and a trash. Each tab group holds items: web pages and Markdown notes.
- A workspace folder of JSON files, which a sync tool can keep in step between computers. The app reloads changes made outside it, and shows conflict copies with a choice of which to keep.
- An Inbox for pages not yet filed.
- Several tab groups open at once, each as a tab with its items as a second row of tabs. A tab group can move to a window of its own.
- Web pages with a saved address, find and zoom, and login profiles. Markdown notes with Edit and Preview.
- Open a page, or a whole tab group, in the browser.
- A Chrome extension that sends the current page, the selected tabs or a Chrome tab group to the app, and imports Chrome's open tab groups. It comes with the app; Settings > Install the Extension… shows how to load it.
- A `Ctrl+K` switcher that finds any tab group or item by name or address.
- Pages are frozen while their window is minimised or the app is hidden, so they use less power.
- Packages for macOS, Windows and Ubuntu.

[0.8.0]: https://github.com/rrgmc/mirantepages/releases/tag/v0.8.0
