# Browser extension

The Chrome extension connects Chrome to the app in both directions:

- **Chrome to the app:** send the current tab, the selected tabs or a whole Chrome tab group to a tab group, or to the Inbox.
- **The app to Chrome:** open pages in Chrome, as a Chrome tab group when the app sends a whole tab group. See [opening pages in the browser](web-views.md#opening-pages-in-the-browser).

It is a Manifest V3 extension in TypeScript, kept in `extension/` in this repository. It talks to the app through Chrome's native messaging. See [decision 0010](decisions/0010-native-messaging-for-the-extension.md).

It is made for Google Chrome only. Other Chromium browsers, such as Edge and Brave, would need their own host registration: another manifest folder per system, and on Windows another registry key. `HostRegistration` keeps Chrome's in one place per system, so others can be added later. See [decision 0017](decisions/0017-extension-for-chrome-only.md).

```
Chrome extension ──stdin/stdout──▶ mirantepages-host ──local socket──▶ Mirante Pages
   (service worker)    (Chrome starts it)                (QLocalServer)
```

## What it can send

See [decision 0012](decisions/0012-extension-sends-tabs-selections-and-chrome-groups.md).

| Source | How the extension finds it | What the app receives |
|---|---|---|
| Current tab | `chrome.tabs.query({active: true, currentWindow: true})` | One item |
| Selected tabs | `chrome.tabs.query({highlighted: true, currentWindow: true})`, when more than one tab is selected | One item per tab, in tab order |
| A Chrome tab group | The current tab's `groupId`, then `chrome.tabGroups.get()` and `chrome.tabs.query({groupId})` | One item per tab, with the group's title and colour |

Each item carries the tab's address and title. The app keeps that title as it is; an item without a title is named after its host and takes its page's title when it loads. See [decision 0046](decisions/0046-imported-titles-stay-as-chrome-showed-them.md). Only `http` and `https` addresses are sent. Others, such as `chrome://` pages, are listed as skipped.

## The popup

The toolbar button opens a popup. See [decision 0013](decisions/0013-destination-picker-and-inbox.md).

```
┌──────────────────────────────────────────┐
│ Already in Logs (Work › …)  [Show in App]│
│ Send: (•) This tab  ( ) 4 selected tabs  │
│       ( ) Tab group "MR review" (6 tabs) │
│ ┌──────────────────────────────────────┐ │
│ │ Search…                              │ │
│ └──────────────────────────────────────┘ │
│ Recent                                   │
│   ● Review MR 13500   Work › backend › … │
│   ● Logs              Work › backend › … │
│ All                                      │
│   ▾ Work                                 │
│     ▾ backend                            │
│       ▾ SW-1234                          │
│           ● Review MR 13500              │
│ [ Send to Inbox ]                        │
└──────────────────────────────────────────┘
```

- **What to send.** The choices that apply are shown: this tab; the selected tabs, when there are several; the current tab's Chrome tab group, when it is in one. The default is the tab group when the tab is in one, else the selected tabs, else this tab.
- **Pages already saved.** At the top, the popup says where the pages to send are saved already, with **Show in App**, as [below](#pages-already-saved).
- **Where to send it.** A search field, recent destinations, then the tree of groups, projects, active tasks and tab groups. Clicking a tab group sends at once. The popup does not make new tab groups: that would add a row under every task and make the list too long. A new tab group is made in the app, or from the [import page](#importing-chromes-tab-groups).
- **Send to Inbox** sends without choosing.
- **Import Tab Groups…**, at the bottom, opens the [import page](#importing-chromes-tab-groups).
- After sending, the popup shows "Sent 6 pages to Review MR 13500" with **Open in app**, and closes after two seconds. Open in app shows the tab group at the first page sent, whose row the sidebar selects.
- The tree comes from the app each time the popup opens. The last copy is kept in `chrome.storage.session` so the popup draws at once, and is replaced when the answer arrives.
- **When the app is not running**, the popup says so, with **Start Mirante Pages**, and still offers **Send to Inbox**. Pages sent to the Inbox while the app cannot be reached wait in `chrome.storage.local` and are sent when it can, in order. The badge on the button shows how many wait. A waiting send leaves the queue when the app answers it; one the app refuses for good, such as a bad request, is dropped so it cannot block the others. If the connection drops after the app saved a send but before its answer arrived, the send goes again, so the Inbox may get the same page twice; a page is never lost.

## Pages already saved

The popup warns when pages to send are in the workspace already. It still lets them be sent. See [decision 0061](decisions/0061-the-popup-says-where-pages-are-saved.md) and [decision 0098](decisions/0098-show-a-saved-page-in-the-app.md).

- When the app is running, the popup sends `findPages` once, with the addresses of every choice. Without an answer, such as from an app that does not know `findPages`, it says nothing.
- The note shows at the top of the popup, above the choices, on the notice's background. For one page, it names the first place that holds it and how many others do: "Already in Logs (Work › backend › SW-1234) and 1 other place." For several, it counts the saved pages and names the places: "2 of 6 pages are already saved, in Logs and the Inbox."
- A tab group's row in the tree says "Already here" when it holds every page to send, or "2 of 6 here" when it holds some.
- **Show in App**, beside the note, shows the first place the note names in the app, at the page's tab, and closes the popup: the tab group at the first item that holds the page, with the item's row selected in the sidebar, or the Inbox with the entry selected. The window comes to the front. For several pages, it shows the first saved page. With an app that names no items, it shows the tab group, or the Inbox, alone.
- The note and the rows change with the choice of what to send.
- Places are tab groups, of active and of closed tasks, and the Inbox. Tasks in the trash are left out.
- Two addresses are the same page when they match after dropping a trailing `/` at the end of the path and an empty fragment (`#`). The host's case and percent-encoding do not matter. The scheme, the query and a fragment must match.
- The context menu and the keyboard shortcut send without the popup, so they do not warn.

## Importing Chrome's tab groups

The popup's **Import Tab Groups…** link opens the extension's import page in a tab. See [decision 0019](decisions/0019-import-chrome-open-tab-groups.md).

- The page lists every tab group open in Chrome, in all windows, with `chrome.tabGroups.query({})`: its colour, name, number of tabs and window.
- Each row has a check box and a destination: the Inbox, or a task, where it becomes a new tab group with the same name and colour. A row whose name matches a tab group in the app says so.
- **Import** sends each checked group with `addItems`, one request per group, and marks each row when it is done.
- Chrome's API sees only tab groups that are open in a window. A saved tab group that is closed must be opened in Chrome first. The page says so at the top.
- Importing copies. It never closes or changes Chrome's tab groups.

## Other ways to send

- **Context menu** on a page, on a link and on a tab: "Send to Mirante Pages Inbox". On a link it sends the link's address.
- **Keyboard shortcut** (Chrome's `commands`, suggested `Alt+Shift+S`): send the current tab to the Inbox. The user can change it at `chrome://extensions/shortcuts`.

## Permissions

| Permission | Why |
|---|---|
| `nativeMessaging` | To talk to the app |
| `tabs` | To read the address and title of selected tabs and of a tab group's tabs, not only the active tab |
| `tabGroups` | To read a Chrome tab group's name and colour, and to make a tab group when the app opens pages |
| `contextMenus` | For the context menu entries |
| `storage` | For the cached tree, the waiting pages and the version of the last reload |

The `tabGroups` permission also lets the import page list all open Chrome tab groups.

The extension reads no page content and injects no scripts.

## Native messaging host

`mirantepages-host` is a small program that ships with the app, next to its executable. Chrome starts it when the extension calls `chrome.runtime.connectNative("com.rrgmc.mirantepages")`. It uses only Qt Core and Qt Network.

- Chrome writes each message to the host's standard input as a 32-bit length, in native byte order, followed by UTF-8 JSON. The host answers on standard output in the same form. A message from the host to Chrome may be at most 1 MB.
- The host connects to the app's `QLocalServer`, named `mirantepages-<user name>` (a socket file on macOS and Linux, a named pipe on Windows). The server accepts only connections from the same user (`QLocalServer::UserAccessOption`).
- Between host and app, messages are the same JSON, one per line.
- The host relays messages both ways and checks nothing but size and JSON syntax. The app does all the checks.
- When the host reaches the app, it tells the extension `{"type": "appStatus", "running": true}`. When the app is not running, or goes away, it says `{"type": "appStatus", "running": false}` and tries to connect again every two seconds. Meanwhile it answers each request with the error `appNotRunning`.
- The host answers `startApp` itself, which the popup's **Start Mirante Pages** button sends. It starts the app only then, and answers `running: true` once it reaches the app, or `running: false` after 20 seconds. On Windows the app inherits no handles from the host, since the host's standard input and output are Chrome's pipes: an app holding them would hide the host's exit from Chrome.
- Only the first instance of the app on a computer serves the extension. A second one, started with `--web-data` to check sync, finds the server name taken and leaves it.
- The extension keeps the connection open while Chrome runs. In Manifest V3, an open native messaging port keeps the service worker alive, so the app can send `openTabs` at any time. When the port closes, the extension connects again after a short delay.

### Installing the host

Chrome finds the host through a manifest file:

```json
{
  "name": "com.rrgmc.mirantepages",
  "description": "Mirante Pages",
  "path": "<absolute path of mirantepages-host>",
  "type": "stdio",
  "allowed_origins": ["chrome-extension://<extension id>/"]
}
```

| System | Where the manifest goes (for the current user) |
|---|---|
| macOS | `~/Library/Application Support/Google/Chrome/NativeMessagingHosts/com.rrgmc.mirantepages.json` |
| Linux | `~/.config/google-chrome/NativeMessagingHosts/com.rrgmc.mirantepages.json` |
| Windows | Any file; the registry key `HKCU\Software\Google\Chrome\NativeMessagingHosts\com.rrgmc.mirantepages` has its path as default value |

- The app writes the manifest at start when it is missing or names another path, for example after an update moved the app. Only the instance that serves the extension writes it. Settings shows the state and has Register and Unregister buttons, enabled only in that instance. Unregister is remembered on this computer, so the next start does not register again; Register clears it. The code is in `src/platform/base/`.
- `allowed_origins` names the extension's id, `dnhfgobemfcoaoakclcnjdgeiiilgkgg`. The extension's `manifest.json` carries a fixed `key`, so the unpacked copy has the same id on every computer.
- The Linux `.deb` installs into `/opt/mirantepages`, so the manifest's `path` is `/opt/mirantepages/bin/mirantepages-host`.

## Installing the extension

The extension is not in the Chrome Web Store. The app's packages carry the built extension in a folder named `extension`, and the user loads it once. See [decision 0018](decisions/0018-extension-loaded-unpacked-from-the-app.md).

| System | Folder |
|---|---|
| macOS | `Mirante Pages.app/Contents/Resources/extension` |
| Windows | `extension` in the install folder, beside `bin` |
| Linux | `/opt/mirantepages/extension` |

Settings > **Install the Extension…** shows the steps, with a button that shows the folder and one that copies `chrome://extensions`:

1. Open `chrome://extensions` and turn on **Developer mode**.
2. Choose **Load unpacked** and pick the folder.

- Chrome loads an unpacked extension from that folder each time it starts. Chrome may show a reminder that developer mode extensions are on.
- On macOS, Chrome reads the folder inside the app bundle. If the user moves the app, the extension must be loaded again, and the host manifest is rewritten at the next start.

### Updating the extension

An update of the app replaces the files in the extension's folder. Chrome uses the old ones until it starts again or the extension reloads, so the extension reloads itself. See [decision 0115](decisions/0115-the-extension-reloads-itself-after-an-update.md).

- When the app's version in `hello` differs from the extension's, the extension calls `chrome.runtime.reload()`. Chrome then reads the files again. This is so with any protocol number.
- It does so once for each version of the app, which it keeps in `chrome.storage.local` as `reloadedFor` until the versions match. Otherwise it would reload forever when Chrome loaded it from another folder than the app's.
- It waits while pages are being sent or tabs opened, and while the popup or the import page is open, which a reload would close. It looks again every two seconds. Meanwhile the popup says "The extension updates itself once its popup and import page are closed."
- Pages waiting for the app stay in `chrome.storage.local`. The cached tree in `chrome.storage.session` is lost, and the popup asks the app for it again.
- When the versions still differ after the reload, the popup says "Reload the extension at chrome://extensions". Settings says from the start that the versions differ, that the extension updates itself when it is not in use, and to reload it if the message stays.
- `VERSION` changes only with a release, so development builds of the app and the extension can have different files under the same version. The extension does not see that: reload it at `chrome://extensions`.

## Protocol

Every message is a JSON object with a `type`. A request has an `id`, chosen by the sender. Its answer has the same `type` and a `replyTo` with that id, or `type: "error"`.

### From the extension

| Type | Request fields | Answer fields |
|---|---|---|
| `hello` | `protocol` (1), `extensionVersion` | `protocol`, `appVersion`, `workspace` (`id`, `name`) |
| `listDestinations` | | `groups`: the tree of groups, projects, active tasks and tab groups, each with `id`, `name` and, for groups and tab groups, `colour`, a Chrome colour name or `"#rrggbb"`; `recent`: tab group ids. While the app's [group filter](ui.md#group-filter) shows one group, only that group |
| `addItems` | `target`, `items` | `tabGroupId` (or `inbox: true`), `added`, `skipped`; for a tab group, `itemIds`: the new items' ids, in order. The app's sidebar selects the first new item's row, with its parents expanded; nothing opens and the window stays where it is |
| `findPages` | `urls`: at most 500 addresses | `found`: one list per address, in order, of the places that hold it: `{"tabGroupId", "name", "path", "itemId"}`, where `path` is the names of its group, project and task and `itemId` the first item there that holds the page, or `{"inbox": true, "entryId"}`, with the first Inbox entry that holds it. Each place is named once. An address that is not saved, or not `http` or `https`, gets an empty list. While the app's [group filter](ui.md#group-filter) shows one group, only its places count |
| `openInApp` | `tabGroupId`, optional `itemId`; or `inbox: true`, optional `entryId` | none. The tab group shows at the item if it holds it; the Inbox shows with the entry selected if the [group filter](ui.md#group-filter) shows it. The window comes to the front |
| `startApp` | | `running` |

`target` is one of:

- `{"inbox": true, "suggestedName": "…"}`
- `{"tabGroupId": "…"}`
- `{"newTabGroup": {"taskId": "…", "name": "…", "colour": "blue"}}`

Each entry of `items` is `{"url": "…", "title": "…"}`.

### From the app

| Type | Request fields | Answer fields |
|---|---|---|
| `openTabs` | `urls`; optional `group` (`name`, `colour`, always a Chrome colour name: the app sends the nearest one for a `"#rrggbb"` colour) | `opened` |
| `workspaceChanged` | none (an event, no answer) | |

### Errors

An error answer is `{"type": "error", "replyTo": id, "code": "…", "message": "…"}`, with a message for people. The codes:

| Code | When |
|---|---|
| `badRequest` | No `type` or `id`, or a field of the wrong type |
| `unknownType` | A `type` the app does not know |
| `protocolMismatch` | Any request but `hello` after a `hello` with another protocol |
| `noWorkspace` | No workspace is open |
| `readOnly` | The workspace, such as the sample, or the file to change cannot be changed |
| `unknownTabGroup`, `unknownTask` | The id names nothing, or a task in the trash; for a new tab group, also a task that is done or archived |
| `tooManyItems` | More than 500 items, or more than 500 addresses for `findPages` |
| `appNotRunning` | From the host: the app cannot be reached |
| `tooLarge` | From the host: the answer is larger than the 1 MB Chrome takes |

### Rules

- The app answers `hello` with its own `protocol`. If the two differ in their major number, the extension [reloads itself](#updating-the-extension) once; if they still differ, the popup says which side to update.
- The app accepts only `http` and `https` addresses, at most 500 items per request, and cuts titles to 500 characters.
- The protocol gives the extension names and ids only: no item addresses and no Markdown text. `findPages` answers only about addresses the extension sends. The extension cannot delete or change anything except by adding items.
- `addItems` is saved like any other change. If no workspace is open, the app answers with the error `noWorkspace`.
- `recent` is kept in the app's device settings, so it is the same for the popup and the app's own "Move to…".
