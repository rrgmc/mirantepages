# Roadmap

The milestones are in order. Each one ends in a working app and passing CI on macOS, Windows and Linux. A detailed code plan for a milestone is written in `docs/plans/` just before it starts, not earlier, as in Mirante.

## M0: Design documents

- [ ] The documents in this folder are written, reviewed by the user and committed.
- [x] The open questions are answered.

## M1: App skeleton

The base of the app, reading a fixed workspace. Nothing is written and there are no web pages.

- [x] CMake project with Qt 6.10, presets and a `Taskfile.yml`.
- [x] GitHub Actions builds and tests on macOS, Windows and Linux.
- [x] `Model` and the JSON conversion of every entity, with `schemaVersion` and unknown fields kept.
- [x] `Store` loads a workspace folder. File > Open Workspace and the recent list work.
- [ ] `AppStyle` and the [look](ui.md#look) from Mirante: tabs, tool buttons, sidebar, icons, attached dialogs on macOS, in light and dark modes.
- [x] The sidebar shows groups, projects, tasks and tab groups, with colours, and hides done and archived tasks.
- [x] Opening a tab group shows its top tab and its items as tabs with placeholder views.
- [x] Tests cover the JSON conversion and loading.

## M2: Editing and sync

- [x] `Store` writes changes with `QSaveFile`, delayed by 500 ms, and reloads external changes.
- [x] Groups, projects, tasks, tab groups and items can be created, renamed, recoloured, moved, reordered and deleted, from menus and by dragging.
- [x] Task states and the trash work.
- [x] Conflict copies show in the warning bar with keep, use and compare.
- [x] The Inbox: entries as files, the Inbox list, filing by drag and by "Move to…", the destination picker.
- [ ] Two instances pointed at one folder, with separate settings, see each other's changes.
- [x] Tests cover writing, reloading, conflict copies, moving a tab group between tasks and filing.

## M3: Tabs and pages

- [x] `ProfileManager` and the profiles dialog. Groups, tab groups and items choose a profile.
- [x] The Web page kind: page toolbar, saved address with Save this page and Back to saved, title and icon from the page, find and zoom.
- [x] The Markdown kind, with Edit and Preview.
- [x] Several open tab groups as top tabs, staged loading, restore at start, detaching to a window.
- [x] Tab strip: reorder, add, paste or drop an address, close with confirmation (Shift skips it) and Undo, move to another tab group.
- [x] Temporary tabs and Keep. Sign-in popups in a dialog.
- [x] `ViewPool` unloads hidden pages above the limit.
- [x] Open in Browser with the system's default browser.
- [ ] Sign-in works as in Mirante, in a release build, on macOS and Windows.

## M4: Browser extension

- [x] `ExtensionServer` with the whole [protocol](browser-extension.md#protocol), and its tests.
- [ ] `mirantepages-host`, built and placed next to the app, with registration of its manifest from Settings and at start, on each system. Checked by hand on macOS; CI builds it and tests the registration on all three systems. Windows and Linux wait for the hand checks.
- [x] The extension: connection, popup with what to send and where, Send to Inbox, recent destinations, context menus, keyboard shortcut, waiting queue while the app is closed, Start Mirante Pages.
- [x] A Chrome tab group arrives as a new tab group with its name and colour.
- [x] Open in Browser goes through the extension when it is connected, and a whole tab group opens as a Chrome tab group.
- [x] The import page lists Chrome's open tab groups and sends the chosen ones.
- [ ] Tested by hand in Chrome on macOS, Windows and Linux. Every check in [m4-checks.md](plans/m4-checks.md) passed on macOS; Windows and Linux are not checked yet.

## M5: Finishing and release

- [x] `Ctrl+K` switcher and the keyboard shortcuts in [ui](ui.md).
- [x] Freezing pages while their window is minimised or the app is hidden ([decision 0029](decisions/0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md)).
- [x] The app icon, matching the extension's: `.icns` for macOS, `.ico` for Windows, PNG files for Linux, set in the build as Mirante does.
- [ ] The tray icon, the global hotkey, hiding to the tray on close and starting at sign-in, as in Mirante ([decision 0034](decisions/0034-tray-global-hotkey-and-start-at-sign-in.md)). Built and tested; the hotkey, hiding on close and quitting on close were checked on macOS. The rest of [the checks](plans/m5-checks.md#tray-and-global-hotkey) wait.
- [x] Packages: signed and notarised macOS `.dmg`, Windows setup, Ubuntu `.deb`, each with the host. A release workflow on version tags. The workflow made the three packages for `v0.8.0`, the first published release, and CI checks their layout on each system. Its macOS `.dmg` is signed with the Developer ID, notarised and stapled.
- [x] The packages carry the built extension, and Settings > Install the Extension… shows the steps.
- [x] README with installation and first steps.
- [x] File > New Workspace…, so a packaged app can make a workspace.
- [ ] Tested by hand on macOS, Windows and Ubuntu, with every check in [m5-checks.md](plans/m5-checks.md). Not checked yet; the packages of `v0.8.0` are ready for it.

## M6: Focus

Focus tab groups, as [decision 0056](decisions/0056-focus-tab-groups-of-item-references.md) and [focus](ui.md#focus) describe.

- [x] `Model` and `Store` read and write `focus/<uuid>.json`, keep ids of missing items, and drop an item's ids when it is removed, with Undo.
- [x] The Focus section in the sidebar: create, edit, delete, reorder, open and expand focus tab groups.
- [x] "Add to Focus ▸" in the tab and item menus, for several tabs or rows, and drops of tabs and item rows on a focus tab group.
- [x] A focus tab group shows as a tab group, with "Focus › Name" in the breadcrumb, close buttons that remove the reference, reordering, `+`, temporary tabs and Keep.
- [x] One page per item: the home tab group shows "Open in Focus › Name" with Show in Focus, and the page moves between them without a reload. Replaced by two pages, one in each, in [decision 0083](decisions/0083-an-item-in-focus-keeps-its-home-page.md).
- [x] Focus pages load at start, a few at a time, and the hidden page limit never unloads them.
- [x] Tests cover the file format, references to missing and trashed items, removal with Undo, adding and closing, and the memory policy.
- [ ] Tested by hand with every check in [m6-checks.md](plans/m6-checks.md). The code plan is [m6-focus.md](plans/m6-focus.md).

## M7: Plugins, phase 1

Plugins that show a page and keep their own data, as the [plugin system research](research/plugin-system.md) and decisions [0067](decisions/0067-plugins-are-pages-in-one-item-kind.md) to [0076](decisions/0076-miniz-and-qtkeychain.md) and [0078](decisions/0078-plugins-are-experimental-and-off-by-default.md) describe. Phase 2, `fetch` and secrets, is a later milestone.

- [x] "Turn on plugins" in Settings, marked Experimental and off by default; turning it on or off works without a restart.
- [x] `mp_plugins` reads and checks manifests, versions and archives from memory, reads debugging folders, and packs them.
- [x] Installing, updating, reinstalling, downgrading and uninstalling, into `plugins.d` in the web data folder.
- [x] Debugging folders, refused inside a workspace, with Reload, Inspect and Pack.
- [x] The workspace's plugin list in `workspace.mirantepages`, written by the app, with the notice bar, the Plugins dialog's workspace section and the version bar.
- [x] The `plugin` kind: its entries in every `+` menu, its view and placeholders, and the calls `info`, `data`, `setTitle`, `openInBrowser` and `openHere`.
- [x] Plugin pages served from memory, in an off-the-record profile per plugin, with the sandbox of decision 0071 and its tests.
- [x] Tests cover the package rules, versions, the library's states, the workspace list, the scheme, the sandbox, the bridge and the dialogs.
- [ ] Tested by hand with every check in [m7-checks.md](plans/m7-checks.md). The code plan is [m7-plugins.md](plans/m7-plugins.md).

## M8: Plugins, phase 2

Plugins that reach the network through the app and keep secrets on each computer, as the [plugin system research](research/plugin-system.md) and decisions [0072](decisions/0072-one-bridge-method-for-the-plugin-api.md), [0074](decisions/0074-plugin-secrets-in-the-system-key-store.md) and [0076](decisions/0076-miniz-and-qtkeychain.md) describe. Plugins stay experimental and off by default.

- [x] QtKeychain 0.18.0, fetched and pinned in `cmake/MpDependencies.cmake`, builds static on macOS, Windows and Linux; CI and the release install `libsecret-1-dev`, and the `.deb` depends on `libsecret-1-0`. The release workflow of 1.5.0 checked the `.deb`'s dependency.
- [x] `fetch`: HTTPS to the manifest's hosts only, redirects checked, forbidden headers, methods, 10 MB limits, timeouts, and at most 4 requests at a time per plugin, with base64 for binary bodies.
- [x] `secrets.get`, `set` and `remove`, kept in the system's key store per workspace and plugin, indexed by name in device settings, and `unavailable` without a key store.
- [x] The bridge checks the `fetch` and `secrets` permissions against the manifest, and drops answers for pages already closed.
- [x] The Plugins dialog's **Forget Secrets…**, rows for kept secrets of plugins not installed, and the Uninstall check box.
- [x] Tests cover the fetch rules, the network against a local server, the secrets over a fake key store, the bridge and the dialogs.
- [ ] Tested by hand with every check in [m8-checks.md](plans/m8-checks.md). The code plan is [m8-plugins-network.md](plans/m8-plugins-network.md).
