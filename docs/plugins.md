# Writing plugins

This guide is for people who write plugins for Mirante Pages. A plugin is a web page, made of HTML, JavaScript and CSS, packed in a zip file. Each item of the `plugin` kind shows the plugin's page in a tab, and keeps the plugin's own data for that item in the workspace. The design and its reasons are in the [plugin system research](research/plugin-system.md) and decisions [0067](decisions/0067-plugins-are-pages-in-one-item-kind.md) to [0076](decisions/0076-miniz-and-qtkeychain.md) and [0078](decisions/0078-plugins-are-experimental-and-off-by-default.md).

Plugins are experimental. They are off by default on each computer: turn them on in Settings, in the Plugins group. The API and the rules on this page may change in a later version.

This version is phase 1. A plugin can show a page and keep its own data, but it reaches nothing outside: no network, no secrets.

## The example

`tests/data/plugins/hello/` is a small, complete plugin, and the examples on this page come from it:

```
hello/
  manifest.json
  index.html     the entry: loads /_mirante/api.js, then app.js
  app.js         shows app.info, keeps a counter in data, sets the title, opens links
  style.css
  icon.svg
```

Its `manifest.json`:

```json
{
  "manifestVersion": 1,
  "id": "hello",
  "name": "Hello",
  "version": "1.0.0",
  "updateUrl": "https://example.com/hello/",
  "entry": "index.html",
  "icon": "icon.svg"
}
```

To try it, add the folder as a [debugging folder](#debugging-folders) in the Plugins dialog. Then choose Hello in a tab group's `+` menu.

## The package

A plugin is one zip archive with the extension `.mpplugin`. Its plugin id comes from the manifest, not from the file name. Installing copies the file into the app's own folder, so later changes to the source file do nothing until it is installed again.

### Manifest

`manifest.json` is at the top of the archive, in UTF-8 JSON.

| Field | Required | Rule |
|---|---|---|
| `manifestVersion` | yes | The number `1`. Any other value refuses the plugin with "This plugin is made for a newer Mirante Pages." |
| `id` | yes | Matches `^[a-z0-9][a-z0-9-]{0,63}$`. Never change it once the plugin is used: items name it. |
| `name` | yes | 1 to 80 characters after trimming spaces. |
| `version` | yes | A [version](#versions). |
| `minAppVersion` | no | The oldest Mirante Pages version the plugin works with, as a version. An older app refuses the plugin with "This plugin needs Mirante Pages 1.5.0 or later." |
| `updateUrl` | no | Where to get a new version: an `https` address of at most 2,048 characters. The app never fetches it. It only opens it in the browser, from **Get New Version**. |
| `entry` | yes | The name of a file of the plugin that ends in `.html`. The page loads it first. |
| `icon` | no | The name of a file of the plugin that ends in `.svg` or `.png`, at most 256 KB. The app shows it in the `+` menu, the sidebar and the tabs. |
| `hosts` | no | At most 32 host names, in lower case, with at least one dot, such as `api.example.com`. No ports, schemes, paths or wildcards. For `fetch`, in a later version. |
| `permissions` | no | Values from `fetch` and `secrets`. An unknown value refuses the plugin. Both are accepted in this version, but their calls reject with `unknownMethod`. |

Unknown fields are ignored and kept, so a manifest with newer fields still loads in an older app while its `manifestVersion` is the same.

A refused plugin does not run. The Plugins dialog shows the first rule it breaks, such as "The manifest has no "entry"." or "The manifest's "version" is not valid.".

### Versions

`version` is a [SemVer 2.0.0](https://semver.org) version of at most 64 characters: `MAJOR.MINOR.PATCH`, each a number without leading zeros, then an optional pre-release part, such as `-beta.2`, and optional build metadata, such as `+abc123`.

Versions are compared by SemVer's precedence. A pre-release comes before its release: `1.2.0-beta.2` is older than `1.2.0`. Build metadata is ignored, so `1.2.0+a` and `1.2.0+b` are equal.

The app compares versions in three places:

- **`minAppVersion`**, against the app's own version.
- **The install dialog.** It names what installing does: **Install**, **Update from 1.2.0 to 1.3.0**, **Reinstall 1.3.0** for the same version, or **Downgrade from 1.3.0 to 1.2.0**, which asks again. Reinstalling the same version is allowed, so a plugin can be packed again during development without a new version.
- **The workspace's plugin list.** It keeps the newest version used with the workspace on any computer. A computer with an older version shows a notice when the workspace opens, and a bar above the plugin's tabs. See [the workspace's plugin list](data-model.md#plugins-in-the-workspace).

### Archive rules

The archive is untrusted input. The whole plugin is refused, with the first rule it breaks as the reason, if any of these fails:

| Rule | Limit |
|---|---|
| File size | at most 20 MB |
| Entries | at most 2,000, folders included |
| One entry, unpacked | at most 20 MB |
| All entries, unpacked | at most 100 MB |
| Methods | stored or deflate only; no encryption, no multi-part archives |
| Names | UTF-8, relative, separated by `/`; no `..`, `.` or empty segment; no `\`, no `:`, no control character; no leading `/`; at most 512 bytes; each name only once |
| Links | no symbolic links |
| Reserved | nothing under `_mirante/`: the app serves its own files there |
| Manifest | `manifest.json` at the top. Zip the folder's contents, not the folder: an archive whose files are all inside one folder is refused with "The files are inside a folder; zip the folder's contents instead." |
| Unpacked size | each entry unpacks to the size its header declares |

Folder entries are allowed and skipped. [Pack](#packing) writes archives that follow every rule.

## The page

The app serves the plugin's files from memory at `mirante-plugin://<id>/<path>`. The address `mirante-plugin://<id>/` serves the entry. A path is only the name of a file of the plugin; it never becomes a path on disk.

The page runs in a sandbox. See [plugin pages](web-views.md#plugin-pages) for all of it. What it means for authors:

- **Everything is in the package.** The page cannot load anything from the network: images, scripts, styles and fonts must be files of the plugin. `data:` and `blob:` images and fonts work.
- **No inline scripts.** Every reply carries a content security policy with `script-src 'self'`. Put scripts in files and load them with `<script src="…">`. `eval`, `new Function` and WebAssembly are refused too. Inline styles are allowed.
- **Module scripts work**, as Vite and other tools build them.
- **The page can read its own files** with the browser's `fetch()`, such as `fetch("strings.json")`. See [missing files](#a-missing-file-never-finishes) for a trap.
- **Links do nothing by themselves.** The page cannot leave its plugin, and cannot open windows. A plain `<a href="https://…">` does nothing. Open addresses with [`app.openInBrowser()`](#the-api) or [`app.openHere()`](#the-api).
- **Storage does not last.** Each plugin has a browser profile of its own that keeps nothing on disk: cookies, local storage and IndexedDB are gone when the app quits. Keep lasting state in [`data`](#data-is-untrusted-input).
- **No permissions.** Requests for the camera, microphone, location, notifications, clipboard reading and the like are denied without asking. Downloads are cancelled. Service workers cannot be registered.
- **One profile per plugin.** Two items of the same plugin are two pages, each with its own `data`. They share the plugin's browser profile while the app runs.

### A missing file never finishes

When the page asks for a file the plugin does not have, the browser's `fetch()` resolves with status 404, but the response's body never ends: `response.text()` and `response.json()` wait forever. This is a bug in Qt WebEngine 6.10.3; see [bugs in external libraries](external-bugs.md#qt-webengine-a-failed-scheme-request-gives-fetch-a-body-that-never-ends). Always check `response.ok` before reading the body:

```js
const response = await fetch("strings.json");
if (!response.ok)
  throw new Error(`strings.json: ${response.status}`);
const strings = await response.json();
```

## The API

The page includes the app's script, before its own:

```html
<script src="/_mirante/api.js"></script>
<script src="app.js" defer></script>
```

The script connects to the app and defines `mirante`. Every call returns a promise. A refused or failed call rejects with an `Error` whose `code` is one of the [error codes](#error-codes).

```js
const app = await mirante.connect();
const data = await app.data.get();
await app.data.set({ ...data, filter: "open" });
app.data.onChanged((data) => render(data));   // changed on another computer, or by another tab
await app.setTitle("Open items (4)");
```

| Call | Does |
|---|---|
| `mirante.connect()` | Resolves to the `app` object once the connection to the app is ready. |
| `app.info` | A plain object, not a call: `{pluginId, pluginVersion, savedByVersion, itemId, appVersion, apiVersion: 1}`. `savedByVersion` is the version of the plugin that last saved this item's `data`, or `null`. It is read when the page loads. |
| `app.data.get()` | The item's `data`, or `{}` when it has none. |
| `app.data.set(object)` | Replaces the item's `data`, and records the running version as the one that saved it. It is saved as any change to an item is, after half a second. Over 256 KB as compact JSON: `tooLarge`. When the workspace cannot be changed now, as in the read-only sample workspace: `unavailable`, and nothing changes. |
| `app.data.onChanged(fn)` | Calls `fn(data)` when `data` changes from outside this page: on another computer, or in another tab. It is not called for the page's own `set`. |
| `app.setTitle(text)` | Sets the item's title, at most 200 characters. A new plugin item's title follows the page until the user renames the item; after that the call changes nothing. |
| `app.openInBrowser(url)` | Opens an `http` or `https` address in the browser, as Open in Browser does. Other schemes: `badRequest`. |
| `app.openHere(url)` | Opens an `http` or `https` address in a temporary tab next to this one, in its tab group's login profile. Where there is no tab group: `unavailable`. |

These calls are defined, but reject with `unknownMethod` in this version:

| Call | Planned for |
|---|---|
| `app.fetch(url, options)` | Phase 2: HTTPS requests to the hosts the manifest lists, made by the app. Needs the `fetch` permission. |
| `app.secrets.get(name)`, `.set(name, value)`, `.remove(name)` | Phase 2: values kept in the system's key store on this computer. Needs the `secrets` permission. |
| `app.addItems(target, items)` | Later, if a plugin needs it. |

A page may make at most 50 calls per second, with bursts of up to 100. Calls over the rate reject with `rateLimited`.

### Error codes

| Code | When |
|---|---|
| `badRequest` | A missing or wrongly typed argument, or a bad address or scheme |
| `unknownMethod` | A call this app does not implement |
| `notPermitted` | The manifest does not ask for the call's permission |
| `hostNotAllowed` | `fetch` to a host the manifest does not list (phase 2) |
| `tooLarge` | `data` or another value over its limit |
| `rateLimited` | More than 50 calls per second from one page |
| `network`, `timeout` | `fetch` failed, or took too long (phase 2) |
| `unavailable` | The call cannot work here now, such as `data.set` while the workspace cannot be changed, or `openHere` without a tab group |

### `data` is untrusted input

`data` is synced with the workspace. Anyone who can write to the workspace folder can change it: a person with access to the sync account, a person the folder is shared with, or malware on one of the user's computers. So:

- Never insert values from `data` into the page as HTML. Set them as text, with `textContent`, as `hello/app.js` does.
- Never run values from `data` as code.
- Check the shape of every value before using it. `hello/app.js` checks that `data` is an object and that `count` is a safe integer, and uses 0 otherwise.
- Another computer may run another version of the plugin. A plugin that changes the shape of its `data` should keep a version number inside it, read older shapes, and use `app.info.savedByVersion` to avoid overwriting data that a newer version wrote.

## Debugging folders

A debugging folder is a local folder with a `manifest.json` at its top, used in place of an installed file, as Chrome's "Load unpacked" is. It is for writing a plugin, not for using one.

- **Adding.** In the Plugins dialog, **Add Debugging Folder…** adds one; **Remove Debugging Folder** removes it. The list is kept on this computer only.
- **Read at each load.** The app reads the folder again each time a page of the plugin loads, and when Reload is chosen in the tab's menu, so a change shows after a reload. The same rules and limits as for an archive apply. Names that start with `.` are skipped, and symbolic links are refused.
- **It wins.** When a debugging folder and an installed plugin have the same id, the debugging folder runs on this computer, and the Plugins dialog marks it **Debugging**. Two debugging folders with the same id are a duplicate, and neither runs.
- **Outside every workspace folder.** A folder inside a workspace would let sync change code that runs. The app refuses a debugging folder that is inside the open workspace or a workspace in the recent list, or that is one of them, also when it is reached through a symbolic link. A Windows shortcut (`.lnk`) to a folder is refused: add the folder itself. It checks when the folder is added, when a workspace opens, and before each page load. Such a folder does not run, and its tab says "This plugin's debugging folder is inside a workspace folder."
- **Outside every synced folder.** The app cannot know about other synced folders, such as a Dropbox or iCloud Drive folder that is not a workspace. A debugging folder inside one would run whatever the sync tool writes there. Keep debugging folders out of every synced folder.

### Inspect

The tab's menu of a plugin from a debugging folder has **Inspect**. It opens the page's developer tools in a window. Only plugins from debugging folders have it. Their console messages also go to the app's log, with the plugin's id.

### Packing

**Pack…** in the Plugins dialog writes the selected debugging folder into a `.mpplugin` file that you choose, replacing it after confirmation. It checks the folder by the archive rules first; a folder that breaks one is not packed, and the file is left as it was. Entries are sorted by name, deflated, and given a fixed date, so packing the same files twice gives the same bytes. Hidden files and folders, whose names start with `.`, are left out.

## Installing and updating

- **Install Plugin…** in the Plugins dialog asks for a `.mpplugin` file, reads and checks it, and shows the install dialog: the plugin's name, id, version, the action, its `updateUrl`, and the hosts and permissions it asks for. A file that breaks a rule shows the reason and cannot be installed.
- Installing is the only approval. It grants everything the manifest asks for. Install only plugins you trust: the sandbox protects you from a plugin's mistakes, not from a plugin written to do harm.
- Plugins are installed on each computer. Sync carries no code: only the workspace's list of the plugins it uses, and each item's `data`. To use a new version on several computers, install it on each.
- **Uninstall** removes the installed file. Items that use the plugin keep their `data`, and show "not installed" until it is installed again.

What the user sees is in [the user interface](ui.md#plugins).
