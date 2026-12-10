# Plugin system

- Status: Research. Nothing here is decided yet. [Decisions this would need](#decisions-this-would-need) lists the records to write before the code.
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
- **Synced with the workspace.** A plugin written on one computer reaches the others through the sync tool, as the rest of the workspace does.
- **Safe when a file arrives by sync.** A plugin file that appears in the workspace folder must not run, or reach anything, until the user approves it on that computer.

## Non-goals

- Plugins that change the app's own interface: menus, the sidebar, the toolbar.
- Plugins in a compiled language, or plugins that run as programs on the computer.
- A plugin store, or plugins by other people. The design must stay safe if one arrives, but sharing is not a goal.
- Plugins that run with no tab open. See [phases](#phases).

## Overview

```
workspace/plugins/notes-board.mpplugin      a zip file, synced
        │
        │  read once into memory, checked, hashed; runs only if this computer approved that hash
        ▼
Mirante Pages ── mirante-plugin://notes-board/index.html ──▶ the plugin's tab (QWebEngineView)
        ▲                                                        │
        └────────── QWebChannel bridge: data, title, ────────────┘
                    open links, fetch, secrets
```

- A plugin is one zip file with the extension `.mpplugin`, in the workspace's `plugins/` folder.
- One general item kind, `plugin`, shows a plugin's page in a tab. Its config names the plugin and holds the plugin's own data for that item.
- The app serves the plugin's files from memory under its own URL scheme, in a browser profile of the plugin's own, with all other network access blocked.
- The page reaches the app only through a small JavaScript API over `QWebChannel`. Every call is checked against what the user approved.
- Each computer approves each version of each plugin, by a hash of its content. Approvals and secrets are device settings, never synced.

## The plugin package

### File

| | |
|---|---|
| Format | A zip archive |
| Extension | `.mpplugin`, matching `workspace.mirantepages` |
| Place | `plugins/<id>.mpplugin` in the workspace folder. Only files directly in `plugins/` are read; subfolders are ignored. |
| Id | From the manifest, not the file name. A file whose name differs from its id is still loaded, and the Plugins dialog shows a warning. |

A single file arrives whole through the sync tool, or the sync tool makes a conflict copy. A folder could arrive in parts, and the app could load a mix of two versions.

### Manifest

`manifest.json` at the root of the archive, UTF-8 JSON:

```json
{
  "manifestVersion": 1,
  "id": "notes-board",
  "name": "Notes board",
  "version": "1.2.0",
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
| `version` | yes | 1 to 32 characters. Shown only; the hash decides what is approved. |
| `entry` | yes | The path of an entry of the archive, ending in `.html`. |
| `icon` | no | The path of an entry ending in `.svg` or `.png`, at most 256 KB. |
| `hosts` | no | At most 32 host names, lower case, matching `^[a-z0-9.-]+$`, with at least one dot. No ports, schemes, paths or wildcards. Defaults to `[]`. |
| `permissions` | no | Values from `fetch`, `secrets`; later `addItems`. Unknown values refuse the plugin. Defaults to `[]`. |

Unknown fields are ignored and kept, so a newer manifest still loads in an older app when its `manifestVersion` is the same. `fetch` without any host is allowed but useless; the dialog says so.

The manifest asks; it grants nothing. What a plugin may do on a computer is what the user approved there.

### Archive rules

The archive is untrusted input. The whole plugin is refused, with the first rule it breaks as the reason, if:

| Rule | Limit |
|---|---|
| File size | at most 20 MB |
| Entries | at most 2,000, counting folders |
| One entry, unpacked | at most 20 MB |
| All entries, unpacked | at most 100 MB |
| Methods | stored (0) or deflate (8) only; no encryption, no multi-part archives |
| Names | UTF-8, relative, separated by `/`, no `..`, `.` or empty segment, no `\`, no `:`, no leading `/`, at most 512 bytes, unique after removing a trailing `/` |
| Links | entries whose external attributes mark a symbolic link are refused |
| Reserved | no entry under `_mirante/` |
| Manifest | `manifest.json` at the root. An archive whose entries are all inside one folder is refused with "the files are inside a folder; zip the folder's contents instead". |
| Unpacked size | each entry's real unpacked size equals the size its header declares; a mismatch refuses the plugin |

Folder entries (names ending in `/`) are allowed and skipped.

### Content hash

A plugin's identity for approval is a hash of its content, not of the archive's bytes, so packing the same files again does not ask for approval again:

1. For each file entry (folders skipped), the SHA-256 of its unpacked content, as lower-case hex.
2. The entries sorted by name, compared as UTF-8 bytes, each written as `<name>\0<hex>\n`.
3. The SHA-256 of that text, as lower-case hex: the plugin's content hash.

Timestamps, compression level, comments and entry order in the archive change nothing.

## The plugin item kind

One general kind, registered with the others.

Id: `plugin`. Uses no login profile: each plugin has a browser profile of its own.

| Key | Type | Description |
|---|---|---|
| `plugin` | string | The plugin's id. |
| `data` | object | Optional. The plugin's own data for this item, written only through the API. At most 256 KB as compact JSON. |

- **New items.** The `+` menu and the new-item choices list one entry per plugin that runs on this computer, by name and icon, after the built-in kinds. Choosing one makes an item `{"plugin": "<id>"}` titled with the plugin's name.
- **Addresses.** The kind accepts no pasted or dropped address.
- **Title.** The plugin's name, with `titleFromPage` set, so `setTitle` from the page updates it until the user renames the item, as a web page's title does.
- **Icon.** The item's own icon if it has one, else the plugin's manifest icon, else the kind's line icon `plugin`.
- **View.** A heavy view: it starts unloaded and has `load()` and `unload()`, so [staged loading](../ui.md#open-tab-groups) and the [memory policy](../web-views.md#memory-policy) treat it as a web page. `data` is a view key: the page writes it, and a change made on another computer reaches the page as an event, without loading it again.
- **Not runnable.** When the plugin is missing, refused, a duplicate, or not approved on this computer, the tab shows a placeholder with the reason and, where it applies, **Approve…** or **Plugins…**. The item's config is kept unchanged. When the plugin becomes runnable, the placeholder turns into the page.
- Two items of the same plugin are two pages with their own `data`. They share the plugin's browser profile and secrets.

## Loading and serving

- The app reads `plugins/*.mpplugin` when it opens a workspace and when that folder changes. Each file is read **once** into memory, checked against the archive rules, hashed, and kept as an immutable snapshot. Every request is served from a snapshot; files are never read again for a request and never unpacked to disk. A file that the sync tool replaces between the check and a request therefore cannot change what runs.
- When a file changes, a new snapshot is made. A loaded page keeps the snapshot it started with until it loads again. If the new snapshot is approved, the page's next load uses it; if not, the page is unloaded and its tab shows the "changed" placeholder.
- The scheme `mirante-plugin` serves `mirante-plugin://<id>/<path>` from that plugin's snapshot only. Its host is the plugin id.
- `/_mirante/` is reserved for the app's own files: the bridge's scripts.

## The sandbox

A plugin page runs in Chromium's renderer sandbox, as any web page does: it cannot read files or start programs. The app adds these limits:

| Limit | How |
|---|---|
| A browser profile per plugin | An off-the-record `QWebEngineProfile` per plugin id, made on first use. No cookies, cache or storage are shared with the login profiles or other plugins. Storage does not outlive the app: lasting data goes in `data` or secrets. |
| No network | A request interceptor on that profile blocks every request whose scheme is not `mirante-plugin` or whose host is not the plugin's id. Images, scripts, styles and fonts must be in the archive. |
| No navigation | The page cannot leave its plugin: navigations to other addresses are refused, and requests for new windows are refused. Links go through `openInBrowser` or `openHere`. |
| No device permissions | Every permission request (camera, microphone, location, notifications, clipboard reading, screen sharing and the like) is denied without asking. |
| A content security policy | Replies carry `Content-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'`. The interceptor is the real boundary; the policy is a second layer. |
| Limits on the bridge | On `data`, secrets, `fetch`, and the rate of calls. |

Qt WebEngine runs several Chromium versions behind Chrome, so it misses some security fixes. That is already true of every page the app shows. A plugin page cannot reach the network on its own, so a page that tries to use such a flaw would have to arrive in an approved plugin.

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
| `app.info` | always | 1 | `{pluginId, pluginVersion, itemId, appVersion, apiVersion: 1}`. A plain object, not a call. |
| `app.data.get()` | always | 1 | The item's `data`, `{}` when missing. |
| `app.data.set(object)` | always | 1 | Replaces `data`. Saved like any item change, with the usual 500 ms delay. Over 256 KB: `tooLarge`. |
| `app.data.onChanged(fn)` | always | 1 | `fn(data)` when `data` changes from outside this page. Not called for the page's own `set`. |
| `app.setTitle(text)` | always | 1 | Sets the item's title while `titleFromPage` is set, at most 200 characters. |
| `app.openInBrowser(url)` | always | 1 | `http` or `https` only, else `badRequest`. As [Open in Browser](../web-views.md#opening-pages-in-the-browser). |
| `app.openHere(url)` | always | 1 | `http` or `https` only. A temporary tab opened from this tab, in the tab group's login profile. |
| `app.fetch(url, options)` | `fetch` | 2 | An HTTPS request to an approved host. See [fetch](#fetch). |
| `app.secrets.get(name)`, `.set(name, value)`, `.remove(name)` | `secrets` | 2 | Values kept on this computer for this plugin. See [secrets](#secrets). |
| `app.addItems(target, items)` | `addItems` | 3 | Adds web page items to the Inbox, with the checks of the extension's [`addItems`](../browser-extension.md#protocol). |

A call to an API of a later phase than the app implements rejects with `unknownMethod`.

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
- `https` only, to a host in the approved list, exact match, default port only. Redirects are followed only within approved hosts; a redirect elsewhere rejects with `hostNotApproved`.
- Methods: `GET`, `HEAD`, `POST`, `PUT`, `PATCH`, `DELETE`.
- No cookie jar and no cache. The headers `Cookie`, `Host`, `Origin`, `Referer`, `Content-Length`, `Connection`, `Transfer-Encoding`, `Proxy-*` and `Sec-*` cannot be set: `badRequest`. The request gets the app's user agent.
- At most 4 requests at a time per plugin; more wait in order. A body sent may be at most 10 MB; an answer larger than 10 MB rejects with `tooLarge`.
- An HTTP error status is not a rejection: it resolves with that `status`. Network errors reject with `network`, timeouts with `timeout`.

### secrets

- For tokens and keys that a plugin needs on this computer. Never written in the workspace, never synced.
- Kept per workspace and plugin id. Names match `^[A-Za-z0-9_.-]{1,64}$`; values are strings of at most 16 KB; at most 32 secrets per plugin.
- A plugin whose current version is not approved cannot read them: its page does not run.
- Storage: the system's key store, through the QtKeychain library: macOS Keychain, Windows Credential Manager, Secret Service on Linux. When the key store is not available, as on a Linux desktop without Secret Service, the calls reject with `unavailable`; secrets are never written in plain text.

### Error codes

| Code | When |
|---|---|
| `badRequest` | A missing or wrongly typed argument, a bad URL or scheme, a forbidden header |
| `unknownMethod` | A call this app does not implement |
| `notPermitted` | The approval on this computer does not grant the call's permission |
| `hostNotApproved` | `fetch` to a host not approved, or a redirect to one |
| `tooLarge` | `data`, a secret, a request body or an answer over its limit |
| `rateLimited` | More than 50 calls per second from one page |
| `network`, `timeout` | `fetch` failed, or took longer than its timeout |
| `unavailable` | The service cannot be used here now, such as secrets without a key store, or `openHere` in a view without a tab group |

## Trust and approval

### Threat

Anyone who can write to the workspace folder could add a plugin or change one: a person with access to the sync account, malware on one of the user's computers, or a person the folder is shared with. Without approval, a file arriving by sync would run on every computer, and could read the secrets of the plugin it replaced and send them to a host it lists itself. The manifest cannot protect against this, since it arrives in the same file.

### Approval

Each computer keeps, per workspace, one approval per plugin id:

| Field | Description |
|---|---|
| `contentHash` | The [content hash](#content-hash) approved |
| `hosts` | The hosts granted, a subset of the manifest's |
| `permissions` | The permissions granted, a subset of the manifest's |
| `version`, `name` | The manifest's, for the "what changed" view |
| `files` | Each entry's name and hash, for the "what changed" view |
| `approvedAt` | ISO 8601 UTC |

A plugin **runs** when it was read without error, its id is not a duplicate, and its content hash equals its approval's. A plugin's state on a computer is the first of these that applies:

| State | Meaning | Its tabs | Its secrets |
|---|---|---|---|
| Refused | The archive or manifest breaks a rule | Placeholder with the reason | Kept, not used |
| Duplicate | Another file declares the same id | Placeholder: "Two files have this plugin's id", with **Plugins…** | Kept, not used |
| New | No approval | Placeholder with **Approve…** | None |
| Changed | An approval with another hash | Placeholder with **Review Change…** | Kept, not used |
| Runs | The hash is approved | The page | Readable, if granted |
| Missing | No file declares an id that items name | Placeholder: "The plugin is not in this workspace" | Kept, not used |

The approval dialog shows the plugin's name, id, version and file, and the hosts and permissions it asks for, each with a check box, all checked by default. For a changed plugin it also shows what differs from the approved version: version, hosts and permissions added or removed, and files added, removed or changed. **Approve** writes the approval with the hash shown in the dialog, which is the hash of the snapshot the dialog read. If the file changed while the dialog was open, Approve is disabled and the dialog says so. The page cannot ask for approval; only the user can open the dialog.

### What this gives

- A plugin file that arrives by sync does nothing until the user approves it on that computer.
- A changed plugin stops until it is approved again, with the change shown.
- A secret is readable only by a version of the plugin that the user approved on that computer.
- The cost is one approval per computer for each new version: one click after each change, for a plugin the user writes.

Signing plugins was considered and left out: with the user as the only author, a signature would only move the same trust decision to a key the user would also keep on each computer.

## Sync

- **Duplicates.** When two files in `plugins/` declare the same id, as after a conflict copy of the sync tool, which keeps the `.mpplugin` extension, neither runs. The Plugins dialog shows both files with their versions and modification times, and **Show in Folder**, so the user deletes one.
- **A plugin file that arrives after its items.** Its items show "missing", and turn into pages when the file arrives and is approved.
- **A removed plugin file.** Its items show "missing" and keep their `data`. The approval and the secrets stay until the user removes them from the Plugins dialog.
- **Two versions on two computers.** Each item's `data` is written by whichever version a computer runs. A plugin that changes the shape of its `data` keeps a version number inside it and reads older shapes.

## Developing a plugin

- **Unpacked plugins.** A device setting lists local folders, each with a `manifest.json` at its top, as Chrome's "Load unpacked" does. Such a plugin is read from its folder, with the same rules and limits, at each page load and when Reload is chosen. It is never synced and needs no approval on that computer: the user chose the folder. When an unpacked plugin and a packaged one have the same id, the unpacked one is used on that computer, and the Plugins dialog says so.
- **Developer tools.** The tab menu offers Inspect for unpacked plugins only, opening `QWebEngineView` developer tools in a window.
- **Packing.** **Pack…** in the Plugins dialog writes an unpacked plugin's folder, by the archive rules, into `plugins/<id>.mpplugin` of the open workspace, replacing a file of that name after confirmation. Entries are written sorted by name, deflated, with a fixed timestamp, so packing the same files twice gives the same bytes. Hidden files and folders (names starting with `.`) are left out.

## An example

A plugin that lists the messages a user marked "for later" in a chat service, such as Slack. Its manifest names the service's API host and asks for `fetch` and `secrets`. On first use, the page asks for the user's access token and keeps it with `secrets.set`. It lists the marked messages, opens one with `openInBrowser` so the chat's desktop app takes it, and keeps its filter in `data`. The app knows nothing about the service: the host, the token handling and the code are all in the plugin.

## Alternatives

| Alternative | Why not, for now |
|---|---|
| **Plugins as local programs**, started by the app, serving a page on `localhost` | Any language and full access, but the app would manage processes, each computer needs the runtime, and a program on the computer cannot be sandboxed by the app. A user can already run such a program and add its address as a web page item. |
| **Scripts inside the app** with `QJSEngine` | No separate page, but an API for everything the page would draw, and no HTML or CSS. A plugin that is a page fits the tabs as they are. |
| **Plugins installed on each computer**, outside the workspace | Safe by default, but each new version is installed by hand on each computer. Approval by hash keeps the safety and the sync. |
| **A folder per plugin** instead of a zip | Easier to edit, but the sync tool can deliver it in parts. Unpacked plugins keep the easy editing on one computer. |
| **A hash of the archive's bytes** | Simpler, but packing the same files again would ask for approval again. |
| **Network access from the page**, limited by the content security policy | Fewer API calls, but CORS blocks many APIs, and the app would not see what the page sends. |
| **Secrets in device settings, in plain text** | No new dependency, but tokens on disk in a settings file that backups and other programs read. |
| **Signed plugins** | See [approval](#approval). |

## Phases

1. **Pages.** The package and its rules, the plugin library, approval, the `plugin` kind and its view, serving, the sandbox, and the calls `info`, `data`, `setTitle`, `openInBrowser` and `openHere`. Unpacked plugins, Inspect and Pack. A plugin can show and keep its own data, but reach nothing outside.
2. **Network.** `fetch` and `secrets`, with hosts in the approval, and QtKeychain.
3. **Later, if a plugin needs it.** `addItems`; a badge on the tab and sidebar row; plugins that run with no tab open; opening a `.mpplugin` file from the system to install it.

# Part 2: Implementation

This part follows the repository's rules in [CLAUDE.md](../../CLAUDE.md): one branch and worktree per piece of work, decision records before the code, docs updated in the same commit as behaviour, a changelog fragment, `task test` passing on the three systems, and platform code only in `src/platform/`. None of the code below differs per system except where noted.

## Source layout

```
third_party/miniz/            vendored miniz (MIT): miniz.c, miniz.h, LICENSE, VERSION
src/plugins/                  new library mp_plugins: Qt Core and miniz only
  PluginManifest.h/.cpp       parse and check manifest.json
  PluginArchive.h/.cpp        read a zip from memory by the archive rules; content hash
  PluginFolder.h/.cpp         read an unpacked folder into the same snapshot type
  PluginPacker.h/.cpp         write a folder into a .mpplugin by the packing rules
  PluginSnapshot.h            the immutable result: manifest, files, hashes
  PluginApprovals.h/.cpp      approvals in QSettings, per workspace
  PluginLibrary.h/.cpp        the plugins of the open workspace, their states, the watcher
src/web/
  PluginScheme.h/.cpp         scheme registration and the scheme handler
  PluginProfiles.h/.cpp       one off-the-record profile per plugin, with its interceptor
  PluginPage.h/.cpp           the page: navigation, windows, permissions
  PluginNetwork.h/.cpp        phase 2: fetch
  PluginSecrets.h/.cpp        phase 2: secrets over QtKeychain
src/kinds/plugin/
  PluginKind.h/.cpp           the item kind
  PluginView.h/.cpp           the tab's view: the page, or a placeholder
  PluginBridge.h/.cpp         the QObject published on the web channel
resources/plugin-api/
  api.js                      the page's API, compiled into the app as :/plugin-api/api.js
src/ui/
  PluginsDialog.h/.cpp        the list of plugins: states, Approve, Revoke, unpacked folders, Pack
  PluginApprovalDialog.h/.cpp approve a new or changed plugin
tests/plugins/                tests of mp_plugins
tests/data/plugins/           plugin folders and archives used by the tests
```

## Build changes

- **miniz.** Vendor the latest release's amalgamated `miniz.c` and `miniz.h` in `third_party/miniz/`, with its `LICENSE` and a `VERSION` file naming the release. Add `third_party/miniz/CMakeLists.txt` with a static C library `mp_miniz`, compiled with warnings off for that target only. Define `MINIZ_NO_STDIO` (archives are read from and written to memory); do not define `MINIZ_NO_TIME`, `MINIZ_NO_ARCHIVE_APIS` or `MINIZ_NO_ARCHIVE_WRITING_APIS` (Pack writes archives with a fixed time). Add the folder from the top `CMakeLists.txt` before `src/`. List it in `docs/architecture.md` with the code copied from elsewhere.
- **mp_plugins.** `mp_add_library(mp_plugins LIBS mp_core mp_miniz Qt6::Core)` in `src/plugins/CMakeLists.txt`, added from `src/CMakeLists.txt` after `core`. `mp_web` and `mp_kinds` link it.
- **Qt WebChannel.** `Qt6::WebChannel`, linked to `mp_kinds`, following [decision 0024](../decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md): add `WebChannel` to the Qt modules that `scripts/setup.sh` and `scripts/setup.ps1` install and that the deploy step copies, and check that the packages carry it.
- **Resources.** `qt_add_resources(mp_kinds plugin_api PREFIX /plugin-api BASE resources/plugin-api FILES resources/plugin-api/api.js)`. The line icon `plugin.svg` is added to `resources/icons/` with the icon tool, as the other line icons.
- **Phase 2: QtKeychain.** Added with `FetchContent` at a pinned tag, built static, with `BUILD_WITH_QT6=ON`, linked to `mp_web`. On Linux it needs `libsecret-1-dev` at build time; add it to the CI image and to the `.deb`'s dependencies (`libsecret-1-0`).
- **Tests.** `mp_add_tests(plugins LIBS mp_plugins)` in `tests/CMakeLists.txt`.

## mp_plugins

All classes are in `namespace mirantepages`. Error texts that the user sees go through `QCoreApplication::translate("Plugins", …)`, as this library has no QObject of its own for `tr()`.

### PluginManifest

```cpp
struct PluginManifest {
    int manifestVersion = 0;
    QString id, name, version, entry, icon;   // icon may be empty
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
struct PluginFile {
    QByteArray content;   // unpacked
    QString sha256;       // lower-case hex
};

// One read of one plugin, never changed after it is made. Shared by
// std::shared_ptr<const PluginSnapshot> between the library, the scheme
// handler and the pages that loaded it.
struct PluginSnapshot {
    enum class Source { Packaged, Unpacked };
    Source source = Source::Packaged;
    QString path;                        // the .mpplugin file or the unpacked folder
    QDateTime modified;                  // of that file or folder's manifest
    QString error;                       // empty when read and checked without error
    PluginManifest manifest;             // valid only when error is empty
    std::map<QString, PluginFile> files; // by entry name, folders excluded
    QString contentHash;                 // valid only when error is empty
};
```

### PluginArchive and PluginFolder

```cpp
namespace plugins {
// Reads an archive already in memory. Never touches the disk.
std::shared_ptr<const PluginSnapshot> readArchive(const QByteArray &bytes, const QString &path, const QDateTime &modified);
// Reads an unpacked folder with the same rules and limits, skipping names
// that start with "." and refusing symbolic links.
std::shared_ptr<const PluginSnapshot> readFolder(const QString &dir);
// The content hash of docs/research/plugin-system.md#content-hash.
QString contentHash(const std::map<QString, PluginFile> &files);
}
```

`readArchive` with miniz:

1. `mz_zip_reader_init_mem` on the bytes; refuse if it fails.
2. For each index up to `mz_zip_reader_get_num_files`: `mz_zip_reader_file_stat`; check the name rules, the method (`m_method` 0 or 8), `m_is_encrypted`, the link bit (`(m_external_attr >> 16) & 0170000) == 0120000` when made on Unix), the declared sizes against the limits, and keep a running total.
3. Only after every entry passed, extract each file with `mz_zip_reader_extract_to_heap`, check the size it gives equals the declared one, hash it with `QCryptographicHash::Sha256`, and store it.
4. Find `manifest.json`, or report the "inside a folder" error when every entry shares one first segment and `<segment>/manifest.json` exists. Parse it.
5. Compute the content hash.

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

With `mz_zip_writer_init_heap`, `mz_zip_writer_add_mem_ex_v2` (passing a fixed `last_modified`), `mz_zip_writer_finalize_heap_archive`. A test checks that packing twice gives the same bytes and that `readArchive` of the result has the folder's content hash.

### PluginApprovals

Device settings, in the app's `QSettings`, under the workspace's key that `DeviceSettings` already uses for per-workspace settings (a hash of the workspace's cleaned path):

```
workspaces/<key>/plugins/approvals/<plugin id>  = JSON text of the approval object
devices/unpackedPlugins                         = JSON array of absolute folder paths, for every workspace
```

The approval object:

```json
{
  "contentHash": "…",
  "name": "Notes board",
  "version": "1.2.0",
  "hosts": ["api.example.com"],
  "permissions": ["fetch", "secrets"],
  "files": {"index.html": "…sha256…", "app.js": "…"},
  "approvedAt": "2026-12-10T12:00:00Z"
}
```

```cpp
struct PluginApproval {
    QString contentHash, name, version;
    QStringList hosts, permissions;
    std::map<QString, QString> files;   // name to sha256
    QDateTime approvedAt;
};

class PluginApprovals {
public:
    explicit PluginApprovals(DeviceSettings &settings);
    std::optional<PluginApproval> find(const QString &workspaceDir, const QString &id) const;
    // Approves the snapshot's hash with the hosts and permissions given,
    // which must be subsets of its manifest's.
    void approve(const QString &workspaceDir, const PluginSnapshot &snapshot,
                 const QStringList &hosts, const QStringList &permissions);
    void revoke(const QString &workspaceDir, const QString &id);
    QStringList unpackedFolders() const;
    void setUnpackedFolders(const QStringList &dirs);
};
```

The storage goes through new methods of `DeviceSettings` (`pluginApproval()`, `setPluginApproval()`, `removePluginApproval()`, `unpackedPlugins()`, `setUnpackedPlugins()`), so the ini-file constructor of tests keeps working and `tst_device_settings` covers them.

### PluginLibrary

```cpp
enum class PluginState { Refused, Duplicate, New, Changed, Runs };

struct PluginEntry {
    QString id;                                         // the manifest's, or the file's base name when refused
    PluginState state;
    std::shared_ptr<const PluginSnapshot> snapshot;     // the one that runs or would run
    QList<std::shared_ptr<const PluginSnapshot>> duplicates;  // for Duplicate: every snapshot of the id
    std::optional<PluginApproval> approval;
    PluginApproval granted() const;                     // empty unless Runs; unpacked: everything the manifest asks
};

class PluginLibrary : public QObject {
    Q_OBJECT
public:
    PluginLibrary(PluginApprovals &approvals, QObject *parent = nullptr);
    void openWorkspace(const QString &dir);   // empty for none, or the read-only sample
    QString workspaceDir() const;

    std::vector<PluginEntry> all() const;     // sorted by name
    std::optional<PluginEntry> find(const QString &id) const;
    // The snapshot to serve for a new page load of id, or null when it
    // does not run. Unpacked plugins are read again from their folder here.
    std::shared_ptr<const PluginSnapshot> snapshotForLoad(const QString &id);

    void approve(const QString &id, const std::shared_ptr<const PluginSnapshot> &shown,
                 const QStringList &hosts, const QStringList &permissions);  // no-op if shown is no longer current
    void revoke(const QString &id);
    void forget(const QString &id);           // revoke and drop the secrets (phase 2)
    void reloadUnpacked();                    // after the folders setting changes

signals:
    // Any plugin's state, snapshot or approval changed. Views check
    // whether their plugin is affected.
    void changed();
};
```

- **Watching.** A `QFileSystemWatcher` on `<workspace>/plugins` (created lazily when it appears: also watch the workspace folder for it) and on each unpacked folder. Changes are read after 300 ms of quiet, as `FolderWatcher` does. Files ending in `.mpplugin` only; others are ignored.
- **Reading.** Every `.mpplugin` file is read and checked on the thread pool with `QtConcurrent::run`, and the results applied on the main thread, so a 20 MB archive does not stall the interface. A file whose size and modification time did not change is not read again.
- **States.** Computed in `refresh()` from the snapshots, the unpacked folders and the approvals, by the table in [approval](#approval). An unpacked plugin replaces packaged ones of its id and is never `Duplicate` with them; two unpacked folders with one id are `Duplicate`.
- **The sample workspace and read-only workspaces** have no plugins.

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
  scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
  QWebEngineUrlScheme::registerScheme(scheme);
  ```

  Only `SecureScheme`, so the page is a secure context; not `LocalScheme`, `LocalAccessAllowed`, `CorsEnabled` or `ContentSecurityPolicyIgnored`. Add the call to `main.cpp` before `QApplication app(...)`, and to the `main()` of every test executable that makes plugin pages, through a helper in `tests/support/`.
- `requestStarted`: fail the job with `QWebEngineUrlRequestJob::UrlInvalid` unless the URL's host equals the plugin id and the method is `GET`. Paths are percent-decoded, a leading `/` dropped, and `""` maps to the manifest's `entry`. `_mirante/api.js` and `_mirante/qwebchannel.js` come from `:/plugin-api/api.js` and Qt's `:/qtwebchannel/qwebchannel.js`. Anything else comes from the snapshot that the page loaded with (the view passes it to the handler through the profile, see below), else `UrlNotFound`.
- The reply: a `QBuffer` owned by the job, the MIME type from the extension (`html`, `js`, `mjs`, `css`, `json`, `svg`, `png`, `jpg`, `jpeg`, `gif`, `webp`, `ico`, `woff`, `woff2`, `ttf`, `txt`, `wasm`; else `application/octet-stream`), and the content security policy of [the sandbox](#the-sandbox) as an additional response header. **Verify** that the Qt version in use has `QWebEngineUrlRequestJob::setAdditionalResponseHeaders()`; if not, the scheme handler adds the policy as a `<meta http-equiv="Content-Security-Policy">` at the start of `<head>` of HTML files it serves, and a test covers that.

### PluginProfiles

```cpp
class PluginProfiles : public QObject {
public:
    PluginProfiles(PluginLibrary &library, QObject *parent = nullptr);
    // The profile of a plugin, made on first use: off-the-record, with the
    // plugin's scheme handler and request interceptor installed.
    QWebEngineProfile *profile(const QString &pluginId);
    // Drops every profile, when the workspace changes. Pages must be gone.
    void clear();
};
```

- `new QWebEngineProfile(this)` makes an off-the-record profile. Set its HTTP cache to `NoCache`, its persistent cookies policy to `NoPersistentCookies`, and its user agent to the app's.
- `installUrlSchemeHandler("mirante-plugin", handler)`.
- `setUrlRequestInterceptor(interceptor)`. The interceptor calls `info.block(true)` for every request whose `requestUrl()` scheme is not `mirante-plugin` or whose host is not the plugin id. `data:` and `blob:` URLs do not reach interceptors; the content security policy limits them.
- The snapshot a page serves from: the profile keeps a map from page to snapshot, set by `PluginView` before it loads the page. Since all pages of a plugin load the snapshot current at their load, the handler may serve from the newest snapshot the library gave out for that plugin; the map is needed only to keep an old snapshot alive while an older page still shows it. Simplest correct rule: the handler serves from the snapshot the profile last received from `snapshotForLoad()`, and `PluginView` unloads pages of a plugin whose snapshot changed.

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

- `acceptNavigationRequest` returns true only for `mirante-plugin://<pluginId>/…`. A refused `http` or `https` link clicked by the user (`NavigationTypeLinkClicked`) is not opened: plugins use the API, so links behave the same way everywhere.
- Permissions: connect `permissionRequested(QWebEnginePermission)` and call `deny()` on each. **Verify** the name and form of this signal in the Qt version in use (it replaced `featurePermissionRequested` in Qt 6.8).
- Also deny `fileSystemAccessRequested`, `desktopMediaRequested` and `webAuthUxRequested`, and refuse `registerProtocolHandlerRequested`.
- `javaScriptConsoleMessage` goes to the app's log with the plugin id, for unpacked plugins only.

### Phase 2: PluginNetwork and PluginSecrets

`PluginNetwork` owns a `QNetworkAccessManager` with no cookie jar and no cache, and a queue per plugin. `request(pluginId, granted hosts, method, url, headers, body, responseType, timeout)` returns a `QFuture` or reports through a callback. It sets `QNetworkRequest::RedirectPolicyAttribute` to `ManualRedirectPolicy` and follows redirects itself, at most 5, each checked against the hosts. It reads the answer in chunks and aborts at 10 MB.

`PluginSecrets` wraps QtKeychain jobs. The service name is `Mirante Pages plugins`, and each secret's key is `<workspace id>/<plugin id>/<name>`, using the workspace's `id` from `workspace.mirantepages`, so a moved folder keeps its secrets. An index of names per plugin, without values, is kept in device settings so `forget()` can delete them all.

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
    QStringList viewKeys() const override { return {QStringLiteral("data")}; }
    std::vector<NewItemChoice> newItemChoices() const override;
    ItemView *createView(ItemContext &context) const override;
};
```

`PluginServices` is a struct of pointers that `main.cpp` fills and tests may leave null: `PluginLibrary *library`, `PluginProfiles *profiles`, `PluginNetwork *network`, `PluginSecrets *secrets`. With a null library the kind offers no choices and every view is a "missing" placeholder.

### Changes to the kind interface

Two additions to `ItemKind`, both general:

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

- `EntityActions` (the places that call `kind->newConfig()` for new items, around lines 760 and 2637 at the time of writing) and the `+` menus build their entries from `newItemChoices()` instead of one entry per kind. Web page and Markdown keep the default.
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

- The view is a `QStackedLayout` of a placeholder widget and, when loaded, a `QWebEngineView` with a `PluginPage`.
- `load()`: ask `library.snapshotForLoad(id)`. Null: show the placeholder for the plugin's state, emit `loadFinished()` and stay "loaded" as a light view would, so staged loading moves on. Else make the `PluginPage` in `profiles.profile(id)`, a `QWebChannel` with a `PluginBridge` registered as `"mirante"`, `page->setWebChannel(channel)`, and load `mirante-plugin://<id>/`. Emit `loadFinished()` on the page's `loadFinished`.
- `unload()`: delete the page, the channel and the bridge; keep the placeholder for "unloaded".
- On `library.changed()`: if this plugin's state is no longer `Runs`, or its snapshot's hash differs from the one loaded, unload and show the placeholder for the new state. A plugin that becomes `Runs` while its placeholder shows loads when the tab is shown, as any unloaded tab does.
- The placeholder reuses `ItemPlaceholder`'s look: the plugin's name, the reason, and the buttons. **Approve…** and **Review Change…** open `PluginApprovalDialog`; **Plugins…** opens `PluginsDialog`. They reach the UI through a callback that `PluginServices` carries (`std::function<void(QString pluginId)> showApproval`, `std::function<void()> showPlugins`), filled by `MainWindow`, since `mp_kinds` does not link `mp_ui`.
- The tab menu's Inspect, for unpacked plugins, opens `page->setDevToolsPage()` in a top-level `QWebEngineView` window that the view owns.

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

- `call` checks, in order: the rate (a token bucket of 50 per second, burst 100), that `method` is known in this build, the permission from the library's `granted()` for the plugin, then the arguments. Every refusal is a `reply` with `ok: false`.
- `data.set` calls `ItemContext::updateConfig()` with `data` replaced, after checking its compact size, and remembers the object it wrote, so `configChanged()` can tell its own write from another computer's and only emits `dataChanged` for the latter.
- `openHere` calls `ItemContext::openTemporaryTab()`; `openInBrowser` calls `ItemContext::openInBrowser()`.
- Binary bodies cross the channel as base64, since `QWebChannel` carries JSON.

### api.js

A plain script, no build step, under 200 lines, that:

1. Loads `/_mirante/qwebchannel.js` if `QWebChannel` is not defined, then makes `new QWebChannel(qt.webChannelTransport, …)`.
2. Keeps a map from call id to `{resolve, reject}`, connects `mirante.reply` to settle them, and `mirante.event` to the `data.onChanged` listeners.
3. Defines `window.mirante = { connect }`, where `connect()` resolves once the channel is ready to an object with `info` and the calls of [the API](#the-api). `fetch` converts an `ArrayBuffer` body to base64 and back.
4. Rejects with `Error` objects that carry `code`.

The script is the API's only documentation for plugin authors besides this document, so its calls carry JSDoc comments.

## mp_ui

### PluginsDialog

Opened from Settings (a **Plugins…** button in a new "Plugins" row) and from placeholders. A list with one row per `PluginEntry`: icon, name, id, version, source (file name, or "Unpacked: <folder>"), and state with its reason. Buttons for the selected row: **Approve…** / **Review Change…**, **Revoke**, **Forget Secrets** (phase 2), **Show in Folder**, **Pack…** (unpacked only, enabled when a workspace that can be written is open). Below the list: **Add Unpacked Folder…** and **Remove Unpacked Folder**. It updates on `library.changed()`.

### PluginApprovalDialog

Built from the entry's current snapshot, which it keeps. It shows the plugin's name, id, version and file; the hosts and permissions with check boxes; and for a changed plugin a "Changes since the approved version" section listing version, hosts and permissions added or removed, and file names added, removed and changed, compared with the approval's `files`. **Approve** calls `library.approve()` with the snapshot it shows; if `library.changed()` reports a new snapshot for the id while it is open, it disables Approve and says "The plugin changed while this dialog was open. Close it and review again."

### Other UI points

- `ItemIcons` takes the plugin's manifest icon for `plugin` items without an icon of their own: `PluginLibrary` exposes the decoded icon of a running plugin.
- `DisplayNames` and the switcher show plugin items by title, as other items.
- `MainWindow` opens the workspace's plugins with `library.openWorkspace()` when it opens a workspace, before tabs are restored, and calls `profiles.clear()` after closing all tabs when it leaves one.

## main.cpp

1. `plugins::registerScheme()` before `QApplication`.
2. After `DeviceSettings`: `PluginApprovals approvals(settings); PluginLibrary pluginLibrary(approvals); PluginProfiles pluginProfiles(pluginLibrary);` and, in phase 2, `PluginNetwork` and `PluginSecrets`.
3. `registerKinds(kinds, PluginServices{…})`.
4. Hand the library to `MainWindow` for the dialogs and the workspace changes.

## Documentation to update with the code

- `docs/item-kinds.md`: the `plugin` kind, `newItemChoices()`, and the change to `registerKinds`.
- `docs/data-model.md`: the `plugins/` folder in the file tree, the `plugin` kind's config, and device settings for approvals and unpacked folders.
- `docs/web-views.md`: plugin profiles, the scheme, the sandbox.
- `docs/ui.md`: the Plugins dialog, the approval dialog, the placeholders.
- `docs/architecture.md`: `src/plugins/`, `third_party/miniz/`, the new classes, the new test area.
- A new `docs/plugins.md` for plugin authors, from Part 1's package, manifest and API sections, with a minimal example plugin. This research document then points to it.
- `docs/roadmap.md`: a milestone per phase, with the checks below.
- A changelog fragment per phase in `changelog.d/`.

## Tests

One executable per file, as the repository does. Test data lives in `tests/data/plugins/` as folders; archives are built by the tests with `PluginPacker` or with miniz directly when a test needs a broken one.

| Area | File | Cases |
|---|---|---|
| plugins | `tst_plugin_manifest.cpp` | Every required field missing; each rule's bad value; unknown fields kept; `manifestVersion` 2 refused with its message; `entry` and `icon` must name files; unknown permission refused; hosts with ports, schemes, upper case or wildcards refused. |
| plugins | `tst_plugin_archive.cpp` | A good archive reads; each archive rule broken in its own archive: size, entry count, entry size, total size, method, encryption, `..`, `\`, absolute name, duplicate names, symbolic link, `_mirante/`, files inside one folder, declared size that lies; folder entries skipped; content hash stable across entry order, timestamps and compression level, and different for one changed byte. |
| plugins | `tst_plugin_folder.cpp` | Reads like the archive; hidden files skipped; a link refused; same hash as its packed archive. |
| plugins | `tst_plugin_packer.cpp` | Packing twice gives identical bytes; the result reads back with the folder's hash; a folder that breaks a rule is not packed and the target is untouched. |
| plugins | `tst_plugin_approvals.cpp` | Approve, find, revoke per workspace; two workspaces keep separate approvals; hosts and permissions must be subsets; unpacked folders round-trip. |
| plugins | `tst_plugin_library.cpp` | Each state of the state table; a new file becomes New, then Runs after approval; a changed file becomes Changed and its approval is kept; two files with one id are Duplicate and neither runs; removing one of them makes the other run again; an unpacked plugin wins over a packaged one and needs no approval; a file that is replaced while being read gives the snapshot of the bytes read; `approve()` with a stale snapshot does nothing; non-`.mpplugin` files ignored. |
| core | `tst_device_settings.cpp` | The new approval and unpacked-folder methods. |
| web | `tst_plugin_scheme.cpp` | Serves entry for `/`, files by path, MIME types, `404` for missing files and other plugins' hosts, the API scripts at `/_mirante/`, the policy header or meta tag. Needs a `QApplication` and the scheme registered in the test's `main`. |
| web | `tst_plugin_page.cpp` | A page cannot load an `https` image (the interceptor blocks it, checked with a page that reports `onerror`); cannot navigate away; `window.open` gives `null`; a permission request is denied. |
| kinds | `tst_plugin_kind.cpp` | Choices list running plugins only; config and title of a choice; no address accepted; a null library gives no choices and a placeholder view. |
| kinds | `tst_plugin_view.cpp` | Load shows the page and emits `loadFinished` once; unload drops it; a plugin that stops running unloads and shows its placeholder; `data.set` from the page updates the config through `FakeItemContext`; a config change from outside reaches the page as `dataChanged` and the page's own write does not; `setTitle`, `openInBrowser`, `openHere` reach the context; bad URLs and unknown methods reject with their codes; the rate limit rejects. These use a small plugin in `tests/data/plugins/bridge-probe/` whose page runs the calls and reports results through `document.title` or a `QWebChannel` test object. |
| web (2) | `tst_plugin_network.cpp` | With a local `QTcpServer` speaking HTTPS through a test certificate, or with the request checks tested apart from the network: host check, redirect to another host refused, forbidden headers, size limit, timeout, queueing of 4. |
| web (2) | `tst_plugin_secrets.cpp` | Behind a fake key store interface, so CI needs no key store: names and limits, per workspace and plugin, forget drops all. |
| extension | none | The extension does not change. |

## Checks that end phase 1

Automated: every test above for phase 1 passes on macOS, Windows and Linux in CI.

By hand, on each system, with a plugin made for the check (`tests/data/plugins/hello/`: a page that shows `app.info`, a counter kept in `data`, a field that sets the title, and two links using `openInBrowser` and `openHere`):

- [ ] With the plugin unpacked: it appears in the Plugins dialog as Runs, in the `+` menu, and opens in a tab without approval.
- [ ] The counter survives closing and reopening the tab group and restarting the app.
- [ ] Changing the counter in the task file on another computer, or by editing the file, updates the open page without reloading it.
- [ ] The title follows `setTitle` until the item is renamed.
- [ ] Both links open where they should; a plain `<a href="https://…">` does nothing.
- [ ] Pack writes `plugins/hello.mpplugin`; on a second computer (or a second instance with `--web-data`), the item shows New with **Approve…**, and runs after approval.
- [ ] Changing one file and packing again shows Changed on the second computer, with that file listed in the approval dialog, and the page does not run until approved.
- [ ] Packing the same files again without changes asks for nothing.
- [ ] A copy of the file under another name shows Duplicate on both, and deleting it makes the plugin run again.
- [ ] Inspect opens developer tools for the unpacked plugin only.
- [ ] Unloading by the hidden page limit, and staged loading of a tab group with several plugin tabs, behave as with web pages.

## Decisions this would need

Records to write, as Proposed, before the code:

1. Plugins are web pages in one general `plugin` item kind, and the app has no site-specific code.
2. A plugin is a `.mpplugin` zip file in the workspace's `plugins/` folder, identified by a content hash.
3. Each computer approves each version of a plugin; approvals and secrets are device settings, and secrets are kept in the system's key store.
4. Plugin pages run in an off-the-record profile per plugin, with no network but the API's `fetch`.
5. The plugin API: one `QWebChannel` object with one call method, its error codes and limits.
6. Unpacked plugins for development, without approval on the computer that adds them.
7. `ItemKind::newItemChoices()`, so one kind can offer several entries in the `+` menu.
8. miniz vendored for zip files, and QtKeychain for secrets.
