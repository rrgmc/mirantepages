# Plugin system

- Status: Phase 1 is built, as the code plan [m7-plugins.md](../plans/m7-plugins.md) describes; its guide for plugin authors is [plugins.md](../plugins.md). Phase 2 is built, as the code plan [m8-plugins-network.md](../plans/m8-plugins-network.md) describes. Phase 3 is research. Its decisions are recorded, as Accepted, in decisions 0067 to 0076, 0078 and 0079, listed in [decisions](#decisions).
- Date: 2026-12-10

This document describes a plugin system for Mirante Pages in enough detail to implement it. Part 1 is the design: what a plugin is and how it is kept safe. Part 2 is the implementation: classes, files, protocols, settings, build changes, tests, and the checks that end the first phase.

# Part 1: Design

## Why

Mirante Pages keeps web pages, and the only kinds it knows are [Web page and Markdown](../item-kinds.md). Some work worth following is not a page with a useful address: a list kept inside another app, such as the messages marked "for later" in a chat service, or a view that joins data from several places. Code for such things inside the app would be site-specific, and an earlier version of the app showed that code of that kind grows until the app is hard to change.

A plugin system moves that code out of the app. The app stays general; each plugin knows its own site.

## Goals

- **No site-specific code in the app.** The app knows plugins, never the sites they talk to.
- **Nothing to compile.** A plugin is HTML, JavaScript and CSS. Its author may use a build step, but the app needs none.
- **A plugin is a page.** Its tab shows a web page, as every other tab does, so it fits tab groups, focus, staged loading and the memory policy as they are.
- **Installed on each computer.** The user installs a plugin on each computer that uses it. The workspace carries only a list of the plugins it uses, and each item's data.
- **Each computer knows what it lacks.** When a workspace opens, the app can tell which of its plugins are missing or older on this computer, without waiting for a tab to open.
- **Code never arrives by sync.** Nothing a sync tool writes into the workspace folder can add or change code that runs.

## Non-goals

- Plugins that change the app's own interface: menus, the sidebar, the toolbar.
- Plugins in a compiled language, or plugins that run as programs on the computer.
- A plugin store, or plugins by other people. The design must stay safe if one arrives, but sharing is not a goal.
- Getting a plugin onto other computers through the workspace, or checking for new versions over the network.
- Plugins that run with no tab open. See [phases](#phases).

## Overview

```
<web data folder>/plugins.d/notes-board.mpplugin    installed on this computer, never synced
        │
        │  read once into memory and checked
        ▼
Mirante Pages ── mirante-plugin://notes-board/index.html ──▶ the plugin's tab (QWebEngineView)
        ▲                                                        │
        └────────── QWebChannel bridge: data, title, ────────────┘
                    open links, fetch, secrets

workspace (synced), no code:
  workspace.mirantepages   "plugins": [{"id": "notes-board", "name": "Notes board", "version": "1.3.0", …}]
  tasks/<uuid>.json        items {"plugin": "notes-board", "pluginVersion": "1.2.0", "data": {…}}
```

- A plugin is one zip file with the extension `.mpplugin`. The user installs it on each computer; the app keeps its own copy, outside every workspace.
- One general item kind, `plugin`, shows a plugin's page in a tab. Its config names the plugin and holds the plugin's own data for that item.
- The workspace file lists the plugins the workspace uses, with the newest version used. That list and the items' config are the only parts of plugins that sync carries.
- The app serves the plugin's files from memory under its own URL scheme, in a browser profile of the plugin's own, with all other network access blocked.
- The page reaches the app only through a small JavaScript API over `QWebChannel`. Every call is checked against what the manifest asks for.
- Installing is the trust decision. There is no other approval.
- For development, a plugin can also run from a local folder: a [debugging folder](#debugging-folders).

## The plugin package

### File

| | |
|---|---|
| Format | A zip archive |
| Extension | `.mpplugin`, matching `workspace.mirantepages` |
| Where it comes from | Anywhere the user keeps it. Installing copies it, so later changes to the source do nothing until it is installed again. |
| Id | From the manifest, not the file name |

A zip file is one thing to carry between computers, and the installed copy is one file that only the app writes.

### Manifest

`manifest.json` at the root of the archive, UTF-8 JSON:

```json
{
  "manifestVersion": 1,
  "id": "notes-board",
  "name": "Notes board",
  "version": "1.2.0",
  "minAppVersion": "1.5.0",
  "updateUrl": "https://example.com/notes-board/",
  "entry": "index.html",
  "icon": "icon.svg",
  "hosts": ["api.example.com"],
  "permissions": ["fetch", "secrets"]
}
```

| Field | Required | Rule |
|---|---|---|
| `manifestVersion` | yes | The integer `1`. Any other value: the plugin is refused with "made for a newer Mirante Pages". |
| `id` | yes | Matches `^[a-z0-9][a-z0-9-]{0,63}$`. Never changed once used: items name it. |
| `name` | yes | 1 to 80 characters after trimming. |
| `version` | yes | A [version](#versions): [SemVer 2.0.0](https://semver.org), at most 64 characters. |
| `minAppVersion` | no | The oldest Mirante Pages version the plugin works with, as a [version](#versions). On an older app the plugin is refused with "needs Mirante Pages 1.5.0 or later". `manifestVersion` covers the manifest's format; this covers what the plugin uses, such as an API call added later. |
| `updateUrl` | no | Where to get a new version. An `https` URL of at most 2,048 characters. The app never fetches it; it only opens it in the browser. |
| `entry` | yes | The path of an entry of the archive, ending in `.html`. |
| `icon` | no | The path of an entry ending in `.svg` or `.png`, at most 256 KB. |
| `hosts` | no | At most 32 host names, lower case, matching `^[a-z0-9.-]+$`, with at least one dot. No ports, schemes, paths or wildcards. Defaults to `[]`. |
| `permissions` | no | Values from `fetch`, `secrets`; later `addItems`. Unknown values refuse the plugin. Defaults to `[]`. |

Unknown fields are ignored and kept, so a newer manifest still loads in an older app when its `manifestVersion` is the same. `fetch` without any host is allowed but useless; the install dialog says so.

Installing grants everything the manifest asks for. The install dialog shows the hosts and permissions so the user knows what they install, but offers no choice of a part of them: a plugin is the user's own, and stored grants would bring back state that sync and updates must reconcile.

### Versions

`version` is a SemVer 2.0.0 version: `MAJOR.MINOR.PATCH`, each a number without leading zeros, then an optional pre-release part (`-beta.2`) and optional build metadata (`+abc123`). Any other value refuses the plugin.

Versions are compared by SemVer's precedence: by major, minor and patch as numbers; a version with a pre-release part comes before the same version without one; pre-release parts are compared identifier by identifier, numbers as numbers and others as ASCII text, numbers before text, and a shorter list before a longer one when the rest is equal. Build metadata is ignored, so `1.2.0+a` and `1.2.0+b` are equal.

The comparison is used in three places:

- **`minAppVersion`** against the app's own version, which is SemVer too.

- **The install dialog** names what installing does: **Install**, **Update from 1.2.0 to 1.3.0**, **Reinstall 1.3.0** for an equal version, or **Downgrade from 1.3.0 to 1.2.0**, which asks for confirmation. Reinstalling an equal version is allowed, since a plugin under development is often packed again without a new version.
- **The workspace's plugin list**, whose `version` only rises, and which tells a computer that its installed version is older. See [the workspace's plugin list](#the-workspaces-plugin-list).

### Archive rules

The archive is untrusted input. The whole plugin is refused, with the first rule it breaks as the reason, if:

| Rule | Limit |
|---|---|
| File size | at most 20 MB |
| Entries | at most 2,000, counting folders |
| One entry, unpacked | at most 20 MB |
| All entries, unpacked | at most 100 MB |
| Methods | stored (0) or deflate (8) only; no encryption, no multi-part archives |
| Names | UTF-8, relative, separated by `/`, no `..`, `.` or empty segment, no `\`, no `:`, no control character (U+0000 to U+001F and U+007F), no leading `/`, at most 512 bytes, unique after removing a trailing `/` |
| Links | entries whose external attributes mark a symbolic link are refused |
| Reserved | no entry under `_mirante/` |
| Manifest | `manifest.json` at the root. An archive whose entries are all inside one folder is refused with "the files are inside a folder; zip the folder's contents instead". |
| Unpacked size | each entry's real unpacked size equals the size its header declares; a mismatch refuses the plugin |

Folder entries (names ending in `/`) are allowed and skipped.

## Turning plugins on

Plugins are experimental, and **off by default** on each computer. A device setting turns them on; it is not synced, as installs are not.

- **Settings** has a **Plugins** group, marked "Experimental". It holds "Turn on plugins", off by default, a line that says "Plugins are experimental. They may change, or be removed, in a later version.". The box takes effect on OK, without a restart. File > Plugins… opens the Plugins dialog while plugins are on. (Phase 1 first had **Plugins…** in the group and a box that acted at once; the checks by hand removed both.)
- **While off,** the app reads no plugin, makes no plugin profile, and serves nothing under `mirante-plugin`. The `+` menu has no plugin entries, the Plugins dialog cannot be opened, the workspace's plugin notice is not shown, and the workspace's plugin list is not written. Items of the `plugin` kind stay in the sidebar and their tab groups, with their config unchanged, and their tabs show the placeholder "Plugins are turned off in Settings." with **Settings…**. The `plugin` kind is still registered, so these items load and save as any other.
- **Turning them on** reads the installed plugins and the debugging folders at once, and the placeholders of runnable plugins turn into pages when their tabs are shown. No restart is needed.
- **Turning them off** unloads every plugin page at once and shows the placeholder in its tab. Profiles already made stay until the app quits, unused.

[Decision 0081](../decisions/0081-plugins-are-no-longer-experimental.md) later removed the "Experimental" mark and its line, and kept the setting, off by default.

## Installing

The Plugins dialog lists the plugins of this computer. It is opened from Settings and from a plugin tab's placeholder, while plugins are on.

- **Install Plugin…** asks for a `.mpplugin` file, reads and checks it, and shows the install dialog: the plugin's name, id, version, the action from [versions](#versions), its `updateUrl`, and the hosts and permissions it asks for. A file that breaks a rule shows the reason and cannot be installed. Confirming copies the file's bytes, as read, to `<web data folder>/plugins.d/<id>.mpplugin` through `QSaveFile`.
- **Get New Version** opens the plugin's `updateUrl` in the browser, for a plugin that has one.
- **Uninstall** removes the installed file, after confirmation. A check box, off by default, also forgets the plugin's secrets on this computer. Items that use the plugin keep their config and show "not installed".
- **Forget Secrets** removes the plugin's secrets on this computer for every workspace.

Installed plugins belong to the computer, not to a workspace: items in any workspace can use any installed plugin.

The plugins live in the [web data folder](../web-views.md), so a second instance started with `--web-data` has plugins of its own, as a second computer would. Its folder is `plugins.d`: a workspace's profiles are in a folder named by the workspace's id, and an id never contains a `.`, so the two cannot collide.

## The workspace's plugin list

`workspace.mirantepages` gets a `plugins` array, beside `profiles` and `hostIcons`, listing the plugins the workspace uses:

```json
"plugins": [
  {"id": "notes-board", "name": "Notes board", "version": "1.3.0", "updateUrl": "https://example.com/notes-board/"}
]
```

| Field | Rule |
|---|---|
| `id` | As the manifest's `id`. Unique in the list. |
| `name` | As the manifest's `name`. |
| `version` | The newest version of the plugin that has been used with this workspace on any computer. |
| `updateUrl` | Optional. As the manifest's. |

At most 64 entries. An entry that breaks a rule, or repeats an id, is skipped and kept as it is, as entries of `profiles` are. Unknown fields are kept. The sample workspace has no list.

### Who writes it

The app writes it; the page never does.

- **Added** when an item of a plugin is made in the workspace, from the `+` menu or a new-item dialog, and the list has no entry for that plugin. The entry takes the running plugin's name, version and `updateUrl`.
- **Raised** when a computer runs a newer version than the entry's: when a page of that plugin saves `data`, or when the plugin is installed or updated while the workspace is open and has the entry. `version` takes the running version, and `name` and `updateUrl` take the running manifest's. `version` is never lowered, so a computer with an older version leaves it as it is.
- **Removed** by hand only, with **Remove from Workspace** in the Plugins dialog. When items of the plugin remain, the confirmation says how many. A later new item of that plugin adds the entry again.
- Like host icons, a change is applied to the list as read at that moment, so a change made on another computer is not undone. When the workspace file cannot be changed now, the list is left as it is and the item still works.

### What it is used for

- **The notice when a workspace opens.** When the list names a plugin that is not installed on this computer, or whose installed version is older than the entry's, a bar in the main window says so once per opening: "This workspace uses plugins that are missing or out of date on this computer: Notes board." It has **Plugins…** and a close button. A plugin replaced by a debugging folder counts as installed.
- **The Plugins dialog** has a section "Used by this workspace" with one row per entry: name, id, the workspace's version, the state on this computer (Installed, Not installed, Older), and **Get New Version** when it has an `updateUrl`.
- **The placeholder** of a plugin that is not installed shows the entry's name and **Get New Version**, not only the id.
- **The version bar** on a plugin's tabs, when the installed version is older than the entry's. See [the plugin item kind](#the-plugin-item-kind).

### It is synced, so it is untrusted

The list holds no code, but anyone who can write to the workspace folder can change it.

- Its names are shown as plain text, as all plugin text is.
- An `updateUrl` from the list opens only when it is `https`, and **Get New Version** for an entry shows the address's host before opening it. For an installed plugin, the address in the installed manifest is used instead.
- An entry never installs, runs or grants anything. A planted entry can at worst show a notice for a plugin the user does not have.

## The plugin item kind

One general kind, registered with the others.

Id: `plugin`. Uses no login profile: each plugin has a browser profile of its own.

| Key | Type | Description |
|---|---|---|
| `plugin` | string | The plugin's id. |
| `pluginVersion` | string | Optional. The version of the plugin that last saved `data`. Written by the app, never by the page. It only tells the page, through `app.info.savedByVersion`, which version wrote its data; the version bar uses the [workspace's list](#the-workspaces-plugin-list). |
| `data` | object | Optional. The plugin's own data for this item, written only through the API. At most 256 KB as compact JSON. |

- **New items.** The `+` menu and the new-item choices list one entry per plugin that runs on this computer, by name and icon, after the built-in kinds. Choosing one makes an item `{"plugin": "<id>"}` titled with the plugin's name.
- **Addresses.** The kind accepts no pasted or dropped address.
- **Title.** The plugin's name, with `titleFromPage` set, so `setTitle` from the page updates it until the user renames the item, as a web page's title does.
- **Icon.** The item's own icon if it has one, else the plugin's manifest icon, else the kind's line icon `plugin`.
- **View.** A heavy view: it starts unloaded and has `load()` and `unload()`, so [staged loading](../ui.md#open-tab-groups) and the [memory policy](../web-views.md#memory-policy) treat it as a web page. `data` is a view key: the page writes it, and a change made on another computer reaches the page as an event, without loading it again.
- **Not runnable.** When the plugin does not run on this computer, the tab shows a placeholder with the item's title, the plugin's id, the reason, and **Plugins…**. The item's config is kept unchanged. When the plugin becomes runnable, the placeholder turns into the page.

  | Reason | Placeholder text |
  |---|---|
  | Turned off | "Plugins are turned off in Settings.", with **Settings…** instead of **Plugins…**. It comes before every other reason. |
  | Not installed | "Notes board is not installed on this computer.", with the name from the [workspace's list](#the-workspaces-plugin-list), else the id, and **Get New Version** when the entry has an `updateUrl` |
  | Refused | The rule the installed file or debugging folder breaks, as after an app update that changes a rule |
  | Duplicate | "Two debugging folders have this plugin's id." |
  | Inside a workspace | "This plugin's debugging folder is inside a workspace folder." |

- **The version bar.** When the workspace's list has a newer version of the plugin than the one that runs on this computer, the tab shows a bar above the page: "This workspace uses version 1.3.0. This computer has 1.2.0." It has **Get New Version** when the plugin has an `updateUrl`, and a close button that hides it until the tab loads again. The page still runs: reading data that a newer version wrote is the plugin's job, and `app.info.savedByVersion` tells it which version wrote this item's data.
- Two items of the same plugin are two pages with their own `data`. They share the plugin's browser profile and secrets.

## Loading and serving

- The app reads every `plugins.d/*.mpplugin` file at startup, and a file again when it installs it. Each file is read **once** into memory, checked against the archive rules, and kept as an immutable snapshot. Every request is served from a snapshot; files are never read again for a request and never unpacked to disk.
- Only the app writes `plugins.d`, so it is not watched. A file there whose name is not its manifest's id followed by `.mpplugin` was not written by the app and is refused.
- When a plugin is installed again or uninstalled, the pages of that plugin unload, and a tab that is shown loads again from the new snapshot, or shows its placeholder.
- The scheme `mirante-plugin` serves `mirante-plugin://<id>/<path>` from that plugin's snapshot only. Its host is the plugin id.
- A URL's path is only a key into the snapshot's map of files; it never becomes a path on disk. Debugging folders are read into a snapshot too. So a path such as `%2f..%2fsecret`, which escaped VS Code's root check for webviews ([CVE-2022-41042](https://blog.trailofbits.com/2023/02/23/escaping-well-configured-vscode-extensions-for-profit/)), can only miss.
- `/_mirante/` is reserved for the app's own files: the bridge's scripts.

## The sandbox

A plugin page runs in Chromium's renderer sandbox, as any web page does: it cannot read files or start programs. The app adds these limits. They hold even though the user trusts their own plugins: they bound what a bug, or a crafted answer from an API, can do, and they give the app one place where every request is checked.

| Limit | How |
|---|---|
| A browser profile per plugin | An off-the-record `QWebEngineProfile` per plugin id, made on first use. No cookies, cache or storage are shared with the login profiles or other plugins. Storage does not outlive the app: lasting data goes in `data` or secrets. |
| No network | A request interceptor on that profile blocks every request whose scheme is not `mirante-plugin` or whose host is not the plugin's id. WebSocket connections reach the interceptor too (`ResourceTypeWebSocket`, Qt 6.4). Images, scripts, styles and fonts must be in the archive. |
| No service workers | The scheme is registered without `ServiceWorkersAllowed`, so a page cannot install one. |
| No downloads | Plugin profiles have no handler for `downloadRequested`, and a download that is not accepted is cancelled. |
| WebRTC limited, not removed | WebRTC's peer connections reach the network around the interceptor and the content security policy, and Qt has no setting to turn WebRTC off. Plugin pages set `WebRTCPublicInterfacesOnly`, and a script injected at document creation, in every frame, removes `RTCPeerConnection` and its prefixed forms before the page's own scripts run. That script is best effort: a page can get the original back from a new frame's `contentWindow`, a [known bypass](https://issues.adblockplus.org/ticket/5207.html) of this technique. See [what the sandbox does not stop](#what-the-sandbox-does-not-stop). |
| No navigation | The page cannot leave its plugin: navigations to other addresses are refused, and requests for new windows are refused. Links go through `openInBrowser` or `openHere`. The settings `JavascriptCanOpenWindows` and `NavigateOnDropEnabled` are off, and `DnsPrefetchEnabled` stays off, its default. |
| No device permissions | Every permission request (camera, microphone, location, notifications, clipboard reading, screen sharing and the like) is denied without asking. |
| A content security policy | Every reply, scripts included, since a worker takes its policy from its own script's reply, carries `Content-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'; webrtc 'block'`. `script-src 'self'` allows no inline script, no `eval` and no WebAssembly, so text from `data` or from an API answer cannot become code even when a plugin inserts it wrongly. `webrtc 'block'` is not enforced by the Chromium in Qt 6.10 and costs nothing until it is. The interceptor is the real boundary; the policy is a second layer. |
| Limits on the bridge | On `data`, secrets, `fetch`, and the rate of calls. |

Qt WebEngine runs several Chromium versions behind Chrome, so it misses some security fixes. That is already true of every page the app shows. A plugin page cannot reach the network on its own, so a page that tries to use such a flaw would have to arrive in an installed plugin.

### What the sandbox does not stop

The sandbox bounds what a bug or a crafted answer can make a plugin do. It is not a boundary against a plugin written to do harm:

- A plugin that means to can reach the network through WebRTC, by the bypass above.
- `<link rel="preconnect">` and `<link rel="dns-prefetch">` are outside the content security policy, and a DNS lookup can carry a few bytes to a name server. A test checks whether they reach the interceptor; if they do not, this stays open.

That is why installing is the trust decision: the sandbox protects the user from their plugin's mistakes, and only installing protects them from a plugin they should not run.

## The API

The page includes `<script src="/_mirante/api.js"></script>`. The script connects to the app through `QWebChannel` and defines `mirante`. Every call returns a promise. A refused or failed call rejects with an `Error` whose `code` is one of the [error codes](#error-codes).

```js
const app = await mirante.connect();
const data = await app.data.get();
await app.data.set({ ...data, filter: "open" });
app.data.onChanged((data) => render(data));   // changed on another computer, or by another tab
await app.setTitle("Open items (4)");
```

| Call | Permission | Phase | Does |
|---|---|---|---|
| `mirante.connect()` | always | 1 | Resolves to the `app` object once the bridge is ready. |
| `app.info` | always | 1 | `{pluginId, pluginVersion, savedByVersion, itemId, appVersion, apiVersion: 1}`. `savedByVersion` is the item's `pluginVersion`, or `null`. A plain object, not a call. |
| `app.data.get()` | always | 1 | The item's `data`, `{}` when missing. |
| `app.data.set(object)` | always | 1 | Replaces `data`, and sets the item's `pluginVersion` to the running version. Saved like any item change, with the usual 500 ms delay. Over 256 KB: `tooLarge`. |
| `app.data.onChanged(fn)` | always | 1 | `fn(data)` when `data` changes from outside this page. Not called for the page's own `set`. |
| `app.setTitle(text)` | always | 1 | Sets the item's title while `titleFromPage` is set, at most 200 characters. |
| `app.openInBrowser(url)` | always | 1 | `http` or `https` only, else `badRequest`. As [Open in Browser](../web-views.md#opening-pages-in-the-browser). |
| `app.openHere(url)` | always | 1 | `http` or `https` only. A temporary tab opened from this tab, in the tab group's login profile. |
| `app.fetch(url, options)` | `fetch` | 2 | An HTTPS request to a host the manifest lists. See [fetch](#fetch). |
| `app.secrets.get(name)`, `.set(name, value)`, `.remove(name)` | `secrets` | 2 | Values kept on this computer for this plugin. See [secrets](#secrets). |
| `app.addItems(target, items)` | `addItems` | 3 | Adds web page items to the Inbox, with the checks of the extension's [`addItems`](../browser-extension.md#protocol). |

A call to an API of a later phase than the app implements rejects with `unknownMethod`.

**`data` is untrusted input.** It is synced, so anyone who can write to the workspace folder can change it, and the page then reads it with the plugin's `fetch` and secrets at hand. A plugin must never insert values from `data` into the page as HTML or run them as code, and must check their shape before using them.

### fetch

```js
const res = await app.fetch("https://api.example.com/v1/items?limit=20", {
  method: "GET",
  headers: { Authorization: `Bearer ${token}` },
  body: undefined,             // a string, or an ArrayBuffer
  responseType: "json",        // "json", "text" or "arrayBuffer"; default "text"
  timeoutMs: 30000,            // at most 30000
});
// res: { status: 200, headers: { "content-type": "…" }, body: … }
```

- Made by the app with `QNetworkAccessManager`, not by the page, so CORS does not apply and the app sees every request.
- `https` only, to a host in the manifest's `hosts`, exact match, default port only. Redirects are followed only within those hosts; a redirect elsewhere rejects with `hostNotAllowed`.
- Methods: `GET`, `HEAD`, `POST`, `PUT`, `PATCH`, `DELETE`.
- No cookie jar and no cache. The headers `Cookie`, `Host`, `Origin`, `Referer`, `Content-Length`, `Connection`, `Transfer-Encoding`, `Proxy-*` and `Sec-*` cannot be set: `badRequest`. The request gets the app's user agent.
- At most 4 requests at a time per plugin; more wait in order. A body sent may be at most 10 MB; an answer larger than 10 MB rejects with `tooLarge`.
- An HTTP error status is not a rejection: it resolves with that `status`. Network errors reject with `network`, timeouts with `timeout`.

### secrets

- For tokens and keys that a plugin needs on this computer. Never written in the workspace, never synced.
- Kept per workspace and plugin id, so two workspaces can use two accounts of one service. Names match `^[A-Za-z0-9_.-]{1,64}$`; values are strings of at most 16 KB; at most 32 secrets per plugin and workspace.
- Storage: the system's key store, through the QtKeychain library: macOS Keychain, Windows Credential Manager, Secret Service on Linux. When the key store is not available, as on a Linux desktop without Secret Service, the calls reject with `unavailable`; secrets are never written in plain text.
- Uninstalling keeps them unless the user asks otherwise, so installing again finds them.

### Error codes

| Code | When |
|---|---|
| `badRequest` | A missing or wrongly typed argument, a bad URL or scheme, a forbidden header |
| `unknownMethod` | A call this app does not implement |
| `notPermitted` | The manifest does not ask for the call's permission |
| `hostNotAllowed` | `fetch` to a host the manifest does not list, or a redirect to one |
| `tooLarge` | `data`, a secret, a request body or an answer over its limit |
| `rateLimited` | More than 50 calls per second from one page |
| `network`, `timeout` | `fetch` failed, or took longer than its timeout |
| `unavailable` | The service cannot be used here now, such as secrets without a key store, or `openHere` in a view without a tab group |

## Trust

### Threat

Anyone who can write to the workspace folder can change what sync delivers to every computer: a person with access to the sync account, malware on one of the user's computers, or a person the folder is shared with. If plugins lived in the workspace, such a person could add or replace one, and its code would run on every computer with the secrets kept there.

### What the design does

- **Installing is the trust decision.** Code runs only from a file the user installed on that computer, or from a debugging folder the user added there.
- **Sync carries no code.** It carries only the workspace's plugin list and items' config: plugin ids, names, versions, update addresses and `data`. An id runs nothing on a computer that has not installed that plugin.
- **`data` is the one way in.** A crafted `data` reaches a trusted plugin as input. The API section tells plugin authors to treat it so.
- **Debugging folders must be outside every workspace folder.** See [debugging folders](#debugging-folders).
- **Text from a plugin or from `data` stays text.** A plugin's name, version and reasons, and item titles set by `setTitle`, are shown in the app's interface with `Qt::PlainText`, never as rich text, which `QLabel` would otherwise guess. A service name shown as HTML is how Rambox's recipes reached code execution (CVE-2019-17625).
- **A folder the app cannot know about.** A debugging folder, or a file installed from a folder, inside some other synced folder that is not a workspace, such as a folder of a sync service, cannot be detected. Installing copies the file, so only debugging folders are affected. The plugin authors' guide says so.

### What it costs

Each new version of a plugin is installed by hand on each computer. For plugins the user writes, that is a copy and an install, or a `git pull` and an install. The [workspace's plugin list](#the-workspaces-plugin-list) tells a computer that it lacks a plugin, or is behind, as soon as the workspace opens.

## Sync

- **A plugin missing on a computer.** The workspace's notice names it when the workspace opens. Its items show "not installed" and keep their config, and turn into pages once the plugin is installed.
- **Two versions on two computers.** The workspace's list keeps the newer, so the computer with the older one sees the notice and the version bar. Each item's `data` is written by whichever version a computer runs, and `pluginVersion` records which. A plugin that changes the shape of its `data` keeps a version number inside it, reads older shapes, and can use `app.info.savedByVersion` to avoid overwriting data that a newer version wrote.
- **Conflict copies.** A sync tool's conflict copy of the task file is handled as for any item. No plugin files are in the workspace, so sync cannot make duplicate plugins.

## Debugging folders

- A device setting lists local folders, each with a `manifest.json` at its top, as Chrome's "Load unpacked" does. They are for developing a plugin, not for using one.
- Such a plugin is read from its folder, with the same rules and limits as an archive, at each page load and when Reload is chosen. Names starting with `.` are skipped, and symbolic links are refused.
- **Outside every workspace.** A folder inside a workspace folder would let sync change code that runs. The app compares canonical paths (`QFileInfo::canonicalFilePath()`, which resolves symbolic links and `..`) of the folder against the open workspace and every workspace in the recent list. It checks when the folder is added, when a workspace opens, and before each page load. A folder that fails the check does not run and shows "inside a workspace folder".
- When a debugging folder and an installed plugin have the same id, the debugging folder is used on that computer, and the Plugins dialog marks it **Debugging**. Two debugging folders with one id are a duplicate, and neither runs.
- **Developer tools.** The tab menu offers Inspect for plugins from debugging folders only, opening `QWebEngineView` developer tools in a window, and their console messages go to the app's log.
- **Packing.** **Pack…** in the Plugins dialog writes a debugging folder, by the archive rules, into a `.mpplugin` file the user chooses, replacing it after confirmation. Entries are written sorted by name, deflated, with a fixed timestamp, so packing the same files twice gives the same bytes. Hidden files and folders are left out.

## An example

A plugin that lists the messages a user marked "for later" in a chat service, such as Slack. Its manifest names the service's API host and asks for `fetch` and `secrets`. The user installs it on each computer. On first use there, the page asks for the user's access token and keeps it with `secrets.set`. It lists the marked messages, opens one with `openInBrowser` so the chat's desktop app takes it, and keeps its filter in `data`. The app knows nothing about the service: the host, the token handling and the code are all in the plugin.

## Lessons from other systems

| System | What happened | What this design does |
|---|---|---|
| Obsidian | Plugins run unsandboxed and can sync with a vault. [Elastic Security Labs](https://www.elastic.co/security-labs/phantom-in-the-vault) describes attackers sharing a vault whose synced configuration made a legitimate plugin, Shell Commands, run their commands when the victim opened it. | Code never arrives by sync, and `data` is untrusted input. Obsidian's manifest also has `minAppVersion`, which this manifest copies. |
| VS Code webviews | A path decoded after the browser had normalized it let `%2f..` escape the allowed folder ([CVE-2022-41042](https://blog.trailofbits.com/2023/02/23/escaping-well-configured-vscode-extensions-for-profit/)). | Paths are keys into a snapshot in memory, never paths on disk. |
| VS Code secrets | On Linux, the key store is often not found, and the fallback keeps secrets in a weakly protected file. | Secrets reject with `unavailable` instead; QtKeychain's insecure fallback stays off. |
| Figma | Plugin code [reaches the outside only through an allow-listed API](https://www.figma.com/blog/how-we-built-the-figma-plugin-system/); its first sandbox, a JavaScript shim, had a flaw, and Figma moved to a separate interpreter. | One bridge method checked in one place, and a sandbox that is Chromium's own renderer process rather than a shim. |
| Electron | Its [security checklist](https://www.electronjs.org/docs/latest/tutorial/security) asks for a custom protocol instead of `file:`, refused navigation and new windows, a check of which frame sent each message, and URLs parsed rather than compared as text. | All four. Qt's web channel already takes messages only from the main frame. `acceptNavigationRequest` compares `QUrl`'s scheme and host, never a text prefix. |
| Ferdium, Franz, Rambox | Their site-specific "recipes" are scripts injected into the service's page, updated by a version in their package file. Recipes that needed a newer app broke on older ones. | Plugins are pages of their own, not scripts in a site's page; `minAppVersion` refuses a plugin the app is too old for. |
| Chrome extensions | An update that asks for more permissions is turned off until the user accepts. | The install dialog marks the hosts and permissions an update adds, before the user installs it. |

## Alternatives

| Alternative | Why not, for now |
|---|---|
| **Plugins in the workspace, approved on each computer by a hash of their content** | Plugins would reach every computer by sync, but a file arriving by sync could carry any code, so each computer would need an approval per version, a content hash, states for new, changed and duplicate plugins, and an approval dialog showing what changed. For plugins one person writes, installing on each computer gives the same safety with far less code. This was this document's first version. |
| **Signed plugins in the workspace** | One trust step per computer for a key instead of one per version. It still needs plugins in the workspace and their states, plus a key to keep off the synced folder and a way to recover from losing it. |
| **Installed plugins as folders** instead of zip files | The source folder could change behind the app's back, and a folder is not one thing to carry between computers. Folders stay for debugging. |
| **An automatic check for new versions** | The app would fetch `updateUrl` on a schedule, need a format for the latest version, and decide whether to download it, which brings back code arriving without the user's action. The user writes the plugins and knows when there is a new version; the workspace's plugin list covers the rest. |
| **Learning which plugins a workspace uses from its items** | Needs no new field, but a computer learns of a plugin only when it opens a tab of it, and has no name or update address for a plugin it lacks. |
| **Choosing a part of the hosts and permissions at install** | The app would store grants per plugin and reconcile them on each update. The user installs their own plugins. |
| **Plugins as local programs**, started by the app, serving a page on `localhost` | Any language and full access, but the app would manage processes, each computer needs the runtime, and a program on the computer cannot be sandboxed by the app. A user can already run such a program and add its address as a web page item. |
| **Scripts inside the app** with `QJSEngine` | No separate page, but an API for everything the page would draw, and no HTML or CSS. A plugin that is a page fits the tabs as they are. |
| **Network access from the page**, limited by the content security policy | Fewer API calls, but CORS blocks many APIs, and the app would not see what the page sends. |
| **Secrets in device settings, in plain text** | No new dependency, but tokens on disk in a settings file that backups and other programs read. |

## Phases

1. **Pages.** The setting that turns plugins on, off by default; the package and its rules, versions, installing and uninstalling, debugging folders, Inspect and Pack, the workspace's plugin list and its notice, the `plugin` kind and its view with the version bar, serving, the sandbox, and the calls `info`, `data`, `setTitle`, `openInBrowser` and `openHere`. A plugin can show and keep its own data, but reach nothing outside.
2. **Network.** `fetch` and `secrets`, with QtKeychain.
3. **Later, if a plugin needs it.** `addItems`; a badge on the tab and sidebar row; plugins that run with no tab open; opening a `.mpplugin` file from the system to install it.

# Part 2: Implementation

The phase 1 code plan, [m7-plugins.md](../plans/m7-plugins.md), and the phase 2 code plan, [m8-plugins-network.md](../plans/m8-plugins-network.md), refine this part after reading the code it touches; where they differ, the plans win, and they list the differences.

This part follows the repository's rules in [CLAUDE.md](../../CLAUDE.md): one branch and worktree per piece of work, decision records before the code, docs updated in the same commit as behaviour, a changelog fragment, `task test` passing on the three systems, and platform code only in `src/platform/`. None of the code below differs per system except where noted.

## Source layout

```
third_party/miniz/            vendored miniz (MIT): miniz.c, miniz.h, LICENSE, VERSION
src/plugins/                  new library mp_plugins: Qt Core and miniz only
  PluginVersion.h/.cpp        parse and compare SemVer 2.0.0 versions
  PluginManifest.h/.cpp       parse and check manifest.json
  PluginArchive.h/.cpp        read a zip from memory by the archive rules
  PluginFolder.h/.cpp         read a debugging folder into the same snapshot type
  PluginPacker.h/.cpp         write a folder into a .mpplugin by the packing rules
  PluginSnapshot.h            the immutable result: manifest and files
  PluginLibrary.h/.cpp        installed plugins and debugging folders, their states, install and uninstall
src/web/
  PluginScheme.h/.cpp         scheme registration and the scheme handler
  PluginProfiles.h/.cpp       one off-the-record profile per plugin, with its interceptor
  PluginPage.h/.cpp           the page: navigation, windows, permissions, WebRTC
  PluginNetwork.h/.cpp        phase 2: fetch
  PluginSecrets.h/.cpp        phase 2: secrets over QtKeychain
src/kinds/plugin/
  PluginKind.h/.cpp           the item kind
  PluginView.h/.cpp           the tab's view: the page or a placeholder, and the version bar
  PluginBridge.h/.cpp         the QObject published on the web channel
resources/plugin-api/
  api.js                      the page's API, compiled into the app as :/plugin-api/api.js
src/ui/
  PluginsDialog.h/.cpp        the list of plugins: install, uninstall, secrets, debugging folders, Pack
  PluginInstallDialog.h/.cpp  install, update, reinstall or downgrade one plugin
tests/plugins/                tests of mp_plugins
tests/data/plugins/           plugin folders and archives used by the tests
```

## Build changes

- **miniz.** Vendor the latest release's amalgamated `miniz.c` and `miniz.h` in `third_party/miniz/`, with its `LICENSE` and a `VERSION` file naming the release. Add `third_party/miniz/CMakeLists.txt` with a static C library `mp_miniz`, compiled with warnings off for that target only. Define `MINIZ_NO_STDIO` (archives are read from and written to memory); do not define `MINIZ_NO_TIME`, `MINIZ_NO_ARCHIVE_APIS` or `MINIZ_NO_ARCHIVE_WRITING_APIS` (Pack writes archives with a fixed time). Add the folder from the top `CMakeLists.txt` before `src/`. List it in `docs/architecture.md` with the code copied from elsewhere.
- **mp_plugins.** `mp_add_library(mp_plugins LIBS mp_core mp_miniz Qt6::Core)` in `src/plugins/CMakeLists.txt`, added from `src/CMakeLists.txt` after `core`. `mp_web`, `mp_kinds` and `mp_ui` link it.
- **Qt WebChannel.** `Qt6::WebChannel`, linked to `mp_kinds`, following [decision 0024](../decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md): add `WebChannel` to the Qt modules that `scripts/setup.sh` and `scripts/setup.ps1` install and that the deploy step copies, and check that the packages carry it.
- **Resources.** `qt_add_resources(mp_kinds plugin_api PREFIX /plugin-api BASE resources/plugin-api FILES resources/plugin-api/api.js)`. The line icon `plugin.svg` is added to `resources/icons/` with the icon tool, as the other line icons.
- **Phase 2: QtKeychain.** Added with `FetchContent` at a pinned tag, built static, with `BUILD_WITH_QT6=ON`, linked to `mp_web`. On Linux it needs `libsecret-1-dev` at build time; add it to the CI image and to the `.deb`'s dependencies (`libsecret-1-0`).
- **Tests.** `mp_add_tests(plugins LIBS mp_plugins)` in `tests/CMakeLists.txt`.

## mp_plugins

All classes are in `namespace mirantepages`. Error texts that the user sees go through `QCoreApplication::translate("Plugins", …)`, as this library has no QObject of its own for `tr()`.

### PluginVersion

```cpp
// A SemVer 2.0.0 version. See docs/research/plugin-system.md#versions.
class PluginVersion {
public:
    static std::optional<PluginVersion> parse(const QString &text);   // nullopt when not SemVer
    QString toString() const;                                         // as written, build metadata included
    // SemVer precedence; build metadata ignored.
    friend std::strong_ordering operator<=>(const PluginVersion &a, const PluginVersion &b);
    friend bool operator==(const PluginVersion &a, const PluginVersion &b);
private:
    quint64 m_major = 0, m_minor = 0, m_patch = 0;
    QStringList m_preRelease;   // identifiers, empty for a release
    QString m_text;
};
```

Parsing follows the grammar of SemVer 2.0.0: numeric parts without leading zeros and within `quint64`, pre-release identifiers of `[0-9A-Za-z-]` that are not empty and, when numeric, have no leading zero, build identifiers of `[0-9A-Za-z-]` that are not empty. The whole text is at most 64 characters. Written by hand, about 60 lines; no library.

### PluginManifest

```cpp
struct PluginManifest {
    int manifestVersion = 0;
    QString id, name, entry, icon;            // icon may be empty
    PluginVersion version;
    std::optional<PluginVersion> minAppVersion;
    QUrl updateUrl;                           // may be empty
    QStringList hosts, permissions;           // as written, checked
    QJsonObject raw;                          // the whole object, unknown fields included
};

struct ManifestResult {
    std::optional<PluginManifest> manifest;
    QString error;                            // for people, when manifest is empty
};

// Checks every rule of "Manifest" in docs/research/plugin-system.md.
// files: the names of the snapshot's file entries, to check entry and icon.
ManifestResult parseManifest(const QByteArray &json, const QSet<QString> &files);
```

### PluginSnapshot

```cpp
// One read of one plugin, never changed after it is made. Shared by
// std::shared_ptr<const PluginSnapshot> between the library, the scheme
// handler and the pages that loaded it.
struct PluginSnapshot {
    enum class Source { Installed, Debugging };
    Source source = Source::Installed;
    QString path;                          // the installed file or the debugging folder
    QByteArray bytes;                      // the archive as read; empty for a folder. install() writes it.
    QString error;                         // empty when read and checked without error
    PluginManifest manifest;               // valid only when error is empty
    std::map<QString, QByteArray> files;   // unpacked content by entry name, folders excluded
    QImage icon;                           // decoded manifest icon, or null
};
```

### PluginArchive and PluginFolder

```cpp
namespace plugins {
// Reads an archive already in memory. Never touches the disk.
std::shared_ptr<const PluginSnapshot> readArchive(const QByteArray &bytes, const QString &path);
// Reads a debugging folder with the same rules and limits, skipping names
// that start with "." and refusing symbolic links.
std::shared_ptr<const PluginSnapshot> readFolder(const QString &dir);
}
```

`readArchive` with miniz:

1. `mz_zip_reader_init_mem` on the bytes; refuse if it fails.
2. For each index up to `mz_zip_reader_get_num_files`: `mz_zip_reader_file_stat`; check the name rules, the method (`m_method` 0 or 8), `m_is_encrypted`, the link bit (`(m_external_attr >> 16) & 0170000) == 0120000` when made on Unix), the declared sizes against the limits, and keep a running total.
3. Only after every entry passed, extract each file with `mz_zip_reader_extract_to_heap`, check the size it gives equals the declared one, and store it.
4. Find `manifest.json`, or report the "inside a folder" error when every entry shares one first segment and `<segment>/manifest.json` exists. Parse it, and decode the icon.

The file itself is read by the caller: `PluginLibrary` checks its size with `QFileInfo` first, refuses it over 20 MB without reading, then reads it with one `QFile::readAll()`.

### PluginPacker

```cpp
namespace plugins {
// Checks the folder with readFolder(), then writes the archive to target
// through QSaveFile: entries sorted by name, deflated at level 6, with the
// DOS time 1980-01-01 00:00. Returns an error for people, empty on success.
QString pack(const QString &dir, const QString &target);
}
```

With `mz_zip_writer_init_heap`, `mz_zip_writer_add_mem_ex_v2` (passing a fixed `last_modified`), `mz_zip_writer_finalize_heap_archive`. A test checks that packing twice gives the same bytes and that `readArchive` of the result has the folder's files.

### Device settings

New methods of `DeviceSettings`, so the ini-file constructor of tests keeps working and `tst_device_settings` covers them:

```
plugins/enabled                                             bool, false when missing
plugins/debugFolders                                        JSON array of absolute folder paths
plugins/secretNames/<workspace id>/<plugin id>              JSON array of secret names, phase 2
```

- `pluginsEnabled()`, `setPluginsEnabled()`.
- `debugPluginFolders()`, `setDebugPluginFolders()`.
- Phase 2: `pluginSecretNames(workspaceId, pluginId)`, `setPluginSecretNames(…)`, and `pluginSecretWorkspaces(pluginId)` for Forget Secrets across workspaces. A workspace id that is not a plain name is hashed into the key, as `ProfileManager` does for folders.

Installed plugins need no setting: they are the files in `plugins.d`.

### The workspace file

`WorkspaceInfo` in `src/core/Entities.h` gains the list, kept the way `profiles` is:

```cpp
struct WorkspacePlugin {
    QString id, name, version, updateUrl;   // version as stored; compared in mp_plugins
};

// in WorkspaceInfo:
std::vector<WorkspacePlugin> plugins;   // stored order; bad or duplicate entries skipped
QJsonArray otherPlugins;                // the skipped entries, written after the usable ones, unchanged
```

`fromJson` checks each entry's `id`, `name` and `version` as strings of the manifest's rules (the version only as text here: `mp_core` does not link `mp_plugins`), keeps unknown fields of an entry, and writes `plugins` only when not empty. `mp_core` knows nothing else of plugins.

### PluginLibrary

```cpp
enum class PluginState { Runs, Refused, Duplicate, InsideWorkspace };

struct PluginEntry {
    QString id;                                              // the manifest's, or the file or folder name when refused
    PluginState state;
    std::shared_ptr<const PluginSnapshot> snapshot;          // the one that runs or would run
    std::shared_ptr<const PluginSnapshot> installed;         // the installed one, also when a debugging folder replaces it
    QList<std::shared_ptr<const PluginSnapshot>> duplicates; // for Duplicate: every debugging folder of the id
};

struct InstallCheck {
    std::shared_ptr<const PluginSnapshot> snapshot;   // the file as read
    QString error;                                    // for people; empty when it can be installed
    enum class Action { Install, Update, Reinstall, Downgrade } action;
    std::optional<PluginVersion> installedVersion;
};

class PluginLibrary : public QObject {
    Q_OBJECT
public:
    // folder: <web data folder>/plugins.d, made when the first plugin is installed.
    PluginLibrary(QString folder, DeviceSettings &settings, QObject *parent = nullptr);
    // Off: drops every snapshot, so nothing runs, find() gives nothing and
    // workspaceUses() is empty; emits changed(). On: reads plugins.d and the
    // debugging folders. main.cpp calls it with the
    // setting at start, and Settings when the user changes it.
    void setEnabled(bool on);
    bool isEnabled() const;

    std::vector<PluginEntry> all() const;          // sorted by name
    std::optional<PluginEntry> find(const QString &id) const;
    // The snapshot to serve for a new page load of id, or null when it
    // does not run. Debugging folders are read again, and checked against
    // the known workspaces, here.
    std::shared_ptr<const PluginSnapshot> snapshotForLoad(const QString &id);

    InstallCheck check(const QString &file) const;  // reads and checks a file to install
    QString install(const InstallCheck &checked);   // writes checked.snapshot->bytes; error for people, empty on success
    QString uninstall(const QString &id);

    void setDebugFolders(const QStringList &dirs);
    // The open workspace and the recent ones, canonical. MainWindow sets it
    // when a workspace opens and when the recent list changes.
    void setKnownWorkspaces(const QStringList &dirs);

    // The open workspace's plugin list. MainWindow sets it when a workspace
    // opens and whenever the workspace file changes.
    void setWorkspacePlugins(const std::vector<WorkspacePlugin> &plugins);
    enum class UseState { Installed, NotInstalled, Older };
    struct WorkspaceUse { WorkspacePlugin entry; UseState state; };
    std::vector<WorkspaceUse> workspaceUses() const;   // in the list's order
    // The workspace's version of id when newer than the one that runs here.
    std::optional<PluginVersion> newerInWorkspace(const QString &id) const;
    // Called by PluginBridge after a page of id saved data.
    void noteUsed(const QString &id);

signals:
    // Any plugin's state or snapshot, or the workspace's list, changed.
    // Views check whether their plugin is affected.
    void changed();
    // A version of id ran with the open workspace, after a data save or an
    // install. MainWindow raises the list's entry if that version is newer.
    void used(const QString &id, const std::shared_ptr<const PluginSnapshot> &running);
};
```

- **Reading.** `setEnabled(true)` reads every `.mpplugin` file in `plugins.d` on the thread pool with `QtConcurrent::run`, and applies the results on the main thread, so large archives do not stall the start. Views of plugins not read yet show "loading" until `changed()`.
- **Installing.** `install()` writes the bytes that `check()` read through `QSaveFile` to `plugins.d/<id>.mpplugin`, replaces the entry's installed snapshot with the one checked, and emits `changed()`. A debugging folder of the same id still wins.
- **States.** Computed in `refresh()` from the installed snapshots, the debugging folders and the known workspaces. A debugging folder replaces an installed plugin of its id. Two debugging folders with one id are `Duplicate`. A debugging folder whose canonical path is a known workspace's canonical path, or inside one, is `InsideWorkspace`. "Not installed" is not a state: `find()` gives nothing.
- **The workspace's list.** `workspaceUses()` compares each valid entry's version, parsed with `PluginVersion`, with the version that runs here; an entry whose version does not parse counts as Installed when the plugin is installed. `install()` emits `used()` for the installed plugin, so an open workspace that lists it is raised.
- **The sample workspace and read-only workspaces** can show plugin items like any workspace: plugins belong to the computer. Their list is not written.

## mp_web

### PluginScheme

```cpp
namespace plugins {
inline constexpr char kScheme[] = "mirante-plugin";
// Registers the scheme. main() calls it before making QApplication, as
// QWebEngineUrlScheme requires.
void registerScheme();
}

class PluginSchemeHandler : public QWebEngineUrlSchemeHandler {
public:
    // Serves one plugin: its profile installs one handler.
    PluginSchemeHandler(QString pluginId, std::function<std::shared_ptr<const PluginSnapshot>()> snapshot,
                        QObject *parent = nullptr);
    void requestStarted(QWebEngineUrlRequestJob *job) override;
};
```

- Registration:

  ```cpp
  QWebEngineUrlScheme scheme("mirante-plugin");
  scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
  scheme.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::FetchApiAllowed);
  QWebEngineUrlScheme::registerScheme(scheme);
  ```

  `SecureScheme` makes the page a secure context, and `FetchApiAllowed` (Qt 6.6) lets it `fetch()` its own files, such as `./strings.json`. Not `LocalScheme`, `LocalAccessAllowed`, `ServiceWorkersAllowed`, `ContentSecurityPolicyIgnored` or `CorsEnabled`. Whether module scripts (`<script type="module">`, as Vite builds them) load without `CorsEnabled` is not known yet; a test decides, and if they need it, the flag is added, since the interceptor still keeps every request inside the plugin. Add the call to `main.cpp` before `QApplication app(...)`, and to the `main()` of every test executable that makes plugin pages, through a helper in `tests/support/`.
- `requestStarted`: fail the job with `QWebEngineUrlRequestJob::UrlInvalid` unless the URL's host equals the plugin id and the method is `GET`. Paths are percent-decoded, a leading `/` dropped, and `""` maps to the manifest's `entry`. `_mirante/api.js` and `_mirante/qwebchannel.js` come from `:/plugin-api/api.js` and Qt's `:/qtwebchannel/qwebchannel.js`. Anything else comes from the plugin's current snapshot, else `UrlNotFound`.
- The reply: a `QBuffer` owned by the job, the MIME type from the extension (`html`, `js`, `mjs`, `css`, `json`, `svg`, `png`, `jpg`, `jpeg`, `gif`, `webp`, `ico`, `woff`, `woff2`, `ttf`, `txt`; else `application/octet-stream`), and the content security policy of [the sandbox](#the-sandbox) on every reply, through `QWebEngineUrlRequestJob::setAdditionalResponseHeaders()` (Qt 6.6). WebAssembly is not served as such: the policy does not allow it.

### PluginProfiles

```cpp
class PluginProfiles : public QObject {
public:
    PluginProfiles(PluginLibrary &library, QObject *parent = nullptr);
    // The profile of a plugin, made on first use: off-the-record, with the
    // plugin's scheme handler and request interceptor installed.
    QWebEngineProfile *profile(const QString &pluginId);
};
```

- `new QWebEngineProfile(this)` makes an off-the-record profile. Set its HTTP cache to `NoCache`, its persistent cookies policy to `NoPersistentCookies`, and its user agent to the app's.
- `installUrlSchemeHandler("mirante-plugin", handler)`. The handler serves from the snapshot the library last gave out for the plugin through `snapshotForLoad()`. `PluginView` unloads every page of a plugin whose snapshot changed, so no page shows an older snapshot.
- `setUrlRequestInterceptor(interceptor)`. The interceptor calls `info.block(true)` for every request whose `requestUrl()` scheme is not `mirante-plugin` or whose host is not the plugin id. `data:` and `blob:` URLs do not reach interceptors; the content security policy limits them.
- Profiles live as long as the app: plugins belong to the computer, not to a workspace.

### PluginPage

```cpp
class PluginPage : public QWebEnginePage {
public:
    PluginPage(QWebEngineProfile *profile, QString pluginId, QObject *parent = nullptr);
protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType type, bool isMainFrame) override;
    QWebEnginePage *createWindow(WebWindowType type) override;   // returns nullptr
};
```

- `acceptNavigationRequest` returns true only when the `QUrl`'s scheme is `mirante-plugin` and its host is the plugin id, compared as parts, never as a text prefix. A refused `http` or `https` link clicked by the user (`NavigationTypeLinkClicked`) is not opened: plugins use the API, so links behave the same way everywhere.
- Permissions: connect `permissionRequested(QWebEnginePermission)` (Qt 6.8, replacing `featurePermissionRequested`) and call `deny()` on each.
- Settings: `JavascriptCanOpenWindows` and `NavigateOnDropEnabled` off, `WebRTCPublicInterfacesOnly` on, `DnsPrefetchEnabled` left off.
- Also deny `fileSystemAccessRequested`, `desktopMediaRequested` and `webAuthUxRequested`, and refuse `registerProtocolHandlerRequested`.
- WebRTC, as [the sandbox](#the-sandbox) says: a `QWebEngineScript` at `DocumentCreation`, in the main world, with `setRunsOnSubFrames(true)`, that deletes `RTCPeerConnection`, `webkitRTCPeerConnection` and `RTCDataChannel` from `window`. Best effort; a test records whether a new frame's `contentWindow` still has them.
- `javaScriptConsoleMessage` goes to the app's log with the plugin id, for debugging folders only.

### Phase 2: PluginNetwork and PluginSecrets

`PluginNetwork` owns a `QNetworkAccessManager` with no cookie jar and no cache, and a queue per plugin. `request(pluginId, hosts, method, url, headers, body, responseType, timeout)` returns a `QFuture` or reports through a callback. It sets `QNetworkRequest::RedirectPolicyAttribute` to `ManualRedirectPolicy` and follows redirects itself, at most 5, each checked against the hosts. It reads the answer in chunks and aborts at 10 MB.

`PluginSecrets` wraps QtKeychain jobs. The service name is `Mirante Pages plugins`, and each secret's key is `<workspace id>/<plugin id>/<name>`, using the workspace's `id` from `workspace.mirantepages`, so a moved folder keeps its secrets. The names are indexed in device settings, without values, so Forget Secrets can delete them all.

## mp_kinds

### PluginKind

```cpp
class PluginKind : public ItemKind {
public:
    explicit PluginKind(const PluginServices &services);
    QString id() const override { return QStringLiteral("plugin"); }
    QString name() const override;            // tr("Plugin")
    QString iconName() const override;        // "plugin"
    QString address(const QJsonObject &) const override { return {}; }
    bool acceptsUrl(const QUrl &) const override { return false; }
    QJsonObject configFromUrl(const QUrl &) const override { return {}; }
    QJsonObject newConfig() const override { return {}; }   // not offered: see newItemChoices()
    QString defaultTitle(const QJsonObject &config) const override;  // the plugin's name, else its id
    QStringList viewKeys() const override { return {QStringLiteral("data"), QStringLiteral("pluginVersion")}; }
    std::vector<NewItemChoice> newItemChoices() const override;
    ItemView *createView(ItemContext &context) const override;
};
```

`PluginServices` is a struct of pointers that `main.cpp` fills and tests may leave null: `PluginLibrary *library`, `PluginProfiles *profiles`, `PluginNetwork *network`, `PluginSecrets *secrets`, and callbacks `std::function<void()> showPlugins` and `showSettings` that `MainWindow` fills, since `mp_kinds` does not link `mp_ui`. With a null library the kind offers no choices and every view is a "not installed" placeholder. With plugins off, `newItemChoices()` returns none, so the kind is not offered for new items.

### Changes to the kind interface

One addition to `ItemKind`, general:

```cpp
struct NewItemChoice {
    QString name;          // shown in the + menu
    QIcon icon;            // null: the kind's line icon
    QJsonObject config;    // the new item's config
    QString title;         // the new item's title
};
// The entries this kind adds to the + menu and the new-item dialogs. The
// default is one entry: name(), the line icon, newConfig(), defaultTitle().
// A kind that returns none is not offered for new items.
virtual std::vector<NewItemChoice> newItemChoices() const;
```

- `EntityActions` (the places that call `kind->newConfig()` for new items) and the `+` menus build their entries from `newItemChoices()` instead of one entry per kind. Web page and Markdown keep the default.
- `registerKinds(KindRegistry &registry, const PluginServices &plugins)` adds `PluginKind` after Markdown. `tst_kind_registry` and every caller are updated; tests pass an empty `PluginServices`.
- `ItemContext` needs no change for titles: `setPageTitle()` already goes to `EntityActions::setTitleFromPage()`, which applies the title while the item's `titleFromPage` is set. `setTitle` from the page calls it.

### PluginView

```cpp
class PluginView : public ItemView {
    Q_OBJECT
public:
    PluginView(ItemContext &context, const PluginServices &services, QWidget *parent = nullptr);
    bool isHeavy() const override { return true; }
    bool isLoaded() const override;
    void load() override;
    void unload() override;
    void reload() override;
    void configChanged() override;   // data changed: tell the page, unless it is its own write
    QUrl currentUrl() const override { return {}; }   // nothing to Keep, copy or open in a browser
};
```

- The view is a `QVBoxLayout` of the version bar, hidden unless it applies, above a `QStackedLayout` of a placeholder widget and, when loaded, a `QWebEngineView` with a `PluginPage`.
- `load()`: ask `library.snapshotForLoad(id)`. Null: show the placeholder for the plugin's state, emit `loadFinished()` and stay "loaded" as a light view would, so staged loading moves on. Else make the `PluginPage` in `profiles.profile(id)`, a `QWebChannel` with a `PluginBridge` registered as `"mirante"`, `page->setWebChannel(channel)`, and load `mirante-plugin://<id>/`. Emit `loadFinished()` on the page's `loadFinished`.
- `unload()`: delete the page, the channel and the bridge; keep the placeholder for "unloaded".
- On `library.changed()`: if this plugin no longer runs, or its snapshot differs from the one loaded, unload and show the placeholder for the new state, or load again if the tab is shown and the plugin runs. A plugin that starts running while its placeholder shows loads when the tab is shown, as any unloaded tab does.
- The version bar: shown when `library.newerInWorkspace(id)` gives a version, updated on `library.changed()`. **Get New Version** opens the running manifest's `updateUrl` through `ItemContext::openInBrowser()`.
- The "not installed" placeholder takes the name and `updateUrl` from the library's `workspaceUses()`, and opens that address only when it is `https`, after showing its host.
- While `library.isEnabled()` is false, `load()` shows the "turned off" placeholder whatever the plugin's state, and `library.changed()` after `setEnabled(false)` unloads a loaded page into it.
- The placeholder reuses `ItemPlaceholder`'s look: the item's title, the plugin's id, the reason, and **Plugins…**, which calls `showPlugins`, or, when plugins are off, **Settings…**, which calls `showSettings`.
- The tab menu's Inspect, for debugging folders, opens `page->setDevToolsPage()` in a top-level `QWebEngineView` window that the view owns.

### PluginBridge and the wire protocol

`PluginBridge` is a `QObject` published on the channel as `mirante`. It has one invokable method and two signals, so every API call takes one path and is checked in one place:

```cpp
class PluginBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QJsonObject info READ info CONSTANT)
public:
    Q_INVOKABLE void call(int id, const QString &method, const QJsonObject &args);
signals:
    void reply(int id, const QJsonObject &result);            // {"ok": true, "value": …} or {"ok": false, "code": "…", "message": "…"}
    void event(const QString &name, const QJsonObject &payload);   // "dataChanged": {"data": {…}}
};
```

| `method` | `args` | `value` |
|---|---|---|
| `data.get` | `{}` | the data object |
| `data.set` | `{"data": {…}}` | `null` |
| `setTitle` | `{"title": "…"}` | `null` |
| `openInBrowser` | `{"url": "…"}` | `null` |
| `openHere` | `{"url": "…"}` | `null` |
| `fetch` (2) | `{"url", "method", "headers", "body", "bodyBase64", "responseType", "timeoutMs"}` | `{"status", "headers", "body"}` or `"bodyBase64"` for `arrayBuffer` |
| `secrets.get` (2) | `{"name"}` | the string, or `null` |
| `secrets.set` (2) | `{"name", "value"}` | `null` |
| `secrets.remove` (2) | `{"name"}` | `null` |

- `call` checks, in order: the rate (a token bucket of 50 per second, burst 100), that `method` is known in this build, the permission against the running snapshot's manifest, then the arguments. Every refusal is a `reply` with `ok: false`.
- `data.set` calls `ItemContext::updateConfig()` with `data` replaced and `pluginVersion` set to the running version, after checking the compact size of `data`, and remembers the object it wrote, so `configChanged()` can tell its own write from another computer's and only emits `dataChanged` for the latter.
- After a `data.set`, the bridge calls `library.noteUsed(id)`, which emits `used()`.
- `info.savedByVersion` is read when the page loads, and does not change while it runs.
- `openHere` calls `ItemContext::openTemporaryTab()`; `openInBrowser` calls `ItemContext::openInBrowser()`.
- Binary bodies cross the channel as base64, since `QWebChannel` carries JSON.

### api.js

A plain script, no build step, under 200 lines, that:

1. Loads `/_mirante/qwebchannel.js` if `QWebChannel` is not defined, then makes `new QWebChannel(qt.webChannelTransport, …)`.
2. Keeps a map from call id to `{resolve, reject}`, connects `mirante.reply` to settle them, and `mirante.event` to the `data.onChanged` listeners.
3. Defines `window.mirante = { connect }`, where `connect()` resolves once the channel is ready to an object with `info` and the calls of [the API](#the-api). `fetch` converts an `ArrayBuffer` body to base64 and back.
4. Rejects with `Error` objects that carry `code`.

The script is the API's only documentation for plugin authors besides `docs/plugins.md`, so its calls carry JSDoc comments.

## mp_ui

### PluginsDialog

Opened from File > Plugins…, the notice bar and placeholders, only while plugins are on; turning them off closes it. A list with one row per `PluginEntry`: icon, name, id, version, source (installed, or "Debugging: <folder>"), and state with its reason. Buttons for the selected row: **Get New Version** (when it has an `updateUrl`), **Uninstall** (installed plugins), **Forget Secrets** (phase 2), **Show in Folder**, **Pack…** (debugging folders). Above the list: **Install Plugin…**. Below it: **Add Debugging Folder…** and **Remove Debugging Folder**. A second list, "Used by this workspace", has one row per entry of `library.workspaceUses()`: name, id, the workspace's version and the state here, with **Get New Version** and **Remove from Workspace**. It updates on `library.changed()`.

### PluginInstallDialog

Built from an `InstallCheck`. It shows the plugin's name, id and version; the action, as **Install**, **Update from X to Y**, **Reinstall Y** or **Downgrade from X to Y**; the `updateUrl`; and the hosts and permissions the manifest asks for, as a list without check boxes. For an update, it marks hosts and permissions added or removed since the installed version. The confirm button carries the action's name; a downgrade asks once more. A check with an error shows only the error and a Close button.

### Other UI points

- `ItemIcons` takes the plugin's manifest icon for `plugin` items without an icon of their own, from the running snapshot's `icon`.
- `DisplayNames` and the switcher show plugin items by title, as other items.
- Every label that shows a plugin's name, version, reason or a title from `setTitle` sets `Qt::PlainText`, as [trust](#what-the-design-does) asks.
- `MainWindow` calls `library.setKnownWorkspaces()` when a workspace opens and when the recent list changes, and `library.setWorkspacePlugins()` when a workspace opens and when the model's workspace changes.
- **Writing the list.** `EntityActions` gets `addWorkspacePlugin(snapshot)`, called when it makes an item from a plugin's `NewItemChoice`; `raiseWorkspacePlugin(snapshot)`, connected to `library.used()`, which writes only when the entry exists and the running version is newer; and `removeWorkspacePlugin(id)` for the dialog. Each reads `model.workspace()`, changes the one entry, and calls `model.setWorkspace()`, as host icons do, after `store->canChange(store::workspaceFileName())`; when the file cannot be changed, it does nothing and says nothing, except for Remove, which informs.
- **Settings.** The dialog gains a **Plugins** group after the browser extension, its title followed by "Experimental" in the secondary text colour. It holds the check box "Turn on plugins", with the line about experimental plugins as its tooltip. OK calls `settings.setPluginsEnabled()` and `library.setEnabled()`.
- **The notice.** Only while plugins are on. After a workspace opens and its plugins are loaded, `MainWindow` shows a bar, as the other bars of the main window, when `workspaceUses()` has any Not installed or Older entry. It names them by their entries' names, offers **Plugins…**, and is not shown again until the next workspace opens.

## main.cpp

1. `plugins::registerScheme()` before `QApplication`.
2. After `DeviceSettings` and the web data folder: `PluginLibrary pluginLibrary(webDataFolder + "/plugins.d", settings); pluginLibrary.setEnabled(settings.pluginsEnabled()); PluginProfiles pluginProfiles(pluginLibrary);`. The profiles are made on first use, so none is made while plugins are off. `plugins::registerScheme()` runs in either case: it must come before `QApplication`, and an unused scheme costs nothing. In phase 2, also `PluginNetwork` and `PluginSecrets`.
3. `registerKinds(kinds, PluginServices{…})`.
4. Hand the library to `MainWindow` for the dialogs and the known workspaces.

## Documentation to update with the code

- `docs/item-kinds.md`: the `plugin` kind, `newItemChoices()`, and the change to `registerKinds`.
- `docs/data-model.md`: `plugins` in `workspace.mirantepages`, the `plugin` kind's config, `plugins.d` in the web data folder, and the device settings for debugging folders and secret names.
- `docs/web-views.md`: plugin profiles, the scheme, the sandbox, and `plugins.d` in the web data folder.
- `docs/ui.md`: the Plugins dialog, the install dialog, the placeholders and the version bar.
- `docs/architecture.md`: `src/plugins/`, `third_party/miniz/`, the new classes, the new test area.
- A new `docs/plugins.md` for plugin authors, from Part 1's package, manifest, versions, API and debugging sections, with a minimal example plugin and the rule that `data` is untrusted. This research document then points to it.
- `docs/roadmap.md`: a milestone per phase, with the checks below.
- A changelog fragment per phase in `changelog.d/`.

## Tests

One executable per file, as the repository does. Test data lives in `tests/data/plugins/` as folders; archives are built by the tests with `PluginPacker` or with miniz directly when a test needs a broken one.

| Area | File | Cases |
|---|---|---|
| plugins | `tst_plugin_version.cpp` | Valid and invalid versions from the SemVer grammar: leading zeros, empty identifiers, overflow, length; the precedence examples of the SemVer specification in order; build metadata ignored in comparison and kept in `toString()`. |
| plugins | `tst_plugin_manifest.cpp` | Every required field missing; each rule's bad value; unknown fields kept; `manifestVersion` 2 refused with its message; `version` not SemVer refused; `minAppVersion` newer than the app refused with its message, equal or older accepted; `updateUrl` not `https` or too long refused; `entry` and `icon` must name files; unknown permission refused; hosts with ports, schemes, upper case or wildcards refused. |
| plugins | `tst_plugin_archive.cpp` | A good archive reads; each archive rule broken in its own archive: size, entry count, entry size, total size, method, encryption, `..`, `\`, a control character, absolute name, duplicate names, symbolic link, `_mirante/`, files inside one folder, declared size that lies; folder entries skipped. |
| plugins | `tst_plugin_folder.cpp` | Reads like the archive; hidden files skipped; a link refused; the same files as its packed archive. |
| plugins | `tst_plugin_packer.cpp` | Packing twice gives identical bytes; the result reads back with the folder's files; a folder that breaks a rule is not packed and the target is untouched. |
| plugins | `tst_plugin_library.cpp` | `load()` reads installed files; a file whose name is not its id is refused; `check()` gives Install, Update, Reinstall and Downgrade by version; `install()` writes the bytes checked and the entry runs; a file changed after `check()` is installed as checked; a refused file cannot be installed and nothing is written; `uninstall()` removes the file; a debugging folder replaces an installed plugin and two with one id are `Duplicate`; a debugging folder inside a known workspace is `InsideWorkspace`, also through a symbolic link, and runs again once outside; `snapshotForLoad()` reads a debugging folder again; non-`.mpplugin` files ignored; `workspaceUses()` gives Installed, Not installed and Older, and a debugging folder counts as installed; `newerInWorkspace()`; `install()` and `noteUsed()` emit `used()`. |
| core | `tst_device_settings.cpp` | `pluginsEnabled()` is false when missing and round-trips; the debugging-folder methods, and in phase 2 the secret-name methods. |
| core | `tst_entities.cpp` | `plugins` round-trips; bad and duplicate entries are kept unchanged after the good ones; unknown fields of an entry kept; an empty list is not written. |
| ui | `tst_entity_actions.cpp` | A new plugin item adds the entry once; a newer running version raises it, with name and `updateUrl`; an older one leaves it; Remove drops it and a new item adds it again; a workspace file that cannot be changed is left as it is and the item is still made. |
| web | `tst_plugin_scheme.cpp` | Serves entry for `/`, files by path, MIME types, `404` for missing files, other plugins' hosts and percent-encoded `..` paths, the API scripts at `/_mirante/`, the policy header on every reply; `fetch()` of the plugin's own file works; a page of module scripts built by Vite loads, which decides `CorsEnabled`. Needs a `QApplication` and the scheme registered in the test's `main`. |
| web | `tst_plugin_page.cpp` | A page cannot load an `https` image (the interceptor blocks it, checked with a page that reports `onerror`); cannot open a WebSocket to another host; a dedicated worker's `fetch` to another host is blocked; no service worker registers; `eval` and an inline script are refused; has no `RTCPeerConnection`, and whether a new frame's `contentWindow` has one is recorded; whether `<link rel="preconnect">` and `dns-prefetch` reach the interceptor is recorded; cannot navigate away; `window.open` gives `null`; a download is cancelled; a permission request is denied. |
| kinds | `tst_plugin_kind.cpp` | Choices list running plugins only; config and title of a choice; no address accepted; a null library gives no choices and a placeholder view; a library that is off gives no choices, and its views show the "turned off" placeholder; turning it off unloads a loaded page, and turning it on lets a shown tab load. |
| kinds | `tst_plugin_view.cpp` | Load shows the page and emits `loadFinished` once; unload drops it; a plugin that stops running unloads and shows its placeholder; installing a new version reloads a shown tab; `data.set` from the page updates `data` and `pluginVersion` through `FakeItemContext`; a config change from outside reaches the page as `dataChanged` and the page's own write does not; a newer version in the workspace's list shows the bar and an equal, older or invalid one does not; `data.set` calls `noteUsed()`; `info.savedByVersion` is the item's `pluginVersion`; the "not installed" placeholder shows the list's name; `setTitle`, `openInBrowser`, `openHere` reach the context; bad URLs and unknown methods reject with their codes; the rate limit rejects. These use a small plugin in `tests/data/plugins/bridge-probe/` whose page runs the calls and reports results through `document.title` or a `QWebChannel` test object. |
| web (2) | `tst_plugin_network.cpp` | With a local `QTcpServer` speaking HTTPS through a test certificate, or with the request checks tested apart from the network: host check, redirect to another host refused, forbidden headers, size limit, timeout, queueing of 4. |
| web (2) | `tst_plugin_secrets.cpp` | Behind a fake key store interface, so CI needs no key store: names and limits, per workspace and plugin, Forget Secrets drops all across workspaces. |
| extension | none | The extension does not change. |

## Checks that end phase 1

Automated: every test above for phase 1 passes on macOS, Windows and Linux in CI.

By hand, on each system, with a plugin made for the check (`tests/data/plugins/hello/`: a page that shows `app.info`, a counter kept in `data`, a field that sets the title, and two links using `openInBrowser` and `openHere`), and a second instance started with `--settings` and `--web-data` on the same workspace as the second computer:

- [ ] On a fresh settings file, Settings shows the Plugins group marked Experimental, with "Turn on plugins" off and File > Plugins… disabled; the `+` menu has no plugin entries. Turning it on, with OK, enables File > Plugins… without a restart.
- [ ] With a plugin tab open, turning plugins off shows "Plugins are turned off in Settings." in the tab, and its **Settings…** opens Settings; the item keeps its counter, and turning plugins on again brings the page back.
- [ ] Added as a debugging folder on the first instance: it shows **Debugging** in the Plugins dialog, appears in the `+` menu, and opens in a tab.
- [ ] A debugging folder inside the workspace folder, or reached through a symbolic link into it, is refused with "inside a workspace folder".
- [ ] The counter survives closing and reopening the tab group and restarting the app.
- [ ] The title follows `setTitle` until the item is renamed.
- [ ] Both links open where they should; a plain `<a href="https://…">` does nothing.
- [ ] Pack writes `hello.mpplugin`. On the second instance, the item shows "not installed"; after **Install Plugin…** with that file, it runs, and changing the counter on one instance updates the open page on the other without reloading it.
- [ ] Making the first `hello` item adds `hello` to `plugins` in `workspace.mirantepages`. Opening the workspace on a second instance without the plugin shows the bar naming it, once; the Plugins dialog lists it as Not installed with **Get New Version**.
- [ ] Packing version 1.1.0 and installing it on the first instance only raises the list's version to 1.1.0. The second instance then shows the notice on its next opening of the workspace, and the version bar on the plugin's tabs with **Get New Version**, which opens `updateUrl`; the page still runs.
- [ ] **Remove from Workspace** drops the entry, and making another `hello` item adds it again.
- [ ] Installing 1.1.0 on the second instance says **Update from 1.0.0 to 1.1.0** and the bar goes; installing the same file again says **Reinstall**; installing 1.0.0 says **Downgrade** and asks again.
- [ ] Uninstalling shows "not installed" in the open tab, and the item keeps its counter for when it is installed again.
- [ ] Inspect opens developer tools for the debugging folder only.
- [ ] Unloading by the hidden page limit, and staged loading of a tab group with several plugin tabs, behave as with web pages.

## Decisions

The records of this design, as Accepted:

1. [0067](../decisions/0067-plugins-are-pages-in-one-item-kind.md): plugins are web pages in one general item kind, and the app has no site-specific code.
2. [0068](../decisions/0068-plugins-installed-on-each-computer.md): plugins are `.mpplugin` zip files installed on each computer, and the workspace lists the plugins it uses.
3. [0069](../decisions/0069-installing-is-the-only-trust-decision.md): installing is the only trust decision, with no approvals and no automatic update check.
4. [0070](../decisions/0070-plugin-versions-are-semver.md): plugin versions are SemVer, compared at install, against `minAppVersion`, and against the workspace's list.
5. [0071](../decisions/0071-a-sandboxed-profile-per-plugin.md): plugin pages run in a sandboxed off-the-record profile per plugin.
6. [0072](../decisions/0072-one-bridge-method-for-the-plugin-api.md): the plugin API is one `QWebChannel` object with one call method.
7. [0073](../decisions/0073-debugging-folders-outside-workspaces.md): debugging folders, outside every workspace, are the only unpacked plugins.
8. [0074](../decisions/0074-plugin-secrets-in-the-system-key-store.md): plugin secrets are kept in the system's key store, per workspace and plugin.
9. [0075](../decisions/0075-kinds-offer-several-new-item-choices.md): an item kind can offer several entries for new items.
10. [0076](../decisions/0076-miniz-and-qtkeychain.md): miniz for zip files, and QtKeychain for secrets.
11. [0078](../decisions/0078-plugins-are-experimental-and-off-by-default.md): plugins are experimental, and off by default behind a setting.
12. [0079](../decisions/0079-plugin-developer-mode.md): debugging folders need plugin developer mode, a second setting, off by default.
