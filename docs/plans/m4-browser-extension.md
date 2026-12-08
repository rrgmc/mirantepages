# M4 code plan: browser extension

This plan implements [milestone M4](../roadmap.md#m4-browser-extension). It builds on M3, which shows pages and opens them in the system's default browser.

M4 connects Chrome and the app in both directions, as [browser extension](../browser-extension.md) describes:

- The app's `ExtensionServer`, a `QLocalServer` that answers the [protocol](../browser-extension.md#protocol).
- `mirantepages-host`, the native messaging host that Chrome starts, which relays messages between Chrome and the app.
- The host's manifest, written for Chrome at start and from Settings, on each system.
- The Chrome extension: the popup, Send to Inbox, recent destinations, context menus, the keyboard shortcut, the waiting queue, Start Mirante Pages, and the import page.
- Open in Browser through the extension, which opens a whole tab group as a Chrome tab group.

Nothing is copied from Mirante: it has no extension and no native host. `SingleInstance`, already adapted from Mirante, shows how the app uses `QLocalServer`.

## Headers

The headers that task T0 commits are the reference. They say what each class does. This plan says how the parts fit, and the rules that the headers do not. Where they differ, the headers are right.

## Changes to the documents

T0 makes these changes:

- **[Browser extension](../browser-extension.md)**: the host also sends `appStatus` with `running: true` when it reaches the app; the host answers `startApp` itself, and answers other requests with the error `appNotRunning` while the app cannot be reached; the error codes; only the first instance on a computer serves the extension; Unregister in Settings is remembered, so the next start does not register again; the extension's id.
- **[Architecture](../architecture.md)**: the `host` library in `src/host/` and the executable in `host/`; the Qt Core part of `src/platform/` in `src/platform/base/`; the new classes and test folders.
- **[Data model](../data-model.md#device-settings)**: the device setting that remembers Unregister.

## Source layout

```
src/platform/base/                 new library mp_platform_base: Qt Core only
  HostRegistration.{h,cpp}         the host's manifest for Chrome, per system
  AppLauncher.{h,cpp}              the host starts the app next to it
  BinaryStdio.{h,cpp}              standard input and output in binary mode (Windows)
src/host/                          new library mp_host: Qt Core, Network, mp_platform_base
  ExtensionNames.{h,cpp}           host name, extension id, protocol, server name
  NativeFraming.{h,cpp}            32-bit length messages, and lines
  HostRelay.{h,cpp}                relays between Chrome and the app, reconnects
  StdioChannel.{h,cpp}             reads standard input in a thread, writes standard output
host/main.cpp                      the mirantepages-host executable
src/bridge/                        now links mp_host and Qt Network
  ExtensionLink.h                  what BrowserOpener needs from the extension's side
  Protocol.{h,cpp}                 ProtocolHandler: answers the extension's requests
  ExtensionServer.{h,cpp}          the QLocalServer and its connections
extension/                         the Chrome extension, TypeScript
tests/host/                        new test folder
```

Changed: `BrowserOpener`, `DeviceSettings`, `SettingsDialog`, `MainWindow`, `main.cpp`, the CMake files, the CI workflow.

Libraries: `ui -> bridge -> host -> platform_base`, `bridge -> core`, `ui -> platform -> platform_base`. The host executable links only `mp_host`, so it uses Qt Core and Qt Network only. `mp_add_library()` gains an `EXCLUDE` argument, so `mp_platform` leaves out `base/`, which is its own library.

## Part 1: the host

### Names

`ExtensionNames.h` holds what the app, the host and the extension agree on:

- the host name `com.rrgmc.mirantepages`;
- the extension id `dnhfgobemfcoaoakclcnjdgeiiilgkgg`, which follows from the `key` in `extension/manifest.json`;
- the protocol version, 1;
- `serverName()`: `mirantepages-` and the user name from `USER`, else `USERNAME`, with every character other than a letter, a digit, `.`, `_` and `-` replaced by `_`; `user` when both are empty;
- `hostExecutableName()`: `mirantepages-host`, with `.exe` on Windows.

### Framing

- **Chrome and the host.** Each message is a 32-bit length in native byte order, then that many bytes of UTF-8 JSON. `frameNative()` makes one. `NativeDecoder` takes bytes as they come and gives whole messages. A length above its limit, 64 MiB for messages from Chrome, makes it fail for good: the host then quits, since the stream cannot be resynchronised.
- **The host and the app.** One compact JSON object per line, ended by `\n`. Compact JSON escapes newlines in strings, so a line is always one message. `LineDecoder` gives whole lines and fails for good on a line above its limit, 64 MiB.
- `isJsonObject()` says whether bytes parse as a JSON object.

### HostRelay

The relay does not read or write standard input and output itself: `fromChrome()` takes one message from Chrome, and `toChrome()` gives one to Chrome. So tests drive it without a process.

- `start()` connects to the app's server. On success it emits `{"type": "appStatus", "running": true}`. When a connection fails, or an open one closes, it emits `{"type": "appStatus", "running": false}`, once per change of state and also after the first failed attempt, and tries again every two seconds.
- A message from Chrome that is not a JSON object is dropped, with a line on standard error.
- `startApp` is answered by the host. When the app is connected, the answer is `{"type": "startApp", "replyTo": id, "running": true}` at once. Otherwise the relay calls its launcher, which by default is `platform::launchApp()` with the host's folder, connects at once, and then every 500 ms. The answer comes when the connection is made, with `running: true`, or after 20 seconds, or at once if the launcher fails, with `running: false`.
- Any other message is written to the app as a line while connected. When not connected, a request (a message with an `id`) is answered with `{"type": "error", "replyTo": id, "code": "appNotRunning"}`, and other messages are dropped.
- A line from the app that is not a JSON object is dropped. One above 1 MB, the most Chrome takes, is dropped too; if it carries a `replyTo`, Chrome gets `{"type": "error", "replyTo": …, "code": "tooLarge"}` instead.
- The relay keeps no state about requests: ids and answers pass through.

### StdioChannel and main

`StdioChannel` sets standard input and output to binary mode (`platform::setBinaryStdio()`), reads standard input in its own thread with blocking reads, and emits `message()` for each whole message, queued to the main thread. When standard input ends, or the decoder fails, it emits `closed()`. `write()` frames a message and writes it to standard output, then flushes.

`host/main.cpp` makes a `QCoreApplication`, a `StdioChannel` and a `HostRelay` on `extension::serverName()`, connects them, starts the relay, and quits on `closed()`: Chrome closed the port.

### AppLauncher

`platform::launchApp(hostDir)` starts the app detached and returns whether it started:

- macOS: when `hostDir` ends in `.app/Contents/MacOS`, `/usr/bin/open` with the bundle's path, so the app starts as an app and comes to the front; otherwise `hostDir/mirantepages`.
- Windows: `hostDir/mirantepages.exe`, started without inheriting any of the host's handles, so it does not keep Chrome's pipes open.
- Linux: `hostDir/mirantepages`.

`appExecutable(hostDir)` returns what it would start, for tests.

## Part 2: the app's server

### ProtocolHandler

`ProtocolHandler::handle()` answers one request from the extension, as [the protocol](../browser-extension.md#protocol) says. It does not use sockets, so tests call it with JSON. Every answer has the request's `type` and `replyTo` set to its `id`, or is an error:

```json
{"type": "error", "replyTo": "7", "code": "noWorkspace", "message": "No workspace is open."}
```

The codes, as constants in `Protocol.h`: `badRequest` (no `type`, no `id`, or a field of the wrong type), `unknownType`, `protocolMismatch`, `noWorkspace`, `readOnly`, `unknownTabGroup`, `unknownTask`, `tooManyItems`, and from the host `appNotRunning` and `tooLarge`. The message is for people, through `tr()`.

- A message without an `id` is not a request, and gets no answer, as is an answer (`replyTo`) to a request of the app's.
- **hello** records the extension's `protocol` and `extensionVersion` in the connection's `ConnectionInfo`, and answers `protocol`, `appVersion` (`MP_VERSION`) and `workspace` (`id`, `name`), or `workspace: null` with no workspace open. When the protocols differ, every later request but `hello` gets `protocolMismatch`. Requests before `hello` are answered as usual.
- **listDestinations** answers `groups` and `recent`. `groups` is the sidebar's tree without trashed projects, trashed tasks and tasks that are done or archived, sorted as the sidebar sorts (`Sorting.h`): each group with `id`, `name`, `colour` (its effective `#rrggbb`, from `GroupColours`) and `projects`; each project with `id`, `name` and `tasks`; each task with `id`, `name` (its title) and `tabGroups`; each tab group with `id`, `name` and `colour`. Groups, projects and tasks without tab groups are kept, since a new tab group can be made in a task. `recent` is `DeviceSettings::recentDestinations()` of the workspace, without ids that no longer name a tab group in the tree.
- **addItems** checks that `items` is an array of at most 500 entries, then keeps each entry with an `http` or `https` `url`, and counts the others in `skipped`. A title is cut to 500 characters; an empty one becomes the address's host. Each kept entry becomes a web page item: kind `web`, config `{"url": …}`, the title, `titleFromPage` set, `addedAt` now, `source` `extension`. Then, by `target`:
  - `inbox`: one Inbox entry per item, with `suggestedName` when given and not empty. Answers `inbox: true`.
  - `tabGroupId`: the items go at the end of that tab group, in order. An unknown or trashed one is `unknownTabGroup`.
  - `newTabGroup`: a new tab group at the end of the task, with the name (cut to 500 characters; "New Tab Group" when empty) and the colour (`grey` when not one of Chrome's colours), holding the items. An unknown, trashed or closed task is `unknownTask`.
  - Anything else is `badRequest`.

  Before changing anything: no workspace is `noWorkspace`; a read-only store (the sample), or a task file or Inbox folder that `Store::canChange()` refuses, is `readOnly`. A request with no item left still makes the new tab group, and adds nothing to the Inbox. The tab group of a `tabGroupId` or `newTabGroup` target becomes the first recent destination. Answers `tabGroupId` or `inbox: true`, `added` and `skipped`.
- **openInApp** with a known tab group emits `openInAppRequested()` and answers with no fields. An unknown one is `unknownTabGroup`.
- **startApp** reaches the app only when it runs, so it answers `running: true`.
- Any other `type` is `unknownType`.

The handler finds the workspace's folder and the file checks through `setStore()`, as `EntityActions` does. Without a store, as in tests, every change is allowed and the folder for the recent destinations comes from `setWorkspaceDir()`.

### ExtensionServer

- `listen()` listens on `extension::serverName()`, or the name given, with `QLocalServer::UserAccessOption`. When the name is in use, it tries to connect to it for half a second: if something answers, another instance serves the extension, and `listen()` returns false without taking the name; if nothing answers, the name is stale, and it calls `QLocalServer::removeServer()` and listens again. So only the first instance on a computer, such as the one without `--web-data`, serves the extension.
- Each connection has a `LineDecoder` and a `ConnectionInfo`. Each line is parsed; a line that is not a JSON object is dropped; a decoder that fails closes the connection. Requests go to the handler, and its answer is written back as a line.
- A connection counts as the extension once its `hello` has the app's protocol. `extensionConnected()` is true while one does, and `extensionConnectedChanged()` reports changes. `extensionVersion()` is that of the latest such connection.
- `openTabs()` sends `{"type": "openTabs", "id": "app-<n>", "urls": [...], "group": {"name", "colour"}}` to the latest such connection, without `group` for single pages. Answers to it are dropped: the extension opens the pages, and an error has nowhere useful to go.
- On `Model::modelReset()` and `Model::workspaceChanged()`, every connection that said `hello` gets `{"type": "workspaceChanged"}`.
- `openInAppRequested()` is the handler's signal, passed on.

### BrowserOpener

`setExtension(ExtensionLink *)` gives it the extension's side. `open()` sends the openable addresses with `openTabs()` when the link says the extension is connected, and returns their count; otherwise it opens each with the URL handler, as in M3. `actionText()` is "Open in Browser (Chrome)" while the extension is connected.

## Part 3: registration and the app

### HostRegistration

`platform::HostRegistration` writes and removes the host's manifest, as [installing the host](../browser-extension.md#installing-the-host) says:

```json
{
  "name": "com.rrgmc.mirantepages",
  "description": "Mirante Pages",
  "path": "<absolute path of mirantepages-host>",
  "type": "stdio",
  "allowed_origins": ["chrome-extension://dnhfgobemfcoaoakclcnjdgeiiilgkgg/"]
}
```

- The manifest folder: macOS `~/Library/Application Support/Google/Chrome/NativeMessagingHosts`, Linux `~/.config/google-chrome/NativeMessagingHosts`, Windows `NativeMessagingHosts` in the app's local data folder. Tests set another folder.
- On Windows, the registry key `HKEY_CURRENT_USER\Software\Google\Chrome\NativeMessagingHosts\com.rrgmc.mirantepages` holds the manifest's path as its default value, written with `QSettings::NativeFormat`. Tests set another key under `HKEY_CURRENT_USER\Software\rrgmc-mirantepages-tests`.
- `state()`: `NoHost` when the host executable is missing; `NotRegistered` when no manifest is found (on Windows, also when the key is missing); `Registered` when the manifest's `path` is this host and its `allowed_origins` name the extension; `OtherPath` otherwise. `registeredPath()` is the manifest's `path`.
- `registerHost()` makes the folder, writes the manifest with `QSaveFile`, and on Windows sets the key. `unregisterHost()` removes both; nothing to remove is a success. Both return false with an error text on failure.

### At start

`main.cpp` makes the registration with the host's path next to the app (`QCoreApplication::applicationDirPath()` and `hostExecutableName()`). Unless `DeviceSettings::hostRegistrationOff()`, it registers when the state is `NotRegistered` or `OtherPath`, so a moved or updated app points Chrome to itself. It makes the `ExtensionServer`, gives it the store, listens, and gives it to the `BrowserOpener` and to `MainWindow::setExtension()`.

### Settings

`SettingsDialog` gains a "Browser extension" section when given the registration and the server:

- **Host:** "Registered", "Not registered", "Registered for another copy of Mirante Pages at <path>", or "The helper program mirantepages-host is missing". Register and Unregister buttons, enabled when they would change something. Register calls `registerHost()` and clears `hostRegistrationOff`; Unregister calls `unregisterHost()` and sets it. A failure shows its error under the buttons. They act at once, not on OK.
- **Extension:** "Connected (version 0.1.0)" or "Not connected", following `extensionConnectedChanged()`. When the versions differ: "Reload the extension at chrome://extensions".
- When the server is not listening: "Another Mirante Pages on this computer serves the extension. Register and Unregister in its Settings." Register and Unregister are then disabled.

Install the Extension… comes in M5, with the packages that carry the extension.

### MainWindow

`setExtension(server, registration)` keeps both for Settings…, and connects `openInAppRequested(id)` to `openTabGroup(id)` and `bringToFront()`. `bringToFront()` shows the window, restoring it if minimised, raises it and activates it; `main.cpp`'s hand-over uses it too. The tab group menu reads `BrowserOpener::actionText()` each time it is filled, so "(Chrome)" follows the connection.

## Part 4: the extension

The extension is in `extension/`, in TypeScript, built with esbuild into `extension/dist/`, which is what Chrome loads. T0 commits `manifest.json` with the fixed `key`; the extension's task writes the rest.

```
extension/
  package.json, package-lock.json, tsconfig.json, vitest.config.ts
  build.mjs              esbuild: bundles the three entry points, copies the pages, icons and manifest
  manifest.json          Manifest V3; the build writes the version from ../VERSION
  icons/                 16, 32, 48 and 128 pixel PNG files
  src/
    background.ts        the service worker
    lib/                 protocol types, the connection, the queue, choosing what to send, the tree
    popup/               popup.html, popup.ts, popup.css
    import/              import.html, import.ts, import.css
  tests/                 Vitest, with a fake chrome object
```

- **Manifest.** Name "Mirante Pages", `minimum_chrome_version` 116, the permissions of [the table](../browser-extension.md#permissions), the popup as the action, the service worker as a module, the command `send-to-inbox` suggested as `Alt+Shift+S`, no host permissions and no content scripts.
- **Connection.** The service worker calls `chrome.runtime.connectNative("com.rrgmc.mirantepages")` at start and keeps the port. After `appStatus` with `running: true` it sends `hello`. It sends requests with ids `ext-<n>` and matches answers by `replyTo`; a request with no answer after 15 seconds fails. When the port closes, pending requests fail, and it connects again after two seconds, then four, up to 30. The state (`hostMissing` when the port closes at once with Chrome's "host not found" error, `appNotRunning`, `connected`, `mismatch`) is kept for the popup.
- **Requests from the app.** `openTabs` opens each address as a tab in the last focused normal window (a new window if none), in order; with `group`, it groups the new tabs with `chrome.tabs.group()` and sets the title and colour with `chrome.tabGroups.update()`. It focuses the window and makes the first new tab active, then answers `opened`. `workspaceChanged` clears the cached tree.
- **Choosing what to send** follows [what it can send](../browser-extension.md#what-it-can-send): the choices that apply and the default. Only `http` and `https` addresses are sent; the others are counted as skipped.
- **Popup.** As [the popup](../browser-extension.md#the-popup) shows: what to send, a search field, the recent tab groups, the tree (groups, projects, active tasks, tab groups, and "New tab group…" under each task, which asks for a name in the popup and fills in a Chrome tab group's name and colour), Send to Inbox, and Import Tab Groups…. The cached tree in `chrome.storage.session` draws at once and is replaced by the answer. After sending, "Sent 6 pages to Review MR 13500" with Open in app, and the popup closes after two seconds. Search matches every word of the query against the tab group's name and its path, ignoring case. Arrow keys move through the list and Enter sends.
- **App not running.** The popup says "Mirante Pages is not running", with Start Mirante Pages (`startApp`) and Send to Inbox. With the host missing it says "The Mirante Pages helper is not registered. Open Mirante Pages and check Settings." With different protocol versions it says which side to update; with different versions only, "Reload the extension at chrome://extensions".
- **Waiting queue.** Sending to the Inbox while the app cannot be reached puts the request in `chrome.storage.local`, and the badge shows how many pages wait. When the connection says `hello`, the queue is sent in order; each request leaves the queue when its answer arrives, so nothing is lost if the connection drops halfway. Sending to a tab group needs the app.
- **Context menus** "Send to Mirante Pages Inbox" on a page, a link and a tab (`page`, `link`, and the action's menu), made in `chrome.runtime.onInstalled`. On a link it sends the link's address with the link text, if any, as the title.
- **Keyboard shortcut** `send-to-inbox` sends the current tab to the Inbox.
- **Import page** as [importing](../browser-extension.md#importing-chromes-tab-groups) says: the open Chrome tab groups of all windows with colour, name, tab count and window number; a check box and a destination per row (the Inbox, or an active task from the tree, shown as "Group › Project › Task"); "A tab group named X is already in the app" when the name matches one in the tree, ignoring case; Import sends one `addItems` per checked row, `newTabGroup` with the group's name and colour, or `inbox` with `suggestedName`, and marks each row done or failed.
- The popup and the import page talk to the service worker with `chrome.runtime.sendMessage()`; only the service worker holds the port.

## Part 5: build and CI

- `host/CMakeLists.txt` adds the console executable `mirantepages-host` from `host/main.cpp`, linked to `mp_host`. Its output folder is the app's: `mirantepages.app/Contents/MacOS` on macOS, the app's folder elsewhere. The app target depends on it, so building the app builds the host.
- `tests/CMakeLists.txt` adds the `host` folder, linked to `mp_host`, and `platform` tests link `mp_platform_base` through `mp_platform`.
- The CI workflow gains an `extension` job on Ubuntu with Node 22: `npm ci`, `npm run typecheck`, `npm test`, `npm run build`. The C++ jobs build the host with the app.
- `Taskfile.yml` gains `extension` (build) and `extension-test`.

## Part 6: tests

| Test | Covers |
|---|---|
| `host/tst_native_framing` | a frame's length in native byte order; messages split across reads and several in one read; the limit fails for good; lines; `isJsonObject()` |
| `host/tst_host_relay` | with a fake app server on a unique name: `appStatus` on connect, on failure once, on disconnect; reconnecting every interval; relaying both ways; `appNotRunning` for requests while disconnected; `startApp` connected, started by a fake launcher, launcher failing, time limit; a line over 1 MB with and without `replyTo`; bad JSON dropped |
| `host/tst_extension_names` | `serverName()` with odd user names; the extension id follows from the key in `extension/manifest.json` |
| `platform/tst_app_launcher` | `appExecutable()` for a bundle folder and a plain folder |
| `platform/tst_host_registration` | in a temporary folder: each state, register, unregister, a manifest for another path, a manifest without the extension, a missing host; on Windows, the key under the test key, removed after |
| `bridge/tst_protocol` | every request against a fixture model: `hello` with and without a workspace, the protocol mismatch; `listDestinations` filtering, order, colours, `recent` filtered; `addItems` to each target, schemes skipped, 500 and 501 items, titles cut and defaulted, `source`, colours checked, unknown tab group and task, trashed and closed tasks, read-only, `noWorkspace`, recent recorded; `openInApp`; unknown type; bad requests; messages without `id` |
| `bridge/tst_extension_server` | with a `QLocalSocket` client on a unique name: request and answer lines, two requests in one write, bad lines, `extensionConnected()` after `hello`, `openTabs` to the latest connection, `workspaceChanged` on a reset, a second server refused while the first listens, a stale name taken |
| `bridge/tst_browser_opener` (more) | through a fake link when connected, the handler when not; `actionText()` |
| `core/tst_device_settings` (more) | `hostRegistrationOff()` |
| `ui/tst_dialogs` (more) | the extension section's texts for each state, Register and Unregister, the version message |
| `ui/tst_main_window` (more) | `openInAppRequested` opens the tab group |
| extension, Vitest | choosing what to send; the queue and the badge; reconnecting with back-off; ids and time limits; `openTabs` with and without a group; the tree search; the import page's rows and requests |

## Tasks for parallel work

As in M1 to M3, with M1's [rules](m1-app-skeleton.md#rules), [roles](m1-app-skeleton.md#roles) and [brief](m1-app-skeleton.md#brief-for-an-agent), with "m1" read as "m4". Every compile runs as `gobuild cmake --build --preset dev -j 6`, so only one compile runs on the machine at a time.

| Task | Branch | Work | Owns | Needs | Effort |
|---|---|---|---|---|---|
| T0 | `m4-browser-extension` | Every header of this plan, with stubs that compile. The CMake, Taskfile and CI changes. `extension/manifest.json` with the key. The document changes. | everything it creates; afterwards the headers belong to the coordinator | none | coordinator |
| T1 | `m4-host` | Part 1, with its tests. | `src/host/*.cpp`, `host/main.cpp`, `src/platform/base/{AppLauncher,BinaryStdio}.cpp`, `tests/host/`, `tests/platform/tst_app_launcher.cpp` | T0 | high |
| T2 | `m4-server` | Part 2, with its tests. | `src/bridge/*.cpp`, `tests/bridge/` | T0 | high |
| T3 | `m4-registration` | Part 3, with its tests. | `src/platform/base/HostRegistration.cpp`, `src/core/DeviceSettings.cpp`, `src/ui/{SettingsDialog,MainWindow}.cpp`, `src/main.cpp`, `tests/platform/tst_host_registration.cpp`, `tests/core/tst_device_settings.cpp`, `tests/ui/{tst_dialogs,tst_main_window}.cpp` | T0 | medium |
| T4 | `m4-extension` | Part 4, with its tests. | `extension/` except the key in `manifest.json` | T0 | high |
| T5 | none | The coordinator: merge, build and test both presets, the review, the roadmap, the checks list. | any | all | coordinator |

**Waves.** Wave 1: T1, T2, T3 and T4 at once. Then T5.

## Checking

- **Automatic:** the tests above, in the `dev` and `release` presets on macOS, the extension's tests and build, and the `ci` preset on macOS, Windows and Linux once the user pushes.
- **Review:** a review agent at high effort reads the milestone's diff and this plan, and lists problems. The coordinator fixes or answers each one.
- **By hand:** [m4-checks.md](m4-checks.md), in Chrome, on macOS, Windows and Linux.

## Out of scope

- Install the Extension… in Settings, and the packages that carry the built extension: M5.
- Browsers other than Chrome (decision 0017).
- Signing the host, which comes with the app's signing in M5.

## Changes during implementation

These were decided while M4 was built.

- **Error answers carry a `message`** for people, through `tr()`, in the app and in the host.
- **The server name** keeps ASCII letters and digits only, so the app and the host build the same name from any user name.
- **The host passes messages from Chrome on unchanged**, byte for byte; only a message holding a raw newline is written again as compact JSON. A second `startApp` while the app starts waits for the same start.
- **`listDestinations` without a workspace** answers empty `groups` and `recent`; `hello` says there is no workspace. `openInApp` answers `noWorkspace`.
- **Tab groups in the trash** are unknown to `openInApp` and to the `tabGroupId` target. A tab group of a done or archived task still takes items, as the [errors](../browser-extension.md#errors) say.
- **`addItems` checks** in this order, and changes nothing until all pass: field types, the item count, the workspace, a read-only store, the destination, then `Store::canChange()`. Titles and names are trimmed before they are cut. An `id` may be text or a number and is echoed as given.
- **`openTabs()`** sends nothing when no extension is connected or the list is empty, and sends `grey` for a colour Chrome does not know.
- **Settings** acts on Register and Unregister at once; the setting that remembers Unregister changes only when the action succeeds. On Linux the manifest folder follows `XDG_CONFIG_HOME`.
- **Open in app** of a tab group open in a detached window raises that window, not the main window.
- **The extension** has a `connecting` state until the app answers `hello`, shown as "Connecting…" over the cached tree. An `appNotRunning` answer marks the app as not running. A waiting Inbox send stays in the queue after `appNotRunning`, a closed port, a time-out, `noWorkspace`, `readOnly` or `protocolMismatch`, and is dropped after other errors, so one bad request cannot block the queue. The queue is also sent again on `workspaceChanged`.
- **Links from the context menu** have no title, since Chrome gives no link text; the app then uses the address's host.
- **The popup hides the tree** while the app is not running, the helper is missing or the protocols differ; Send to Inbox and Start Mirante Pages stay.

### After the review

A review of the milestone's diff led to these changes.

- **Addresses are parsed in Qt's tolerant mode**, so addresses with `{`, `}`, `|`, `^` or a stray `%`, which Chrome leaves unencoded, are kept. An address longer than 64 KiB is skipped.
- **Only the instance that serves the extension registers the host** at start, so a second copy started with `--web-data` does not point Chrome to its own host.
- **`ExtensionServer::extensionVersionChanged()`** reports a new latest version without a change of the connected state, so Settings shows the right version and reload note.
- **`platform::executableSuffix()`** holds the one per-system part of the host's file name.
- **The extension** splits sends into requests of at most 500 items, gives `startApp` 25 seconds, treats a host that fails to start as a missing helper, connects at once when the popup opens while the helper is missing, and words a waiting Inbox send by the reason it waits.
- **A waiting send can arrive twice** when the connection drops after the app saved it and before the answer. The app keeps no record of sends, so the extension prefers a duplicate Inbox entry to a lost page.

### After the checks on macOS

- **The settings dialog** opens at the height its wrapped text needs for its width, and keeps that height as its minimum when it is resized or a text changes. It used to open at a fixed size that cut the help lines and squeezed the buttons.
- **Register and Unregister are disabled** in an instance that does not serve the extension, so a second copy cannot point Chrome to its own helper.

### After CI on Windows

- **The settings dialog's minimum width** grows to its widest word. A Windows path is one long word, since its backslashes allow no line break, so a path in an error or a state used to be cut off at the dialog's edge. The test now uses such a path on every system and checks each label's width as well as its height.
