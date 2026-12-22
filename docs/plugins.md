# Writing plugins

This guide is for people who write plugins for Mirante Pages. A plugin is a web page, made of HTML, JavaScript and CSS, packed in a zip file. Each item of the `plugin` kind shows the plugin's page in a tab, and keeps the plugin's own data for that item in the workspace. The design and its reasons are in the [plugin system research](research/plugin-system.md) and decisions [0067](decisions/0067-plugins-are-pages-in-one-item-kind.md) to [0076](decisions/0076-miniz-and-qtkeychain.md) and [0078](decisions/0078-plugins-are-experimental-and-off-by-default.md) to [0081](decisions/0081-plugins-are-no-longer-experimental.md).

Plugins are off by default on each computer: turn them on in Settings, in the Plugins group. A change that would break existing plugins comes with a new `apiVersion` or `manifestVersion`, or, for the [style kit](#the-style-kit), a new file name ([decision 0081](decisions/0081-plugins-are-no-longer-experimental.md)).

This version is phase 2. A plugin can show a page, keep its own data, make HTTPS requests through the app to the hosts its manifest lists, read the titles and addresses of the tabs around it, use the accounts the user keeps in the app, and keep secrets, such as tokens, in the system's key store. Its page itself still reaches nothing outside.

## The example

`tests/data/plugins/hello/` is a small, complete plugin, and the examples on this page come from it:

```
hello/
  manifest.json
  index.html     the entry: loads the style kit and /_mirante/api.js, then app.js
  app.js         shows app.info, keeps a counter in data, sets the title, opens links
  style.css      the few rules the style kit does not draw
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
| `hosts` | no | At most 32 host names, in lower case, with at least one dot, such as `api.example.com`. No ports, schemes, paths or wildcards. The hosts [`fetch`](#fetch) may reach. |
| `permissions` | no | Values from `fetch`, `secrets`, `tabs` and `accounts`. An unknown value refuses the plugin. `fetch` allows [`app.fetch`](#fetch), `secrets` allows [`app.secrets`](#secrets), `tabs` allows [`app.tabs`](#tabs), and `accounts` allows [`app.accounts`](#accounts) and `fetch`'s `account`; without them, those calls reject with `notPermitted`. |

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

| `app.fetch(url, options)` | An HTTPS request to a host the manifest lists, made by the app. Needs the `fetch` permission. See [fetch](#fetch). |
| `app.secrets.get(name)`, `.set(name, value)`, `.remove(name)` | Values kept in the system's key store on this computer, for this plugin and workspace. Needs the `secrets` permission. See [secrets](#secrets). |
| `app.tabs.list()`, `app.tabs.onChanged(fn)` | The tabs of the tab group that shows the page, and their changes. Needs the `tabs` permission. See [tabs](#tabs). |
| `app.accounts.list()`, `.request(host, options)`, `.onChanged(fn)` | The accounts the user keeps in the app for the plugin's hosts, which `fetch` can use. Needs the `accounts` permission. See [accounts](#accounts). |

`app.addItems(target, items)` is defined, but rejects with `unknownMethod` in this version; it may come later, if a plugin needs it.

A page may make at most 50 calls per second, with bursts of up to 100. Calls over the rate reject with `rateLimited`.

### fetch

```js
const res = await app.fetch("https://api.example.com/v1/items?limit=20", {
  method: "GET",                       // GET, HEAD, POST, PUT, PATCH or DELETE
  headers: { Authorization: `Bearer ${token}` },   // an object, or a Headers
  body: undefined,                     // a string, an ArrayBuffer, or a typed array or DataView
  responseType: "json",                // "json", "text" or "arrayBuffer"; default "text"
  timeoutMs: 30000,                    // 1 to 30000; default 30000
  account: undefined,                  // an owner, or true: see accounts
});
// res: { status: 200, headers: { "content-type": "…" }, body: …, url: "https://…" }
```

- **The app makes the request**, not the page, so CORS does not apply. It sends no cookies and keeps none, uses no cache, and sends the plugin pages' user agent unless `User-Agent` is set.
- **Where.** `https` only (else `badRequest`), to a host the manifest lists, compared exactly, on the default port (else `hostNotAllowed`). No user name or password in the address.
- **Redirects** are followed as the browser does, at most 5, each to a listed host over `https`; anywhere else rejects with `hostNotAllowed`. A 303, and a 301 or 302 after `POST`, become a `GET` without a body. `Authorization`, and the header of an [account](#accounts), are dropped when a redirect leads to another host, even a listed one. `res.url` is the final address.
- **Headers** the page cannot set: `Accept-Encoding`, `Connection`, `Content-Length`, `Cookie`, `Expect`, `Host`, `Keep-Alive`, `Origin`, `Referer`, `TE`, `Trailer`, `Transfer-Encoding`, `Upgrade`, and every `Proxy-*` and `Sec-*`: `badRequest`. At most 64 headers, each value at most 8,192 bytes, without line breaks.
- **Bodies.** At most 10 MB sent. A string body without a `Content-Type` gets `text/plain;charset=UTF-8`, and an `ArrayBuffer` gets `application/octet-stream`. `GET` and `HEAD` take no body.
- **Answers.** At most 10 MB, else `tooLarge`. `headers` has names in lower case, and a header given twice is joined with `, `. With `responseType: "json"`, `body` is parsed in the page: an empty body gives `null`, and an answer that is not JSON rejects with `network`. With `"arrayBuffer"`, `body` is an `ArrayBuffer`.
- **An HTTP error is not a rejection**: a 404 resolves with `status: 404`. A failed connection or a certificate error rejects with `network`, and a request that takes longer than `timeoutMs` with `timeout`.
- **At most 4 requests at a time** per plugin, across its tabs; more wait in order, and the 101st waiting rejects with `rateLimited`. The time limit starts when a request stops waiting.

### secrets

```js
await app.secrets.set("token", token);
const token = await app.secrets.get("token");   // the string, or null
await app.secrets.remove("token");
```

- For tokens and keys that only this plugin needs. For a token that other plugins need too, such as one for GitHub or GitLab, use [accounts](#accounts).
- They stay on this computer. They are kept in the system's key store: Keychain on macOS, Credential Manager on Windows, Secret Service or KWallet on Linux. They are never written in the workspace and never synced, so each computer asks for them once.
- **Per workspace and plugin.** Two workspaces can hold two accounts of one service. Two tabs of the plugin in one workspace share them.
- **Limits.** Names have 1 to 64 letters, digits, `_`, `.` or `-` (else `badRequest`), and are not case-sensitive: `Token` and `token` are one secret, on every system, since Windows' key store compares names without case. A value is a string of at most 16,384 bytes in UTF-8, and a plugin keeps at most 32 names per workspace (else `tooLarge`).
- **Without a key store**, as on a Linux desktop without Secret Service or KWallet, the calls reject with `unavailable`. Secrets are never kept in plain text instead.
- **The key store may ask the user**, such as to unlock a Linux keyring, or, on macOS, to let a newly built copy of the app read an item. The calls wait for that answer, and so do the secrets calls of every plugin after them, since they run one at a time. Show the page as waiting, not as failed.
- **They follow the workspace's id**, which is synced. A workspace copied from another, or shared by someone else, with the same id, reaches the same plugin's secrets on this computer.
- The user can remove them with **Forget Secrets…** in the Plugins dialog, or when uninstalling. Uninstalling keeps them unless the user asks otherwise, so installing again finds them.

### accounts

An account is a token for a host that the user enters once in the app, on each computer and for each workspace, and that every plugin with the `accounts` permission can use there. The app adds it to the request; no page can read it. The reasons are in [decision 0106](decisions/0106-plugins-share-accounts-that-the-app-keeps.md).

```js
// The owner's account at this host, here the organization acme's.
const res = await app.fetch("https://api.github.com/repos/acme/site/pulls/12", { account: "acme", responseType: "json" });
// The host's default account.
await app.fetch("https://gitlab.com/api/v4/user", { account: true, responseType: "json" });

const accounts = await app.accounts.list();
// [{ host: "api.github.com", name: "GitHub (work)", owners: ["acme"] }, …]

// For a click on your Connect button: the app's own dialog.
const saved = await app.accounts.request("gitlab.com", {
  owner: "acme",                       // whom it is for; without it, the host's default account
  name: "GitLab",                      // a suggested name
  header: "PRIVATE-TOKEN",             // carries the token alone; without it, "Authorization: Bearer <token>"
  help: "A personal access token with the read_api scope.",   // at most 500 characters
});

const stop = app.accounts.onChanged((accounts) => reload());
```

- **The manifest** needs `accounts` and `fetch` in `permissions`, and the host in `hosts`.
- **Which account.** A host can have several, each for some **owners**: the users, organizations or groups its token is for. `account: "acme"` uses the one that lists `acme`, ignoring case. An owner covers what is below it, as `acme` covers `acme/infra`, and the longest match wins. When none lists it, the host's default account is used, the one without owners. Take the owner from what the page shows, such as the address of a pull request, so one page can use several accounts.
- **No account fits:** `noAccount`, and nothing is sent. Show a button that calls `accounts.request`.
- **A token that expired or may not see something** is not a rejection: the answer has `status: 401`, `403` or `404`. The default account may be the wrong one for an owner nobody listed, so name the owner and offer `accounts.request` again; its dialog can replace the token or add another account.
- **The account sets its header**, so `headers` cannot have it too: `badRequest`.
- **`accounts.request`** resolves with `true` once an account is saved, and `false` when the user cancels. The dialog names the plugin, and the user can change what it suggests. A host the manifest does not list rejects with `hostNotAllowed`. While the page is hidden, or another dialog is open, it rejects with `unavailable`.
- **`accounts.list` and `onChanged`** give only the accounts of the manifest's hosts. `onChanged` also calls `fn` when only a token was replaced.
- **The token may have more rights than the plugin needs**, since plugins share it. Send only the requests the user expects.
- **Without a key store**, or while it asks the user, requests with an account behave as [secrets](#secrets) do.
- **Older apps.** Mirante Pages 1.13.0 and older refuse a manifest that asks for `accounts`. Set `minAppVersion` to a newer version.

### tabs

```js
const { group, tabs } = await app.tabs.list();
// group: { name: "Reviews", focus: false }
// tabs:  [{ itemId: "…", kind: "web", titlePrefix: "REVIEW:", title: "Fix the login", url: "https://…" }, …]

const stop = app.tabs.onChanged(({ group, tabs }) => render(group, tabs));
```

- **Which tabs.** The items of the tab group that shows the page, in tab order, the plugin's own included: its `itemId` is `app.info.itemId`. In a [focus tab group](ui.md#focus), `focus` is `true`, and they are the tabs shown there, whatever tab group they come from. Temporary tabs are left out.
- **`url`** is the item's saved address, not the page the user has gone to since. It is an `http` or `https` address without a user name or password, or `null` for an item without one, such as a note.
- **`title` and `titlePrefix`** are the item's own, and either may be `""`, as may the group's `name`.
- **`onChanged`** calls `fn` with what `list()` would give, when any of it changes, here or on another computer. Several changes at once give one call. It returns a function that stops the calls. The page's own title is part of the list, so `setTitle` can lead to a call too: compare the addresses you use before making requests again.
- **Read only.** A page cannot add, change, move or show a tab through it.
- **Where there is no tab group**, `list()` rejects with `unavailable`.
- **The list is untrusted input**, as [`data`](#data-is-untrusted-input) is: titles come from web pages, and all of it is synced. Show it with `textContent`, and check an address before using it.
- **Older apps.** Mirante Pages 1.13.0 and older refuse a manifest that asks for `tabs`. Set `minAppVersion` to a newer version, so they say which version the plugin needs.

### Error codes

| Code | When |
|---|---|
| `badRequest` | A missing or wrongly typed argument, or a bad address or scheme |
| `unknownMethod` | A call this app does not implement |
| `notPermitted` | The manifest does not ask for the call's permission |
| `noAccount` | `fetch` with an `account` when none fits the host and the owner |
| `hostNotAllowed` | `fetch` or `accounts.request` to a host the manifest does not list, to another port, or a redirect to any of them |
| `tooLarge` | `data`, a secret, a request body or an answer over its limit, or a 33rd secret |
| `rateLimited` | More than 50 calls per second from one page, or more than 100 requests waiting |
| `network`, `timeout` | `fetch` failed, or took longer than its `timeoutMs`; also a `json` answer that is not JSON |
| `unavailable` | The call cannot work here now, such as `data.set` while the workspace cannot be changed, `openHere` or `tabs.list` without a tab group, `accounts.request` while the page is hidden or another dialog is open, or secrets and accounts without a key store |

### `data` is untrusted input

`data` is synced with the workspace. Anyone who can write to the workspace folder can change it: a person with access to the sync account, a person the folder is shared with, or malware on one of the user's computers. So:

- Never insert values from `data` into the page as HTML. Set them as text, with `textContent`, as `hello/app.js` does.
- Never run values from `data` as code.
- Check the shape of every value before using it. `hello/app.js` checks that `data` is an object and that `count` is a safe integer, and uses 0 otherwise.
- Another computer may run another version of the plugin. A plugin that changes the shape of its `data` should keep a version number inside it, read older shapes, and use `app.info.savedByVersion` to avoid overwriting data that a newer version wrote.

## The style kit

The app serves an optional style kit, so a plugin page can look like the rest of the app with no colours of its own ([decision 0080](decisions/0080-a-style-kit-for-plugin-pages.md)). It is two stylesheets under `/_mirante/`. Load either, both or none:

```html
<link rel="stylesheet" href="/_mirante/theme-1.css">
<link rel="stylesheet" href="/_mirante/ui-1.css">
<link rel="stylesheet" href="style.css">   <!-- your own rules, after the kit's -->
```

The number in each name is the kit's version. A change that would break pages written for a version comes as a new name, such as `ui-2.css`, and the app keeps serving the old one.

### theme-1.css: tokens

CSS custom properties, which the app makes from its own palette and font each time the page asks for the file. It also sets `color-scheme`, so scroll bars and the browser's own form controls follow the app.

| Property | Value |
|---|---|
| `--mp-window`, `--mp-window-text` | The window's background and text |
| `--mp-base`, `--mp-alternate-base`, `--mp-text` | The background of fields and lists, its alternate rows, and their text |
| `--mp-secondary-text` | Muted text, such as details and placeholders |
| `--mp-button`, `--mp-button-text` | Push buttons |
| `--mp-highlight`, `--mp-highlighted-text` | The selected row and the current tab, and their text |
| `--mp-link` | Links |
| `--mp-hover`, `--mp-pressed` | The light and strong fills of flat controls, partly transparent, as the app's tool buttons |
| `--mp-sidebar` | The sidebar's grey, a little darker than the window |
| `--mp-separator`, `--mp-field-border` | Lines between parts, and the edges of fields and buttons |
| `--mp-selected-soft` | The softer fill of the sidebar's open row |
| `--mp-problem`, `--mp-problem-text` | The warning bar's amber and its dark text |
| `--mp-font-family`, `--mp-font-size` | The app's font, and its size in CSS pixels |
| `--mp-radius` | The corner radius of buttons, rows and fields: `5px` |
| `--mp-space-1` to `--mp-space-5` | Spacing steps: 4, 8, 12, 16 and 24 pixels |
| `--mp-scheme` | `light` or `dark` |

When the app's palette changes, such as when Appearance in Settings or the system's mode changes, `api.js` loads `theme-1.css` again, so the page follows without reloading. That needs a page that has called `mirante.connect()`; any other page follows when it loads again.

### ui-1.css: components

Classes that draw what the app's own controls draw, using only the tokens. Every class starts with `mp-`, and the kit styles no bare element outside `.mp`, so it does not change what a framework draws.

| Class | What it draws |
|---|---|
| `mp` | The page, on `<body>`: the window's background, text and font. Also makes `hidden` win over the kit's rules. |
| `mp-page`, `mp-content` | A page that fills the tab, with a toolbar at the top and content that scrolls; padded content |
| `mp-toolbar`, `mp-toolbar-title`, `mp-spacer` | A row of tool buttons and a title, with a line under it |
| `mp-tool-button` | A flat button, with a fill under the mouse and a stronger one while pressed or with `aria-pressed="true"`. Holds a 16 by 16 icon drawn in `currentColor`, or a short text. |
| `mp-button`, `mp-button-default` | A push button, and the one Return would press, in the highlight colour |
| `mp-field`, `mp-form-row` | Text fields, selects and text areas; a row of a label, fields and buttons |
| `mp-heading`, `mp-secondary`, `mp-code`, `mp-separator`, `mp-link` | A section heading, muted text, a block of code, a line, a link |
| `mp-list`, `mp-list-sidebar` | A list of rows, on the window's background or the sidebar's grey |
| `mp-row`, `mp-row-icon`, `mp-row-main`, `mp-row-title`, `mp-row-detail`, `mp-row-meta` | A row as the sidebar draws it: a 16 by 16 icon, a title and a line of detail, cut short with an ellipsis, and a muted value on the right. `aria-selected="true"` fills it with the highlight colour; `aria-current="true"` with the open row's softer fill. |
| `mp-dot`, `mp-chip`, `mp-band` | A dot, a pill and a light band in `--mp-tint-colour`, the highlight colour unless set, as the app draws a tab group's colour |
| `mp-problem` | A warning bar: dark text on amber. Hidden while empty. |
| `mp-state`, `mp-state-title`, `mp-state-actions` | A centred message in place of the content: loading, empty, failed, or "connect your account" |
| `mp-spinner` | A small spinner, for a state or a toolbar |

A list of entries from a service, with a toolbar and a loading state:

```html
<body class="mp">
<div class="mp-page">
  <header class="mp-toolbar">
    <span class="mp-toolbar-title">Saved for later</span>
    <button class="mp-tool-button" id="refresh" type="button">Refresh</button>
  </header>
  <p class="mp-problem" id="problem" role="alert"></p>
  <div class="mp-content">
    <div class="mp-state" id="loading">
      <span class="mp-spinner"></span>
      <span class="mp-state-title">Loading…</span>
    </div>
    <ul class="mp-list" id="entries" hidden>
      <li class="mp-row">
        <span class="mp-row-main">
          <span class="mp-row-title">A message</span>
          <span class="mp-row-detail">#channel · Dana</span>
        </span>
        <span class="mp-row-meta">2 h</span>
      </li>
    </ul>
  </div>
</div>
</body>
```

Fill rows from data or answers with `textContent`, never as HTML, as [`data` is untrusted input](#data-is-untrusted-input) says.

## Debugging folders

A debugging folder is a local folder with a `manifest.json` at its top, used in place of an installed file, as Chrome's "Load unpacked" is. It is for writing a plugin, not for using one.

- **Developer mode.** Debugging folders need "Plugin developer mode", in the Plugins group of Settings, off by default ([decision 0079](decisions/0079-plugin-developer-mode.md)), as Chrome's "Load unpacked" needs its Developer mode. While it is off, the Plugins dialog hides **Add Debugging Folder…**, **Remove Debugging Folder** and **Pack…**, and no debugging folder is read: a plugin that is installed runs as installed, and one that is only in a debugging folder is not installed. The list of folders is kept for when the mode is turned on again.

- **Adding.** In the Plugins dialog, **Add Debugging Folder…** adds one; **Remove Debugging Folder** removes it. The list is kept on this computer only.
- **Read at each load.** The app reads the folder again each time a page of the plugin loads, and when Reload is chosen in the tab's menu, so a change shows after a reload. The same rules and limits as for an archive apply. Names that start with `.` are skipped, and symbolic links are refused.
- **It wins.** When a debugging folder and an installed plugin have the same id, the debugging folder runs on this computer, and the Plugins dialog marks it **Debugging**. Two debugging folders with the same id are a duplicate, and neither runs.
- **Outside every workspace folder.** A folder inside a workspace would let sync change code that runs. The app refuses a debugging folder that is inside the open workspace or a workspace in the recent list, or that is one of them, also when it is reached through a symbolic link or, on Windows, a directory junction. A Windows shortcut (`.lnk`) to a folder is refused: add the folder itself. It checks when the folder is added, when a workspace opens, and before each page load. Such a folder does not run, and its tab says "This plugin's debugging folder is inside a workspace folder."
- **Outside every synced folder.** The app cannot know about other synced folders, such as a Dropbox or iCloud Drive folder that is not a workspace. A debugging folder inside one would run whatever the sync tool writes there. Keep debugging folders out of every synced folder.

### Inspect

The tab's menu of a plugin from a debugging folder has **Inspect**. It opens the page's developer tools in a window. Only plugins from debugging folders have it, so only in plugin developer mode. Their console messages also go to the app's log, with the plugin's id.

### Packing

**Pack…** in the Plugins dialog writes the selected debugging folder into a `.mpplugin` file that you choose, replacing it after confirmation. It checks the folder by the archive rules first; a folder that breaks one is not packed, and the file is left as it was. Entries are sorted by name, deflated, and given a fixed date, so packing the same files twice gives the same bytes. Hidden files and folders, whose names start with `.`, are left out.

## Installing and updating

- **Install Plugin…** in the Plugins dialog asks for a `.mpplugin` file, reads and checks it, and shows the install dialog: the plugin's name, id, version, the action, its `updateUrl`, and the hosts and permissions it asks for. A file that breaks a rule shows the reason and cannot be installed.
- Installing is the only approval. It grants everything the manifest asks for. Install only plugins you trust: the sandbox protects you from a plugin's mistakes, not from a plugin written to do harm.
- Plugins are installed on each computer. Sync carries no code: only the workspace's list of the plugins it uses, and each item's `data`. To use a new version on several computers, install it on each.
- **Uninstall** removes the installed file. Items that use the plugin keep their `data`, and show "not installed" until it is installed again. When the plugin keeps secrets on this computer, a check box, off by default, also forgets them.
- **Forget Secrets…** removes a plugin's secrets on this computer, in every workspace. A plugin that is not installed but still has secrets keeps a row in the dialog for it.

What the user sees is in [the user interface](ui.md#plugins).
