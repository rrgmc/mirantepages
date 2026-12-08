# Changelog

All notable changes to Mirante Pages are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the versions follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.9.1] - 2026-12-08

### Fixed

- 0.9.0 was never published, because its Linux and macOS builds failed. This version brings its changes, listed under 0.9.0.

## [0.9.0] - 2026-12-08

### Added

- View > Sidebar (Ctrl+B), or the « button in its header, hides and shows the sidebar, as in Mirante.
- Several tabs can be selected with Ctrl+click and Shift+click, as in Chrome, then dragged together, closed, moved, reloaded or sent back to their saved addresses at once.
- The tab menu of a web page has Reload and Back to Saved.
- A tray icon and a global hotkey (Control+Shift+S on macOS, Alt+Shift+S elsewhere) show or hide the app. Settings > Window can change the hotkey, keep the app running in the tray when its window closes, and start it at sign-in.

### Changed

- A new app and extension icon: the letter M drawn as two peaks under an amber bookmark, in teal, close to Mirante's icon.
- The sidebar is as compact as Mirante's: less indentation, a header of buttons only, and Mirante's markers for projects and tasks.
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
