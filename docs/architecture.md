# Architecture

## Repository layout

```
CMakeLists.txt, CMakePresets.json, Taskfile.yml, VERSION
cmake/         target helpers, the precompiled header, Version.h.in
resources/
  icons/       line icons, compiled into the app
  brands/      the brand logos of Simple Icons, as one JSON file, compiled into the app
  app/         the app icon: .icns, .ico, PNG files, and the Windows resource file
  linux/       the desktop file, the AppArmor profile and the .deb scripts
  macos/       the entitlements of Qt WebEngine's helper
  sample/      the sample workspace, compiled into the app as :/sample
  plugin-api/  api.js, the plugins' API, compiled into the app as :/plugin-api/api.js
src/
  main.cpp
  core/        Model, entities, JSON conversion, Store (files), watcher, conflict copies, migrations, GroupFilter, SamePage, Duplicates
  plugins/     mp_plugins: plugin versions, manifests, archives, debugging folders, packing, the fetch rules, and PluginLibrary (Qt Core and miniz only)
  kinds/       ItemKind, KindRegistry, registerKinds.cpp
    web/       the Web page kind
    markdown/  the Markdown kind
    plugin/    the Plugin kind: PluginKind, PluginView, PluginBridge, PluginPlaceholder, PluginServices
  web/         ProfileManager, DownloadList, ChromeVersion, EngineIdentity, WebPage, PageIdentity, PageArea, MobileMode, LoginDialog, ViewPool, SingleInstance, IconCache, PageFreezer, PluginScheme, PluginTheme, PluginProfiles, PluginPage, PluginNetwork, PluginSecrets, PluginAccounts, KeychainStore
  ui/          AppStyle, SidebarDelegate, MainWindow, MainToolBar, DownloadsWindow, Sidebar, TabArea, Breadcrumb, TabGroupView, TabStrip, InboxView, FavoritesView, ItemShortcuts, RecentView, DuplicatesDialog, TabHistory, dialogs, Switcher, InstallExtensionDialog, OpenedAddresses, ItemIcons, ImageIcons, BrandIcons, LogoPicker, NewItemMenu, PluginsDialog, PluginInstallDialog, AccountsDialog, AccountDialog, PluginNoticeBar
  bridge/      BrowserOpener, ExtensionServer (QLocalServer) and ProtocolHandler
  host/        the native messaging host's code, as a library: framing, HostRelay, StdioChannel
  platform/    code that differs per system: Show in Folder, attached dialogs, dialog screens, the window icon, the tray and whether the Dock keeps the app, the global hotkey, starting at sign-in, the guard against a crash in Qt's macOS accessibility
    base/      the part that needs Qt Core only: host registration, starting the app, binary standard input and output, the packaged extension's folder
host/          main.cpp of mirantepages-host (Qt Core and Qt Network only)
third_party/
  miniz/       miniz, for zip archives: miniz.c, miniz.h, its LICENSE and VERSION.txt
tools/         the icon tool, the brand logo tool, the macOS signing and packaging scripts, the package check
extension/     the Chrome extension (TypeScript, built with esbuild)
tests/         Qt Test, one executable per test file, in a folder per area
docs/
```

## Main classes

| Class | Area | Does |
|---|---|---|
| `Model` | core | Holds groups, projects, tasks, tab groups, items and Inbox entries. Emits a signal per change. The UI reads only from it. |
| `Store` | core | Loads the workspace into `Model`, writes changed entities with `QSaveFile`, watches the folder, reports conflict copies. |
| `GroupFilter` | core | The toolbar's group filter: which groups, Inbox entries and focus tab groups the views and the extension's protocol show. See [group filter](ui.md#group-filter). |
| `samepage` | core | Whether two web addresses are the same page, and which items of tab groups hold one, in the sidebar's order. The extension's `findPages` and Show Selected in Sidebar on a temporary tab use it. |
| `FileWriter` | core | Writes files with `QSaveFile` after 500 ms of quiet, in the order changed, and remembers its own writes. |
| `FolderWatcher` | core | Watches the workspace folder with `QFileSystemWatcher` and reports changed and removed files, and conflict copies, after 300 ms of quiet. |
| `KindRegistry` | kinds | Maps a kind id to its `ItemKind`. |
| `ProfileManager` | web | Owns one `QWebEngineProfile` per profile, made on first use. Saves each download to the download folder under a free name, or asks where when the setting says so, and hands it to `DownloadList`. |
| `DownloadList` | web | Every download of the app, newest first: follows the running ones, pauses, resumes and cancels them, and keeps the list in `downloads.json`. |
| `ViewPool` | web | Counts hidden pages and unloads the oldest above the limit. |
| `PageArea` | web | A page with its permission bar and its load error and "page stopped" messages, at full width or in the mobile version's column. |
| `MobileMode` | web | The user agent and column width of a page in mobile version. |
| `ChromeVersion` | web | Chrome versions: the engine's, the estimate of the stable channel's, and a user agent with another version. |
| `EngineIdentity` | web | The engine's own user agent on Google's sign-in pages, through a profile's request interceptor and a script. |
| `PageIdentity` | web | What one page tells sites when it differs from its profile: the mobile version and a newer Chrome version, through a request interceptor and a script. |
| `SingleInstance` | web | One process per web data folder; a later start hands over to it. |
| `IconCache` | web | Pages' icons by page, and one per host for pages not loaded yet, in the app's local data folder. |
| `WebView`, `MarkdownView` | kinds | The views of the two kinds, made through `ItemKind::createView()`. |
| `BrowserOnlyView` | kinds | The view of a web page item that opens only in the browser: Open in Browser instead of a page. |
| `WordLineEdit` | kinds | The line edit under the address fields: a double-click keeps whole words selected when the mouse moves before the release. |
| `CopyAddressButton` | kinds | The page toolbar's Copy Address button, in both views of a web page item. |
| `MainWindow` | ui | Sidebar, a `TabArea`, and the warning, conflict, Undo and update bars. Saves and restores what each workspace shows. |
| `MainToolBar` | ui | The toolbar across the top: Sidebar, Back, Forward, New, Inbox, the group filter's box, the search field that opens the switcher, Downloads with its progress ring, and Settings. |
| `TabArea` | ui | The breadcrumb and the shown tab group, Inbox or Trash, with the open ones kept out of sight, and the tab shortcuts. |
| `Breadcrumb` | ui | The shown tab group's group, project, task and name, as flat buttons on a band of the group's colour, the name on a pill of its own. |
| `TabLoader` | ui | Staged loading of an opened tab group's pages. |
| `EntityActions` | ui | Every command that creates, edits, moves or deletes an entity, for menus, drops, the Inbox and the trash. Runs the dialogs, then calls `Model`. |
| `DestinationPicker` | ui | The "Move to…" dialog: search, recent destinations, the tree of tab groups or tasks. |
| `OpenedAddresses` | ui | Links opened from outside the app, from the command line, a later start or macOS's open events, kept until the window and no dialog wait. |
| `ConflictBar` | ui | Lists conflict copies with Keep current, Use other and Compare. |
| `TrashView` | ui | The trash as a list, shown like the Inbox. |
| `FavoritesView` | ui | The favorite items as a list, shown like the Inbox, with where each lives; `favorites::entries()` lists them. Its Shortcuts tab lists the item shortcuts. |
| `ItemShortcutKeys` | ui | Listens to the keys of items, in every window, and asks the window to open the item; `itemshortcuts::entries()` lists them, and `itemshortcuts::refusal()` says which keys an item cannot have. |
| `DuplicatesDialog` | ui | The Duplicate Pages window: pages saved more than once, a set per page with its copies, to go to a copy or remove the extra ones; `duplicates::find()` in core lists them. |
| `RecentView` | ui | The items changed and opened last, in two tabs, shown like Favorites; `recent::changed()` and `recent::opened()` list them, and `RecentlyOpened` keeps the opened ones in `DeviceSettings`. |
| `TabHistory` | ui | The steps of what the page area showed, each a view and its current item, behind History > Back and Forward and the toolbar's buttons; it skips and drops steps whose view is gone. |
| `TrashDetailsDialog` | ui | What a project or task in the trash held, as read-only text. |
| `ItemIcons` | ui | The icon each item shows: its own, its host's, its page's or its kind's line icon. Tells the views when icons change. |
| `ImageIcons` | ui | The image files chosen as icons, in the workspace's `icons/` folder: copies them in and watches the folder. |
| `BrandIcons`, `LogoPicker` | ui | The Simple Icons brand logos, drawn in their colours, and the dialog that picks one. |
| `TabGroupView` | ui | One open tab group: its `TabStrip`, the current view's toolbar, and a stack of the item views, including temporary tabs. A focus tab group's view reads its references instead. |
| `PageOwners` | ui | Hands an item's page from one `TabGroupView` to another of the same kind, so a page that moves to another tab group, or to another focus tab group, keeps its history and is not reloaded. `TabArea` has one for each kind. |
| `FocusGroupDialog` | ui | The name and colour of a focus tab group. |
| `ExtensionServer` | bridge | The `QLocalServer` and its connections. Passes requests to `ProtocolHandler`, sends `openTabs` and `workspaceChanged`. |
| `ProtocolHandler` | bridge | Answers the extension's requests: checks them and calls `Model`. |
| `HostRelay` | host | The host's work: relays messages between Chrome and the app, reconnects, answers `startApp`. |
| `HostRegistration` | platform | Writes and removes the host's manifest for Chrome, and on Windows its registry key. |
| `BrowserOpener` | bridge | Opens addresses in the default browser with `QDesktopServices::openUrl()`, or in Chrome through `ExtensionServer` when the extension is connected. `addOpenInBrowserActions()` in ui adds its menu entries. |
| `PageFreezer` | web | Freezes the pages of minimised windows, and of every window while the app is hidden. |
| `Switcher` | ui | The `Ctrl+K` switcher over tasks, tab groups, focus tab groups and items. |
| `UpdateChecks` | ui | Asks whether a newer version is out, through `shared::update_check`, at start, every hour and from Help > Check for Updates…, and keeps its state in the device settings. |
| `UpdateBar` | ui | Tells of a newer version, with Download, What's New and Skip This Version. |
| `DownloadsWindow` | ui | The Downloads window: the list under day headings, a card per download with its buttons, the search and Clear All. |
| `InstallExtensionDialog` | ui | Settings > Install the Extension…: the steps, the folder of the packaged extension, Show Folder and Copy Address. |
| `PluginVersion`, `PluginManifest` | plugins | SemVer 2.0.0 versions and their order; `manifest.json` and its rules. |
| `PluginSnapshot` | plugins | One read of one plugin, never changed: its manifest, its files in memory, its icon's bytes, or the rule it breaks. Shared by the library, the scheme handler and the pages. |
| `plugins::readArchive()`, `readFolder()`, `pack()` | plugins | Read a `.mpplugin` archive from memory, or a debugging folder, by the archive rules; write a folder into an archive that gives the same bytes each time. |
| `PluginLibrary` | plugins | The plugins of this computer: the files in `plugins.d` and the debugging folders, read on its own threads, their states, installing and uninstalling, and the open workspace's plugin list compared with them. |
| `PluginSchemeHandler` | web | Serves one plugin's snapshot under `mirante-plugin://<id>/`, and the API's scripts under `/_mirante/`, with the content security policy. |
| `PluginProfiles` | web | One off-the-record profile per plugin, with its scheme handler and an interceptor that blocks everything outside the plugin; and the profile of Inspect's developer tools. |
| `PluginPage` | web | A plugin's page: no navigation away, no windows, no permissions, WebRTC limited. |
| `PluginKind`, `PluginView` | kinds | The Plugin kind, its new-item choices, and its view: the page with the version bar, or a placeholder. |
| `PluginBridge` | kinds | The one object a plugin page reaches through `QWebChannel`. Checks the rate, method, permission and arguments of each call, and answers `fetch` and secrets later. A dropped page's bridge ignores later calls, cancels its requests and drops their answers. |
| `plugins::checkFetch()`, `checkTarget()`, `followRedirect()` | plugins | `PluginFetchRules`: the rules of the API's `fetch`, as pure functions: addresses, hosts, methods, headers, bodies, time limits and redirects. |
| `PluginNetwork` | web | Makes the plugins' `fetch` requests with one `QNetworkAccessManager`, without cookies or cache: a queue per plugin, redirects followed through the rules, time and size limits. |
| `SecretStore`, `KeychainStore` | web | A key store of text values by key, and the system's, through QtKeychain. Tests use `FakeSecretStore`, in `tests/support/`. |
| `PluginSecrets` | web | The plugins' secrets: checks, the index of names in device settings, and the values in a `SecretStore`, one job at a time. |
| `plugins::accountFor()`, `accountProblem()`, `accountHeader()` | plugins | `PluginAccountRules`: the accounts that plugins share, as pure functions: which one a request uses, and what one may hold. |
| `PluginAccounts` | web | Those accounts, per workspace: their fields in device settings, and their tokens through `PluginSecrets`. |
| `workspaceKey()` | core | A workspace's id as a safe name for folders, settings keys and key store keys. |
| `PluginPlaceholder` | kinds | What a plugin tab shows when its plugin does not run: name, reason and one button. |
| `NewItemMenu` | ui | Fills the `+` menus with every kind's new-item choices. |
| `AccountsDialog`, `AccountDialog` | ui | The list of accounts, and adding or editing one, also when a plugin asks for it. |
| `PluginsDialog`, `PluginInstallDialog` | ui | The plugins of this computer and of the workspace; installing, updating, reinstalling or downgrading one. |
| `PluginNoticeBar` | ui | Names the workspace's plugins that are missing or older on this computer, once per opening. |

## Data flow

- A change from the UI or the extension calls a `Model` method. `Model` emits a signal. `Store` writes the entity's file after 500 ms. The UI updates from the signal.
- A change on disk from another computer makes `Store` read the file and update `Model` in place. The same signals update the UI. A reload is never written back.
- An open `TabGroupView` matches its tabs to the tab group's items by id, so a reload that reorders or adds items keeps loaded pages.

## What is copied from Mirante

Mirante Pages copies code from `mirante-core` and `mirante-modules`, under the same MIT license, and changes it to fit. It does not depend on them. See [decision 0001](decisions/0001-qt6-in-its-own-repository.md).

| From Mirante | Changes |
|---|---|
| `Store`, JSON helpers, conflict-copy detection and dialog, migrations | New entity types; no root dashboards, no `files/` folder yet |
| `ProfileManager`, profile dialog, user agent fix, `.lock` single instance | The effective profile adds the tab group level; no app profile, custom schemes or old-folder moves |
| `ViewPool`, `PageFreezer`, page error and "page stopped" messages, popup dialog, permission bar, `AddressField` | Tabs instead of cells; the address field is editable. `PageKeys` is not needed. |
| Notes view and `MarkdownView` | Becomes the Markdown kind |
| `AppStyle`, with its drawing of tabs, tab close buttons and tool buttons, push buttons without a focus ring, and forms that fill their dialog | None to the drawing. The tab strip adds icons, colour dots and drag on top of it. See [look](ui.md#look). |
| `AttachedDialogs` for macOS | Split into a file per system, as the next line of [Build](#build) says |
| `DialogScreens`, a Windows fix that opens a dialog on its window's screen | Split into a file per system, as the next line of [Build](#build) says |
| `Tray` with its native macOS status item, `GlobalHotkey`, `LoginItem`, `ActiveSpace`, `appIsInFront()`, hiding to the tray and the settings' Window section | Split into a file per system; no attention count or notifications; no sign-in checkbox in the Windows setup. `bringToActiveSpace` and `CurrentDesktop` come from favdir instead. So does `WindowPlacement`, the window's place per monitor setup ([decision 0101](decisions/0101-the-window-keeps-a-place-per-monitor-setup.md)). See [decision 0034](decisions/0034-tray-global-hotkey-and-start-at-sign-in.md) and [decision 0044](decisions/0044-main-window-comes-to-the-current-desktop.md). |
| `MiranteDeploy.cmake`, the bin folder of each build | Copies the host too, and runs when either executable changes; on macOS the copy is signed ad hoc ([decision 0036](decisions/0036-macos-bin-folder-signed-ad-hoc.md)) |
| `SpinningIcon` and `BusyBar`, the turning icon and the moving line of a cell that refreshes | Show a page that loads, in the page toolbar's Reload button and along the top of the page |
| Line icons in `resources/icons/` | New icons are drawn in the same style |
| Header tint and group colour palette | The tint goes on the item tab strip instead of cell headers |
| Sidebar tree and `SidebarDelegate`, with its rounded selection, group pills, project tints, project and task markers and indentation; hiding the sidebar, with `F4` instead of `Ctrl+B`; `Ctrl+K` switcher | New levels; the markers in the Normal colour only, since there are no priorities; no dashboards or Focus |
| Build, CI, packaging and signing (macOS notarisation, Windows setup, `.deb`), changelog fragments, decision record format | Adds the host executable and the extension |

Code from elsewhere:

| From | Where | Changes |
|---|---|---|
| [miniz](https://github.com/richgel999/miniz) 3.1.2, MIT licensed | `third_party/miniz/`: the release's amalgamated `miniz.c` and `miniz.h`, its `LICENSE`, and `VERSION.txt` naming the release | None. Built as the static C library `mp_miniz`, with `MINIZ_NO_STDIO`, since archives are read from and written to memory, and without warnings of ours. `src/plugins/Miniz.h` includes it without its zlib-compatible names. See [decision 0076](decisions/0076-miniz-and-qtkeychain.md). |

Not copied: the layout tree and dashboards, the module system and manifests, settings screens other than the Window section, accounts, tokens and the keychain, the status cache and attention, the tray's notifications, quick add, translations.

## Build

- CMake, with presets for `dev`, `release` and `ci`, and a `Taskfile.yml` for common commands, as in Mirante.
- Code that only some systems compile is in files of its own in `src/platform/`, named for those systems: `AppLauncher_windows.cpp`, `AppLauncher_macos.cpp`, `AppLauncher_linux.cpp`, or `BinaryStdio_macos_linux.cpp` for two. Shared code asks it, as `platform::backspaceDeletes()` or `platform::fileNamesIgnoreCase()`, instead of testing the system. Tests follow the same names (`tests/platform/tst_app_launcher_windows.cpp`, `tests/support/TestRegistry_windows.cpp`), and so does CMake: the compiler's options, the install and the bin folder (`cmake/MpTargets_<system>.cmake`, `cmake/MpInstall_<system>.cmake`, `cmake/MpDeploy_<system>.cmake`), the app's icon and bundle (`src/App_<system>.cmake`), the host's folder (`host/Host_<system>.cmake`) and the Objective-C++ code (`src/platform/Platform_macos.cmake`). `MP_SYSTEM` in `cmake/MpTargets.cmake` is the build's only test of the system: `mp_select_system_files` keeps only the source files of the system it builds for, `mp_include_system_files` includes only its CMake files, and CI's `platforms` rules run a system's build when its files change. See [decision 0033](decisions/0033-tiered-ci.md).
- Qt 6.10 (6.10.3 to start). See [decision 0023](decisions/0023-qt-6-10.md). The presets find Qt through the environment variable `QT_ROOT_DIR`. CI installs the same version and sets that variable. See [decision 0024](decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md).
- A Qt module is added in the milestone that first uses it. M1 uses Core, Gui, Widgets, Svg and Test. WebEngineWidgets comes in M3, and Network with it, for the single instance's local server. WebChannel comes in M7, for the plugins' API; Qt WebEngine already depends on it, so the packages already carried it. DBus comes in M8 on Linux only, linked by QtKeychain for KWallet; it is part of `qtbase`.
- QHotkey 1.5.0, for the global hotkey, is fetched at configure time and built static, as in Mirante. See `cmake/MpDependencies.cmake`. On Linux it needs the X11 headers, `libx11-dev`.
- [QtKeychain](https://github.com/frankosterfeld/qtkeychain) 0.18.0, BSD licensed, for plugin secrets in the system's key store, is fetched at configure time by URL and SHA-256, and built static for Qt 6 without its translations. See `cmake/MpDependencies.cmake` and [decision 0076](decisions/0076-miniz-and-qtkeychain.md). On Linux it needs `libsecret-1-dev` and `pkg-config` to build, and the `.deb` depends on `libsecret-1-0`, named by hand in `cmake/MpInstall_linux.cmake` because QtKeychain opens it at run time.
- `shared::update_check`, which reads the `update.json` of the latest release, comes from [personal-ai-shared](https://github.com/RangelReale/personal-ai-shared), the modules the user's apps share. Its tag `v0.2.0` is fetched at configure time, with only that module and without its tests. It needs C++20 and CMake 3.25 ([decision 0051](decisions/0051-cpp20-and-cmake-3-25.md)). The release workflow attaches the `update.json` it reads. See [decision 0052](decisions/0052-check-for-updates-with-personal-ai-shared.md).
- `mirantepages-host` is a second executable target, linked to the `mp_host` library only, so it uses Qt Core and Qt Network. The libraries are `ui -> kinds -> web -> plugins -> core`, `ui -> bridge -> host -> platform_base`, `ui -> platform -> platform_base`, and `web -> platform_base` and `plugins -> platform_base`. `mp_plugins` uses Qt Core and miniz only; `mp_kinds` adds Qt WebChannel. It is placed next to the app: inside `Contents/MacOS/` of the macOS bundle, so it is signed and notarised with the app; next to the `.exe` on Windows; in `/opt/mirantepages/bin` on Linux. In a build it is next to the app's executable too: in the bundle on macOS, in `build/<preset>/src` on Linux and in `build/<preset>` on Windows, where Qt builds every executable in the top build folder. The install layout of each package is in [decision 0030](decisions/0030-packages-from-cmake-install-and-cpack.md).
- Each build makes `<build>/bin`, a copy of the app and the host that starts without Qt on `PATH`: `windeployqt` on Windows, the bundle with `macdeployqt` on macOS, a plain copy on Linux. Chrome needs it on Windows to start the host. See `cmake/MpDeploy.cmake` and [decision 0028](decisions/0028-bin-folder-as-in-mirante.md).
- The extension builds with `npm run build` in `extension/`, with esbuild and TypeScript. CI builds it, and the app's packages carry the built extension in an `extension` folder. Its tests use Vitest with a fake `chrome` object.
- Packages come from `cmake --install` and CPack, as in Mirante: a signed and notarised `.dmg` on macOS, an NSIS setup on Windows and a `.deb` on Ubuntu, each with the host and the built extension. `tools/check-package.py` checks the install. Each package offers the app as a browser for `http` and `https` links ([decision 0042](decisions/0042-open-links-as-a-browser.md)): the bundle's `resources/macos/Info.plist.in`, the setup's registry keys and the desktop file. `.github/workflows/release.yml` builds them on a version tag and makes a draft release. See decisions [0030](decisions/0030-packages-from-cmake-install-and-cpack.md) and [0031](decisions/0031-releases-from-a-version-tag.md).
- The brand logos in `resources/brands/simple-icons.json` are built from the `simple-icons` npm package by `tools/make-brand-icons.mjs` (`task brand-icons SIMPLE_ICONS_DIR=<extracted package>`). Its output is committed. See [decision 0049](decisions/0049-custom-item-icons.md).
- The app icon and the extension's are drawn from `resources/app/mirantepages.svg` by `tools/make-icons.mjs` (`task icons`), which needs `rsvg-convert`. Its output is committed. See [decision 0035](decisions/0035-app-icon-monte-with-a-bookmark.md).

## Tests

- **core**: JSON conversion, unknown fields kept, migrations, the pure edits, `FileWriter`, `FolderWatcher`, `Store` writes and reloads, conflict copies, moving a tab group between task files, Inbox filing, two stores on one folder.
- **core** also: the profile an item uses, the open tabs in the device settings, fuzzy matching, making a new workspace, `workspaceKey()` (`tst_workspace_key`), and the sets of duplicate pages (`tst_duplicates`).
- **web**: `ProfileManager`, `WebPage`'s rules, `PageArea`'s messages and column, the mobile version's headers and JavaScript values (`tst_mobile_mode`), the reported Chrome version's headers and JavaScript values (`tst_chrome_version`), the engine's own user agent on listed origins (`tst_engine_identity`), `ViewPool`, `SingleInstance`, `IconCache`, `PageFreezer`, `DownloadList` with a real download from a local file (`tst_download_list`). Tests that make pages use `tests/support/WebTestMain.h`. `SingleInstance` also hands over links. The `mirante-plugin` scheme's serving (`tst_plugin_scheme`), the style kit's theme (`tst_plugin_theme`) and the plugin page's sandbox (`tst_plugin_page`), whose tests register the scheme through `tests/support/PluginTestMain.h`. The plugins' `fetch` against a local HTTP server (`tst_plugin_network`), and their secrets over `tests/support/FakeSecretStore.h`, never the real key store (`tst_plugin_secrets`).
- **plugins**: versions and their order (`tst_plugin_version`), manifests (`tst_plugin_manifest`), every archive rule with archives built in the test (`tst_plugin_archive`), debugging folders (`tst_plugin_folder`), packing (`tst_plugin_packer`), the rules of `fetch` (`tst_plugin_fetch_rules`), and `PluginLibrary`'s states, installing, debugging folders, reading on and off, and the workspace's list (`tst_plugin_library`). The test plugins are in `tests/data/plugins/`: `hello`, the hand-check plugin; `minimal`; `bridge-probe`, whose page runs the API's calls for the view's tests; and the pages of the scheme and sandbox tests, in `web/`.
- **kinds**: each kind's `acceptsUrl`, `configFromUrl`, default title, the web view's saved address, zoom, mobile version, newer Chrome version and loading, and the Markdown save rules; the kinds' new-item choices; the plugin kind's choices and placeholders, and its view and bridge with a small test plugin (`tst_plugin_kind`, `tst_plugin_view`).
- **bridge**: `BrowserOpener` with a fake URL handler; from M4, every protocol message against a `Model` with fixture data, including the checks (bad schemes, too many items, unknown ids, protocol version), with a fake socket. `BrowserOpener` with a fake extension connection and a fake URL handler.
- **host**: framing of the 32-bit length messages and of lines, relaying in both directions, reconnecting, `startApp`, with a fake app server and a fake launcher; the server name and the extension id.
- **platform** also: host registration in a temporary folder, what the host starts, the packaged extension's folder, the window icon's files, registering the global hotkey, and the guard for Qt's macOS accessibility, with fake table cells (`tst_accessibility_guard_macos`).
- **ui**: the commands of `EntityActions`, selecting several tabs and their drags and menu, the dialogs, the destination picker, sidebar drops, the Inbox and Trash lists, the conflict and Undo bars, opening and closing tab groups, temporary tabs and Keep, drag reordering, staged loading, the breadcrumb, restoring the shown tab group, the Inbox previews, the switcher, freezing the pages of minimised windows and a hidden app, hiding to the tray, the window's place per monitor setup (`tst_window_placement`), the settings' Window section and the daily check for updates, the update checks against manifests in a temporary folder and the update bar (`tst_update_checks`), Help > Check for Updates…, New Workspace, Install the Extension, links opened from outside (`tst_opened_addresses`), the brand logos and their picker (`tst_brand_icons`), item icons, image files and host icons (`tst_item_icons`), focus tab groups, pages moved between tab group views without a reload (`tst_page_owners`), the `+` menus (`tst_new_item_menu`), the Plugins dialog (`tst_plugins_dialog`), the install dialog and Settings' Plugins group, and the plugin notice bar (`tst_plugin_notice_bar`), Favorites and item shortcuts (`tst_favorites_view`), Recent (`tst_recent_view`), Duplicate Pages (`tst_duplicates_dialog`) and the Downloads window (`tst_downloads_window`).
- **extension**: choosing what to send, the waiting queue, reconnecting, reloading after an update of the app, `openTabs` making a Chrome tab group, the import page.

Tests run on Linux, macOS and Windows in GitHub Actions, on the offscreen platform where they can.
