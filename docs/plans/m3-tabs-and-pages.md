# M3 code plan: tabs and pages

This plan implements [milestone M3](../roadmap.md#m3-tabs-and-pages). It builds on M2, which edits the workspace and keeps it in step with the folder, but shows each item as a placeholder.

M3 shows the items themselves:

- Web pages in Qt WebEngine, with login profiles, the page toolbar, the saved address, find and zoom.
- Markdown notes, with Edit and Preview.
- A working tab strip: reorder, add, paste or drop an address, close with Undo, move to another tab group, temporary tabs and Keep.
- Several open tab groups with staged loading, restored at the next start, and detached windows.
- The view pool, which unloads hidden pages above a limit.
- Open in Browser, through the system's default browser.

The code comes from Mirante where it exists: `ProfileManager`, `WebPage`, `PageArea`, `LoginDialog`, `ViewPool`, `SingleInstance` and `AddressField` from `mirante-core/src/web` and `src/items`, `ProfilesDialog` and `DetachedWindow` from `mirante-core/src/ui`, the Notes view from `mirante-modules/notes/NotesView.cpp` and its renderer from `mirante-core/src/module_api/widgets/MarkdownView.cpp`. Each copied file starts with a comment that names its source.

## Headers

The headers that task T0 commits are the reference. They say what each class does. This plan says how the parts fit, and the rules that the headers do not. Where they differ, the headers are right.

## Changes to the documents

T0 makes these changes:

- **[Decision 0026](../decisions/0026-a-new-tab-is-a-page-without-an-address.md)**, proposed: `+` and `Ctrl+T` add a web page item without an address at once; the first address loaded in it becomes its saved address.
- **[Decision 0027](../decisions/0027-detached-windows-close-their-tab-groups.md)**, proposed: a tab group is open in one window at a time; closing a detached window closes its tab groups.
- **[ui](../ui.md)**: the `+` button and its menu; the top tab's context menu; detached windows; the Inbox preview tabs; the tab group menu now has Open in Browser and Copy All Addresses; the shortcuts on macOS; `--web-data`.
- **[Item kinds](../item-kinds.md#the-kind-interface)**: the view is an `ItemView`, with a toolbar, `configChanged()`, and load and unload for pages; `ItemContext` as in its header; `createEditor()` is left for a later kind.
- **[Web views](../web-views.md)**: `--web-data <folder>` and the hand-over to a running instance; app shortcuts and editing keys need no code of their own (Mirante's `PageKeys` is not copied).
- **[Data model](../data-model.md#device-settings)**: the open tabs are kept per workspace; how many pages load at once.
- **[Architecture](../architecture.md)**: the `web` and `bridge` libraries now; Qt Network comes in M3 for the single instance; the new classes and test files.

## Source layout

```
src/core/Profiles.{h,cpp}          which profile an item uses (pure)
src/web/                           new library mp_web: Widgets, Network, WebEngineWidgets
  ProfileManager.{h,cpp}           (from Mirante's ProfileManager)
  WebPage.{h,cpp}                  (from Mirante's WebPage)
  PageArea.{h,cpp}                 (from Mirante's PageArea)
  LoginDialog.{h,cpp}              (from Mirante's LoginDialog)
  ViewPool.{h,cpp}                 (from Mirante's ViewPool)
  SingleInstance.{h,cpp}           (from Mirante's SingleInstance)
  IconCache.{h,cpp}                pages' icons by host
src/bridge/                        new library mp_bridge: Gui
  BrowserOpener.{h,cpp}            Open in Browser; M4 adds the extension
src/kinds/                         now links mp_web and Widgets
  ItemView.h, ItemContext.h        what a view is and what it may use
  web/WebView.{h,cpp}              the page toolbar and a PageArea
  markdown/MarkdownView.{h,cpp}    (from Mirante's Notes view)
src/ui/
  PageServices.h                   the services pages use
  ItemContexts.{h,cpp}             the contexts of item and temporary tabs
  TabLoader.{h,cpp}                staged loading
  TabArea.{h,cpp}                  top tab bar and pages, shared by windows
  DetachedWindow.{h,cpp}           a window without the sidebar
  ProfileChooser.{h,cpp}           the profile choice of dialogs
  ProfilesDialog.{h,cpp}           (from Mirante's ProfilesDialog)
  SettingsDialog.{h,cpp}           pages at once, hidden page limit
tests/support/WebTestMain.h        main() for tests that make pages
tests/web/, tests/bridge/          new test folders
```

Changed: `DeviceSettings`, `ItemKind` and both kinds, `EntityActions`, the group, tab group and item dialogs, `ItemPlaceholder` (now an `ItemView`), `TabStrip`, `TopTabBar`, `TabGroupView`, `InboxView`, `MainWindow`, `main.cpp`, the CI workflow.

Libraries: `ui -> kinds -> web -> core`, `ui -> bridge -> core`, `ui -> platform`. Kinds reach the line icons only through `ItemContext::lineIcon()`, since the icons are compiled into `mp_ui`.

## Part 1: web

### Profiles

`profiles::ofItem()` and its siblings in `src/core/Profiles` follow [data model](../data-model.md#profile): the first of the item's, the tab group's, the group's and the workspace default's profile that the workspace lists, else the first profile. An Inbox item uses its own profile, else the default.

`ProfileManager` is Mirante's, without the moves of old folders (`removeOldProfiles`, `adoptRootProfiles`, `adoptProfilesOf`) and without the app profile and the custom schemes. Each profile's data folder is `root/<workspace>/p-<profile id>`, where `<workspace>` is the workspace id, or a hash for an id that is not a plain name. The storage name given to Qt is `<workspace>_p-<profile id>`. The manager also handles downloads for each profile it makes: it asks `setDownloadPath()`'s function, which by default shows a save dialog in the system's download folder, and accepts or cancels the request.

### Pages

`WebPage` is Mirante's, but a new window that is not a sign-in popup emits `newTabRequested()` instead of opening the external browser. `classifyNewWindow()` takes the request's destination: `InNewDialog` is a sign-in popup, in a `LoginDialog` sized by `loginDialogSize()`; the others are temporary tabs. Permissions as in Mirante: clipboard and notifications are asked; camera, microphone, screen capture and location are denied.

`PageArea` is Mirante's without `PageKeys`: Qt WebEngine already keeps editing keys in a text field and lets other app shortcuts through, as [web views](../web-views.md#page-behaviour) asks. A failed load with a network error shows the error and Reload; a server's error page shows as it is; a page whose process ends shows "The page stopped" and Reload.

### ViewPool

Mirante's `ViewPool`, with a limit of 12 and two additions: `contains()`, and `isFull()`, true when the hidden loaded views reach the limit, which stops staged loading. A view added again is not added twice. Markdown views are never added.

### SingleInstance

Mirante's, with the server name `mirantepages-<hash>`. `main.cpp` takes the lock on the web data folder before it makes any profile. A later start hands over its `--workspace` folder and exits. The running instance then opens that workspace, unless a dialog is open or it is the open one, and comes to the front. A start that cannot take the lock, and whose holder does not answer, says so and exits. `--web-data <folder>` chooses another web data folder, so two instances on one computer can open one workspace with `--settings` and `--web-data` each, to check sync.

### IconCache

Pages' icons by host name, in `<app local data>/icons`, as PNG files. A tab shows the cached icon of its saved address's host until its page loads, then the page's own icon, which is stored again.

## Part 2: kinds

### The interface

`ItemKind` gains `usesProfile()`, `viewKeys()` and `createView()`, with defaults for test fakes. A view is an `ItemView`: a `QWidget` with an optional toolbar, `configChanged()`, and for pages `load()`, `unload()`, `currentUrl()`, `openRequest()` and `focusAddress()`. An `ItemContext` gives it its config, `updateConfig()`, `setPageTitle()`, `setPageIcon()`, its `QWebEngineProfile`, line icons, `openInBrowser()`, `openTemporaryTab()` and `openNewWindow()`.

### WebView

The Web page kind's view, for items and temporary tabs.

- **Toolbar**: Back, Forward, Reload (Stop while loading), the address field, Save this page, Back to saved, Open in Browser. Icons `back`, `forward`, `reload`, `stop`, `save-page`, `saved`, `browser`, drawn in the style of `resources/icons` (Mirante has `back`, `reload` and `open in browser` to copy). The address field is adapted from Mirante's `AddressField`, but editable: it shows the current address, selects all on focus, and on `Enter` loads `typedAddress()` of its text. `Escape` puts the current address back.
- **Saved address.** Save this page and Back to saved show only for an item, never for a temporary tab, and only while `sameAddress(currentUrl(), saved)` is false. Save this page calls `updateConfig()` with `url` replaced. Back to saved loads the saved address. An item whose config has no `url` takes the first committed address of its page as its `url` (decision 0026).
- **Load and unload.** The view starts unloaded, showing an empty page area. `load()` makes a `PageArea` in `context.profile()`, applies the zoom, connects the page's `newTabRequested` to `context.openNewWindow()`, and loads the address of the last unload, else the saved address. With neither, it loads nothing and emits `loadFinished()` at once. `unload()` keeps `currentUrl()` and deletes the `PageArea`. `loadedChanged()` reports both.
- **Title and icon.** After each load, `context.setPageTitle(page title)`; on each icon change, `context.setPageIcon(icon)`.
- **openRequest()** makes the `PageArea` if needed and calls `request.openIn(page)`.
- **Find.** `Ctrl+F` shows a find bar above the page: a field, Previous, Next, a match count, and a close button; `Enter` finds the next match, `Shift+Enter` the previous, `Escape` closes the bar and clears the highlight.
- **Zoom.** `Ctrl++`, `Ctrl+-` and `Ctrl+0`, in Chrome's steps (0.25, 0.33, 0.5, 0.67, 0.75, 0.8, 0.9, 1, 1.1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4, 5). The zoom is saved with `updateConfig()`, as `zoom`, removed when 1.
- **Open in Browser** (`Ctrl+Shift+O`): `context.openInBrowser({currentUrl()})`.
- **configChanged()**: a new saved address updates the buttons only; a new zoom applies.
- The shortcuts are actions on the view with `Qt::WidgetWithChildrenShortcut`, so they act in the current tab only.

### MarkdownView

Mirante's Notes view and its Markdown renderer, with the rules of [item kinds](../item-kinds.md#markdown). The toolbar holds Edit and Preview as two checkable tool buttons. `Ctrl+E` switches. A link click in the preview calls `context.openTemporaryTab(url)` for `http` and `https`; other links do nothing. Saving calls `updateConfig()` with `text` set, or removed when empty, keeping other keys. `configChanged()` replaces the text only without an unsaved change, and keeps the cursor where it can.

## Part 3: tabs

### PageServices and contexts

`MainWindow` makes one `PageServices` from the model, the kinds, its `EntityActions`, the device settings and the `WebServices` that `main.cpp` passes. Every `TabArea`, `TabGroupView` and the `InboxView` use it.

`createItemView()` and `createTemporaryView()` in `ItemContexts` make a view with its context. The context is a `QObject` child of its view, so a view's destructor, such as `MarkdownView` saving its text, can still use it. An item context:

- `config()` reads the item from the model on each call;
- `updateConfig()` calls `EntityActions::setItemConfig()`;
- `setPageTitle()` calls `EntityActions::setTitleFromPage()`;
- `setPageIcon()` stores the icon in the `IconCache` for the host of the view's `currentUrl()`, and calls `TabHost::setTabIcon()`;
- `profile()` is `ProfileManager::profile(profiles::ofItem())`, or null without a manager;
- `openInBrowser()` calls `BrowserOpener::open()`;
- `openTemporaryTab()` and `openNewWindow()` go to the `TabHost`.

A temporary context has the config `{"url": address}` and the profile it was given, ignores `updateConfig()`, and passes `setPageTitle()` to `TabHost::setTabTitle()`.

### TabGroupView

Matches its tabs to the tab group's items on every change, as M2's does, with these additions:

- **Views.** Each item's view comes from `createItemView()`. A view is made again, at the same place and current if it was, when its item's kind changes, when its effective profile changes, or when its config changes in keys outside the kind's `viewKeys()`. Otherwise `configChanged()` is called when the config changed. The tab shows the item's title, and the page's icon from the `IconCache` when it has one, else the kind's line icon. An unloaded heavy view's tab shows its icon in the disabled mode.
- **Header.** The tinted header holds the strip, a `+` tool button, and under them a stacked area with the current view's `toolbar()`. The `+` button adds a blank page on click; its menu holds New Web Page and New Markdown Note.
- **Temporary tabs.** `openTemporaryTab()` and `TabHost::openNewWindow()` add a temporary tab right of the tab that opened it, after other temporary tabs it opened, with `TabStrip::temporaryId()` as its id, in italics, with a Keep button, and make it current, except for a background tab request (`InNewBackgroundTab`), which stays behind. Temporary tabs stay right of their opener through syncs; when the opener goes, they stay where they are. Closing one, or the tab group, drops it.
- **Keep.** `keepCurrent()` and the Keep button make a new item id, remember that the temporary tab's view belongs to it, and call `EntityActions::addPage()` with the view's `currentUrl()`, the tab's title, before the next item tab, and that id. The sync that follows finds the remembered view and relabels the tab instead of making a new one. The kept item has `titleFromPage` set.
- **Reorder.** The strip is movable. When an item tab moves, `EntityActions::moveItem()` puts it before the next item tab to its right. A temporary tab moves freely.
- **Close.** `×`, middle click and `Ctrl+W` call `EntityActions::removeItem()`, which asks unless Shift is held and offers Undo; a temporary tab closes at once.
- **Drops and paste.** Links dropped on the strip, and `Ctrl+V` on the strip, call `EntityActions::addPage()` for each address a kind accepts, at the drop place, or after the current tab.
- **Tab context menu.** An item: Duplicate, Rename… (the item dialog), Copy Address, Open in Browser, Move to…, Close Tab. A temporary tab: Keep, Copy Address, Open in Browser, Close Tab. The empty strip: New Web Page, New Markdown Note, Paste Address.
- **Loading.** The first `showEvent()` loads the current view, then starts a `TabLoader` with the other heavy views: right of the current one first, then those left of it. The loader's `atOnce` is `DeviceSettings::loadAtOnce()` and its `full()` is the pool's `isFull()`. When an unloaded view becomes current, it loads at once.
- **Pool.** A heavy view that loads is added to the pool with an unload function that unloads it. The view's show and hide events set its visibility in the pool. A view being deleted is removed first.
- **Profiles cleared.** On `ProfileManager::profileClearing(id)`, views whose profile is `id` unload; on `profileCleared(id)`, the current one loads again.

### TabStrip

The headers say what it does. A drag along the strip reorders; a drag more than 30 pixels below or above the strip starts a `QDrag` with `dragdata::makeRow({Item, id})` for an item tab, so the drop lands on a top tab or a sidebar tab group; a temporary tab does not leave the strip. The Keep button is a small tool button with the `keep` icon on the tab's left side, set with `setTabButton()`. `urlsDropped()` accepts `text/uri-list` and plain text that parses as an address.

### TabLoader

The header says what it does. It holds `QPointer`s, so deleted views are skipped. A view that never reports `loadFinished()` holds its slot; the loader gives up waiting for one after 30 seconds and starts the next.

### EntityActions

New commands, each with its tests: `addItem()`, `addPage()`, `addBlankPage()`, `duplicateItem()`, `setItemConfig()`, `setTitleFromPage()`, `openInBrowser()` and `copyAllAddresses()`, as their comments say. They check `Store::canChange()` on the task file as other commands do. The tab group's sidebar menu gains Open in Browser (with `BrowserOpener::actionText()`) and Copy All Addresses after Open, when an opener is set. T0 already passes the profiles to the three dialogs and applies a changed profile.

## Part 4: windows

### TabArea

`MainWindow`'s top tab bar, pages and their code move into `TabArea`, shared with `DetachedWindow`. It updates a tab group's top tab from its `TabGroupView`'s signals, closes the tab when the view says the tab group is gone, and emits `tabsChanged()` for every change worth saving. `TopTabBar::itemDropped()` calls `EntityActions::moveItem()` to the end of that tab group. `detachRequested()` comes from the menu's Move to New Window and from `TopTabBar::detachRequested()`; only tab groups can detach, not the Inbox or the Trash.

### Shortcuts

`TabArea` makes these actions with `Qt::WindowShortcut`, acting on `currentTabGroupView()`:

| Command | Windows and Linux | macOS |
|---|---|---|
| New web page | Ctrl+T | Cmd+T |
| Close tab | Ctrl+W | Cmd+W |
| Close tab without asking | Ctrl+Shift+W | Cmd+Shift+W |
| Keep | Ctrl+S | Cmd+S |
| Next tab | Ctrl+Tab, Ctrl+PgDown | Control+Tab, Cmd+Option+Right |
| Previous tab | Ctrl+Shift+Tab, Ctrl+PgUp | Control+Shift+Tab, Cmd+Option+Left |
| Tab 1 to 8, last tab | Ctrl+1 to Ctrl+9 | Cmd+1 to Cmd+9 |

On macOS, Qt's `Ctrl` is Command and `Meta` is Control, so Control+Tab is `Meta+Tab`.

### DetachedWindow

A `QMainWindow` with a `TabArea` and no sidebar or menus of its own; on macOS the menu bar stays the app's. Its title is its current tab group's name and the app's name. It closes when its area is emptied. Closing it closes its tab groups (decision 0027).

### MainWindow

- Holds a `TabArea` instead of its own bar and pages. `openTabGroup()` makes the tab current in whichever window has it, raising that window, else opens it in the main window.
- `detachTab()` takes the view from its area and adds it to a new `DetachedWindow`, placed a little right of and below the window it came from, the same size. Move to Main Window does the reverse.
- **Open tabs.** After a workspace opens, `ProfileManager::setWorkspace()` gets its id, then the open tabs are restored from `DeviceSettings::openTabs()`: the main window's tabs, then each detached window with its geometry, then the current tab of each window and the current item of each tab group. Ids that no longer name an open-able tab group are skipped. The state is saved on every `tabsChanged()`, when a detached window closes, and before the workspace changes or the app quits. When the main window closes, the state is saved before the detached windows close, so they are restored next time.
- **Menus.** File gets Settings… (`QAction::PreferencesRole`). A new Profiles menu holds Manage Profiles…, which runs `ProfilesDialog` and then sets the workspace in the model, removes the deleted profiles' logins with the manager, and passes `clearProfile()` for Clear Data….
- **Inbox.** The `InboxView` gets the page services for its previews.
- The pool's limit and the loader's count come from the settings at start and after Settings….

### InboxView previews

The Inbox's view gets a `QTabBar` above its list: the first tab, "Entries", shows the list and cannot close; each preview is a closable temporary tab made with `createTemporaryView()` in the entry item's profile, loaded at once and made current. A double-click on an entry opens its preview, or makes its open preview current. Previews are dropped when the Inbox closes. The Inbox's view is the preview tabs' `TabHost`: a page that opens a new tab opens another preview tab.

### main.cpp

Before the application: `Qt::AA_ShareOpenGLContexts`. Then the options, adding `--web-data <folder>`; the single instance on the web data folder; the `ProfileManager` on it; the `ViewPool` with `hiddenPageLimit()`; the `IconCache` in `<app local data>/icons`; the `BrowserOpener`; the main window with these `WebServices`. The services outlive the window, so they are made before it. A hand-over from a later start opens its workspace and raises the window.

## Part 5: dialogs

- **ProfileChooser** lists the inherited entry, then the profiles by name. The three dialogs show it on a "Profile" row only when they are given profiles, and the item dialog only for a kind that `usesProfile()`. `value()` returns the chosen profile in the entity's `profile`.
- **ProfilesDialog** is Mirante's, adapted to `WorkspaceInfo`: a list of profiles with the default marked "(default)", and buttons Add…, Rename…, Delete…, Set as Default and Clear Data…. Delete… asks first and names what happens: "Delete profile Work? Pages that use it will use the default profile, and its logins on this computer are removed."
- **SettingsDialog** has two spin boxes: "Pages that load at once" (1 to 10) and "Hidden pages kept loaded" (0 to 100), with a line under each that explains it.

## Part 6: tests

| Test | Covers |
|---|---|
| `core/tst_profiles` | each level of the profile choice; profiles not listed are skipped; the first profile when the default is not listed; Inbox items |
| `core/tst_device_settings` (more) | open tabs per workspace with detached windows and current items; the two counts, their defaults and limits |
| `web/tst_profile_manager` | storage names and paths per workspace; one profile per id; persistent cookies; the user agent; clearing and removing; downloads answered by the test |
| `web/tst_web_page` | `permissionHandling()`, `classifyNewWindow()`, `newTabRequested` for a `target="_blank"` link, `loginDialogSize()` |
| `web/tst_page_area` | a failed load shows the message and Reload loads the address that failed |
| `web/tst_view_pool` | the limit, oldest hidden first, `isFull()`, adding twice |
| `web/tst_single_instance` | lock, held elsewhere, hand-over, server names |
| `web/tst_icon_cache` | store and read back, file names, a second cache reads the files |
| `bridge/tst_browser_opener` | only http and https, in order, through the handler |
| `kinds/tst_web_view` | load and unload keep the current address; saved address buttons, Save and Back; the first address of a blank item; zoom saved; `typedAddress()` and `sameAddress()`; title and icon reach the context; a new window request reaches the context |
| `kinds/tst_markdown_view` | starts in Preview with text, else Edit; the save rules and timing; a change from elsewhere; links go to the context |
| `kinds/tst_kind_registry` (more) | `usesProfile()`, `viewKeys()`, views made by `createView()` |
| `ui/tst_tab_group_view` (more) | views made again only when they should be; temporary tabs and Keep; reorder; close with and without Shift; drops and paste; staged loading order and the pool; profile clearing |
| `ui/tst_tab_strip` | ids, temporary tabs, Keep button, drop and paste signals |
| `ui/tst_tab_loader` | at once, order, skipped views, stop when full, the time limit |
| `ui/tst_entity_actions` (more) | the new commands, the tab group menu |
| `ui/tst_dialogs` (more) | the profile choice in each dialog; the profiles dialog; the settings dialog |
| `ui/tst_tab_area` | open, close, take, current tab, tabsChanged, the top tab's text, dot and tooltip, the shortcuts |
| `ui/tst_main_window` (more) | detach and move back; restore at start; Manage Profiles; Settings |
| `ui/tst_inbox_view` (more) | previews open, reuse and close |

Tests that make pages use `MP_WEB_TEST_MAIN` from `tests/support/WebTestMain.h`, load `data:` addresses or files in a temporary folder only, and use a temporary folder for the profile manager. Tests of tabs use fake kinds with light views where they do not need pages.

## Tasks for parallel work

As in M1 and M2, with M1's [rules](m1-app-skeleton.md#rules), [roles](m1-app-skeleton.md#roles) and [brief](m1-app-skeleton.md#brief-for-an-agent), with "m1" read as "m3". The machine's build lock is `gobuild`: every compile runs as `gobuild cmake --build --preset dev -j 6`, so only one compile runs on the machine at a time.

| Task | Branch | Work | Owns | Needs | Effort |
|---|---|---|---|---|---|
| T0 | `m3-tabs-and-pages` | Every header of this plan, with stubs that compile. The CMake and CI changes. The document changes. | everything it creates; afterwards the headers belong to the coordinator | none | coordinator |
| T1 | `m3-web` | Part 1 and `core/Profiles`, with their tests. | `src/web/*.cpp`, `src/core/Profiles.cpp`, `tests/web/`, `tests/core/tst_profiles.cpp` | T0 | high |
| T2 | `m3-dialogs` | Part 5, `DeviceSettings`, `BrowserOpener`, with their tests. | `src/ui/{ProfileChooser,ProfilesDialog,SettingsDialog,GroupDialog,TabGroupDialog,ItemDialog}.cpp`, `src/core/DeviceSettings.cpp`, `src/bridge/`, `tests/ui/tst_dialogs.cpp`, `tests/core/tst_device_settings.cpp`, `tests/bridge/` | T0 | medium |
| T3 | `m3-tabs` | Part 3, with its tests. | `src/ui/{ItemContexts,TabLoader,TabGroupView,TabStrip,ItemPlaceholder,EntityActions}.cpp`, `tests/ui/tst_{tab_group_view,tab_strip,tab_loader,entity_actions}.cpp`, the `keep` icon | T0 | high |
| T4 | `m3-pages` | Part 2, with its tests. | `src/kinds/**/*.cpp` and new private files there, `tests/kinds/`, the toolbar icons | T1 | high |
| T5 | `m3-windows` | Part 4, with its tests. | `src/ui/{TabArea,TopTabBar,DetachedWindow,MainWindow,InboxView}.cpp`, `src/main.cpp`, `tests/ui/tst_{tab_area,main_window,inbox_view,smoke}.cpp` | T2, T3 | high |
| T6 | none | The coordinator: build and test both presets, the review, the roadmap, the checks list. | any | all | coordinator |

**Waves.** Wave 1: T1, T2 and T3 at once. Wave 2: T4 when T1 is merged, and T5 when T2 and T3 are merged. Then T6.

## Checking

- **Automatic:** the tests above, in the `dev` and `release` presets on macOS, and in the `ci` preset on macOS, Windows and Linux once the user pushes.
- **Review:** a review agent at high effort reads the milestone's diff and this plan, and lists problems. The coordinator fixes or answers each one.
- **By hand:** [m3-checks.md](m3-checks.md), on macOS, in a release build, including sign-in to sites that work in Mirante.

## Out of scope

- Freezing pages while the app is hidden (`PageFreezer`): M5.
- The extension's path for Open in Browser: M4.
- The `Ctrl+K` switcher: M5.
- Dragging a top tab onto another window's bar: a tab moves between windows with its menu, or by dragging it out to a new window.
- Signing and notarising, which the release build of the checks does not need.

## Changes during implementation

These were decided while M3 was built.

- **Saved addresses are http or https.** Save this page, and a blank item taking its first address, save only `http` and `https` addresses. On another page, such as a local file, only Back to saved shows.
- **Address comparison** ignores the fragment, treats an empty path as "/", and drops the default port, as Chromium does, so a saved `https://example.com` matches the loaded `https://example.com/`.
- **The page title reaches the item after a successful load only**, not on every title change, so the task file is not written while a page changes its title.
- **`loadFinished()`** is emitted queued when there is nothing to load or the view is already loaded, and also when a view is unloaded during a load, so staged loading moves on.
- **The address field** drops typed text that was not entered when it loses focus.
- **`addPage()` always sets `titleFromPage`**, also with a title given, since a kept tab passes the page's title and should keep following it.
- **`setTitleFromPage()` says nothing** when the task file cannot be changed, since pages report titles on their own. `setItemConfig()` informs the user, as other commands do.
- **Copy All Addresses** is always in the tab group's menu; Open in Browser only with an opener.
- **The Keep button** goes on the side of the tab opposite its close button, which is on the left on macOS.
- **`adoptTemporaryView()` and `TabLoader::setTimeLimit()`** were added to the headers, for Keep and for tests.
- **Profiles.** Names must differ, ignoring case. The profiles dialog has OK and Cancel, since the window applies its value after OK. Deleting the default names the profile that becomes the default.
- **Tests of the web view** run a small HTTP server on 127.0.0.1, since saved addresses must be `http` or `https`. Nothing leaves the computer.

### After the review

Two reviews of the milestone's diff led to these changes.

- **`ItemView::savePending()`**, with `TabGroupView::savePending()` and `TabArea::savePending()`. A note writes its pending text at once. The window calls it before the store flushes: on a workspace change, on close and on quit. A tab group view calls it before an item's tab closes, so Undo brings the item back with its last edits.
- **Profiles going away.** `ProfileManager::profileRemoved()` comes before a profile is deleted. Tab group views close their temporary tabs in it, and the Inbox closes its previews in it. On `profileClearing()`, temporary tabs and previews unload as item views do. `WebPage` counts its pages per profile, and a released profile is deleted only when none is left. While its folder is cleared or removed, the id gives a temporary profile.
- **`clearProfile()`** ignores an id that is not a plain name, as `removeProfile()` does.
- **A web view** emits `loadedChanged(true)` after its last use of the page area, so the view pool may unload it at once. `load()` does nothing while a load is pending.
- **The address field** keeps typed text while its context menu is open.
- **`IconCache`** writes with `QSaveFile`, about a second after a change, keeps icons up to 64 pixels, and puts `_` before a host named like a Windows device.
- **Quitting.** An application event filter saves the open tabs and the views' edits on `QEvent::Quit`, before Qt closes any window, so a quit from the Dock or at logout keeps detached windows. Restored detached windows show when the main window first shows.
- **The Inbox's keys** sit on the list page, so they do not act in previews.
- **Manage Profiles** applies only the profiles and the default onto the current workspace info.
- **A tab group whose task is in the trash** does not open. If it is removed while its view is made, `tabGroupRemoved()` comes on the next turn of the event loop, so the window can close it.
- **Reordering.** During a drag, `QTabBar` moves the tab past each neighbour and reports the neighbour in `tabMoved`. The strip now records the pressed tab's id and emits `tabDragged(id)` once, when the tab is let go, if the order changed. The tab group view then anchors each temporary tab to the tab on its left, and calls `moveItem()` only when the items' order differs from the model. A tab dragged out of the strip puts back the tabs it passed, and takes the pressed tab's item.
- **Keep** leaves the kept tab where it is: temporary tabs of the same opener right of it are anchored to the new item. The new item names the temporary tab's profile when it differs from what the tab group gives.
- **Closing an item's tab** calls the view's `savePending()` before `removeItem()`.
- **Paste on the strip.** The strip takes focus on a click (`Qt::StrongFocus`), so `Ctrl+V` reaches it after a click on a tab. After that click the keyboard focus is on the strip, not in the page. A page or the address field keeps `Ctrl+V` while it has focus.
- **One address parser**, `TabStrip::addressesOf()`, serves drops and paste.
- **`profileCleared()`** loads the current page again only in a tab group that is shown; a hidden one loads it when shown.

