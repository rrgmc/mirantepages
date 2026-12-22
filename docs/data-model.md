# Data model

This document describes the entities, their fields, and how they are stored in files. It follows Mirante's [data model](https://github.com/rrgmc/mirante-core/blob/master/docs/data-model.md) and [sync](https://github.com/rrgmc/mirante-core/blob/master/docs/sync.md) where they apply.

## Hierarchy

```
Group
└─ Project
   └─ Task
      └─ Tab group
         └─ Item       (web page, Markdown, plugin, ...)

Inbox                  (outside the hierarchy; items not yet filed)
Focus tab group        (outside the hierarchy; references to items)
```

Only tasks hold tab groups, and only tab groups hold items. Links for a whole project go in an ordinary task, such as one named "Overview". See [decision 0003](decisions/0003-tab-groups-only-in-tasks.md).

All ids are UUIDs, created once and never reused.

## Group

| Field | Description |
|---|---|
| `id` | UUID |
| `name` | For example "Work" |
| `order` | Manual position in the sidebar |
| `colour` | Optional. `"#rrggbb"`. Tints the group's projects in the sidebar and the item tab strip of its open tab groups. Without it, a palette colour is chosen by a hash of the id, as in Mirante. |
| `profile` | Optional. The id of the group's default [profile](#profile). |

## Project

| Field | Description |
|---|---|
| `id`, `groupId` | UUIDs |
| `name` | Display name |
| `order` | Manual position among its siblings |
| `trashedAt` | Optional. When the project went to the [trash](#trash), as an ISO 8601 UTC string |

## Task

| Field | Description |
|---|---|
| `id`, `projectId` | UUIDs |
| `title` | Display name |
| `state` | `active`, `done` or `archived` |
| `order` | Manual position among its siblings |
| `colour` | Optional. `"#rrggbb"`. Shown as a small square in the sidebar and the breadcrumb. See [decision 0045](decisions/0045-task-colours-and-any-colour-for-tab-groups.md). |
| `tabGroups` | List of [tab groups](#tab-group), in sidebar order |
| `trashedAt` | Optional. When the task went to the trash |

The sidebar shows active tasks by default, and done and archived ones on request. The extension's picker lists only active tasks.

## Tab group

A tab group is stored inside its task's file. See [decision 0004](decisions/0004-tab-groups-and-items-in-the-task-file.md).

| Field | Description |
|---|---|
| `id` | UUID |
| `name` | For example "Review MR 13500" |
| `colour` | One of Chrome's tab group colours, `grey`, `blue`, `red`, `yellow`, `green`, `pink`, `purple`, `cyan`, `orange`, or any `"#rrggbb"` colour. A tab group sent from Chrome keeps its colour. Opened in Chrome, a `"#rrggbb"` colour becomes the Chrome colour of the nearest hue. See [decision 0045](decisions/0045-task-colours-and-any-colour-for-tab-groups.md). |
| `profile` | Optional. Replaces the group's profile for every item in this tab group. |
| `items` | List of [items](#item), in tab order |

Moving a tab group to another task moves it from one task file to the other. The app writes the new file before it removes the tab group from the old one, so a crash in between leaves a copy, never a loss. If the new file cannot be written, the old one waits. When both files of a move made elsewhere are read together, the app applies the one that gains the tab group first.

## Item

| Field | Description |
|---|---|
| `id` | UUID |
| `kind` | The [item kind](item-kinds.md) id: `web`, `markdown` or `plugin` |
| `title` | Display name, shown on the tab and in the sidebar |
| `titleFromPage` | Optional, written only when true. The title follows the page's own title until the user renames the item. |
| `titlePrefix` | Optional, written only when set. Text shown before the title, with a space, such as `REVIEW`. Changing it leaves `title` and `titleFromPage` alone. See [decision 0103](decisions/0103-a-title-prefix-on-items.md). |
| `config` | Object with the kind's fields, such as `url` for a web page, `text` for Markdown, or `plugin` and `data` for a [plugin](#plugin-items) |
| `profile` | Optional. Replaces the tab group's or group's profile. Offered only for kinds that show web pages. |
| `addedAt` | When the item was created, as an ISO 8601 UTC string |
| `changedAt` | Optional, written only when set. When the item was last changed by hand, as an ISO 8601 UTC string, for [Recent](ui.md#recent). See below. |
| `source` | Optional. `extension` when the browser extension created it. |
| `icon` | Optional. The item's own [icon](#icons): `logo:<slug>` or `image:<file>`. |
| `favorite` | Optional, written only when true. The item is listed in [Favorites](ui.md#favorites). See [decision 0059](decisions/0059-favorites-as-a-flag-on-items.md). |
| `shortcut` | Optional, written only when set. One key combination in Qt's portable text, such as `Ctrl+Alt+J`, that [opens the item](ui.md#item-shortcuts). See [decision 0104](decisions/0104-shortcut-keys-that-open-items.md). |

**Changed time.** The app sets `changedAt` to the current time when an edit on this computer changes the title, `titlePrefix`, `config`, `icon`, `profile` or `kind` of an item of a tab group, or puts the item in another tab group, from another tab group or from the Inbox. It does not set it for a change of `config.zoom` alone, of `favorite` or `shortcut`, of the item's place within its tab group, of a title while `titleFromPage` is set, or of an item while it is in the Inbox. Moving a tab group to another task does not change its items. New items, copies, and items that come back with Undo keep the value they have. A file changed on another computer brings its own `changedAt`, which the app keeps as read. Older versions of the app keep the field as an unknown field, and do not update it. See [decision 0084](decisions/0084-recent-changed-and-opened-items.md).

An item whose kind is not known to this build of the app is shown as a placeholder tab. Its `kind` and `config` are kept unchanged, as Mirante does with items of missing modules.

## Icons

An item shows the first of these that it has. See [decision 0049](decisions/0049-custom-item-icons.md).

1. Its own `icon`.
2. Its host's icon: `hostIcons` in `workspace.mirantepages` is an object from a host name, in lower case, such as `"jira.mycompany.com"`, to an icon. Only web pages have a host. The host must match exactly, ignoring case. A tab uses the address its page shows now; the sidebar, the switcher and the Inbox use the saved address.
3. Its page's icon, when "Show the pages' own icons" is on in [Settings](ui.md#settings): the icon of its loaded page, else the one [cached for its page, or for its host](item-kinds.md#title-and-icon).
4. Its kind's line icon.

An icon is a string:

| Value | Icon |
|---|---|
| `logo:<slug>` | A brand logo of [Simple Icons](https://simpleicons.org), such as `logo:jira`, compiled into the app. |
| `image:<file>` | An image file in the workspace's `icons/` folder, such as `image:3f2a….png`. |

An icon that cannot be drawn, such as an unknown slug, another kind of value, or an image file not synced yet, is skipped and kept as it is.

**Image files.** Choosing an image copies it into `icons/`. Its name is the first 32 hexadecimal digits of the SHA-256 hash of its content, then Qt's name for its format, such as `.png`, `.jpeg` or `.svg`, so the same image chosen twice, or on two computers, makes one file. The app reads any format Qt reads, SVG included, up to 1 MB, both when it copies a file in and when it shows one; a larger or broken file is skipped. Files are never changed or deleted by the app, even when no item uses them any more. The app watches the folder, so an image that arrives through the sync tool shows when it arrives. The sample workspace takes no image files.

## Inbox

The Inbox holds items that the extension, or the user, has not filed yet. Each entry is its own file, so two computers that add to the Inbox at the same time never change the same file.

| Field | Description |
|---|---|
| `id` | UUID |
| `item` | An [item](#item) |
| `suggestedName` | Optional. The name of the Chrome tab group the item came from, if any. |
| `group` | Optional. The id of the group the [group filter](ui.md#group-filter) showed when the entry was made. Missing for an entry made with All Groups, which shows only with All Groups. |

Filing an entry adds its item to a tab group, writes the task file, and then deletes the entry's file.

## Focus tab group

A focus tab group holds references to items of tab groups, to keep them together and loaded. See [decision 0056](decisions/0056-focus-tab-groups-of-item-references.md) and [focus](ui.md#focus). Each one is its own file.

| Field | Description |
|---|---|
| `id` | UUID |
| `name` | For example "Release week" |
| `colour` | As a [tab group](#tab-group)'s colour |
| `order` | Manual position in the Focus section |
| `items` | List of item ids, in tab order |
| `group` | Optional. The id of the group it belongs to for the [group filter](ui.md#group-filter): the group shown when it was made, as for an [Inbox entry](#inbox), until its dialog chooses another. |

- An item is found by its id across every task file. An id that matches no item, or an item of a task in the trash, shows no tab but is kept in the file, so restoring a task, or a task file that arrives later from another computer, brings the tab back. Removing an item in the app drops its id from every focus tab group, in the same change as the removal, so Undo restores both.
- An item is in at most one focus tab group. When two files name the same item, as after changes on two computers, the focus tab group first in order shows it, and the other shows no tab for it. Both files keep the id until the app changes one.
- Deleting a task or project for good, or emptying the trash, drops the ids of its items from every focus tab group. Deleting an Inbox entry drops its item's id, and Undo brings it back.
- Moving an item to another tab group or task keeps its id, so it stays in focus.
- An Inbox entry's item can be referenced: `+` in a focus tab group makes one. Filing the entry keeps the item's id, so its tab stays.


## Profile

A profile is a named set of web logins. The list is kept in `workspace.mirantepages`, under `profiles`, with `defaultProfile` naming one of them. There is always at least one profile.

| Field | Description |
|---|---|
| `id` | A short id, such as `default`, or a UUID |
| `name` | For example "Work" |

**Which profile an item uses.** The first of these that names a profile in the list:

1. the item's `profile`;
2. its tab group's `profile`;
3. its group's `profile`;
4. the workspace's `defaultProfile`.

Logins themselves stay on each computer. See [web views](web-views.md#profiles) and [decision 0008](decisions/0008-profiles-as-in-mirante.md).

## Plugins in the workspace

Plugins are installed on each computer and never synced ([decision 0068](decisions/0068-plugins-installed-on-each-computer.md)). The workspace keeps only a list of the plugins it uses, so a computer can tell, when the workspace opens, which of them it lacks or has in an older version. The list is in `workspace.mirantepages`, under `plugins`:

```json
"plugins": [
  {"id": "notes-board", "name": "Notes board", "version": "1.3.0", "updateUrl": "https://example.com/notes-board/"}
]
```

| Field | Rule |
|---|---|
| `id` | The plugin's id: matches `^[a-z0-9][a-z0-9-]{0,63}$`. Unique in the list. |
| `name` | The plugin's name: a string of 1 to 80 characters after trimming. |
| `version` | The newest version of the plugin used with this workspace on any computer: a string of 1 to 64 characters. The plugins library compares it as a [SemVer version](plugins.md#versions). |
| `updateUrl` | Optional. A string: where to get a new version. |

- **Entries kept as they are.** At most 64 entries are used. An entry that breaks a rule, repeats an id, or comes after the 64th is skipped, and kept unchanged after the usable ones when the file is written, as entries of `profiles` are. Unknown fields of an entry are kept. `plugins` is written only when the list has an entry, usable or not.
- **Who writes it.** The app, never a plugin's page. An entry is **added** when an item of a plugin is made in the workspace and the list has none for it; it takes the running plugin's name, version and `updateUrl`. It is **raised** when this computer runs a newer version than the entry's: when a page of the plugin saves `data`, or when the plugin is installed or updated while the workspace is open. `version` is never lowered. It is **removed** only by hand, with Remove from Workspace in the Plugins dialog. Each change is applied to the list as read at that moment, so a change from another computer is not undone.
- **Not written** while plugins are off, in the sample workspace, in a read-only workspace, or while the workspace file cannot be changed. The item still works.
- **Synced, so untrusted.** The list holds no code. An entry never installs, runs or grants anything. Its names are shown as plain text, and its `updateUrl` opens only when it is `https`, after the app shows its host.

### Plugin items

An item of the `plugin` kind keeps, in its `config`, the plugin's id in `plugin`, the version that last saved its data in `pluginVersion`, and the plugin's own data for that item in `data`, at most 256 KB. See [the plugin kind](item-kinds.md#plugin). `data` is synced with the task file; plugins must treat it as untrusted input ([writing plugins](plugins.md#data-is-untrusted-input)). An item of a plugin that is not installed on this computer keeps its config unchanged.

## Trash

A project or task with a `trashedAt` value is in the trash, as in Mirante. A project in the trash takes its tasks with it. Emptying the trash deletes the files. Tab groups and items do not go to the trash. Removing one asks for confirmation, unless Shift is held, and then shows an Undo bar. See [decision 0016](decisions/0016-closing-a-tab-removes-the-item-after-confirmation.md).

## Files

```
<workspace folder>/
  workspace.mirantepages      id, name, profiles, default profile, host icons, plugins
  groups/<uuid>.json
  projects/<uuid>.json
  tasks/<uuid>.json           the task, its tab groups and their items
  inbox/<uuid>.json           one Inbox entry
  focus/<uuid>.json           one focus tab group
  icons/<hash>.<ext>          an image file chosen as an icon
```

These rules are the same as Mirante's. See [decision 0002](decisions/0002-files-in-a-synced-folder.md).

- **One file per entity.** Two computers rarely change the same file at once. When they do, the sync tool keeps a conflict copy instead of damaging the data.
- **`schemaVersion`.** Every file has one. Older files are migrated when read, and written in the new version only when they change for another reason. A workspace with a file from a newer version of the app is not opened.
- **Unknown fields are kept** when a file is written back, so an older app does not delete what a newer one wrote.
- **Format.** Pretty-printed JSON with sorted keys.
- **Safe writes.** Each change writes the file with `QSaveFile`, which writes a temporary file and renames it. Writes are delayed by 500 ms so a drag does not write many times. Files are written in the order of the changes. A write that fails holds back the writes after it, so the old task file of a move is never written before the new one. They are tried again together.
- **External changes.** `QFileSystemWatcher` watches the folder and its subfolders. A change reloads the changed files after 300 ms of quiet. The app ignores changes to files whose content matches what it last wrote. Once it reads a change made elsewhere to a file, it forgets that content, so the same content written again elsewhere is reloaded too. A pending write of a file changed or removed elsewhere is dropped: the other change wins.
- **Conflict copies.** A file whose name starts with a UUID but is not exactly `<uuid>.json` is a conflict copy. A warning bar offers to keep the current file, use the copy, or compare both.
- **No database.** Sync tools copy a database file whole and can damage it.

## Device settings

Settings that belong to one computer are kept with `QSettings`, outside the workspace:

- the last workspace and the recent list;
- the window's place and size for each monitor setup, and the sidebar width ([decision 0101](decisions/0101-the-window-keeps-a-place-per-monitor-setup.md));
- the shown tab group, the Inbox, Favorites or the Trash, and the tab group's current tab, per workspace;
- the [group filter](ui.md#group-filter)'s group id, per workspace; none for All Groups;
- how many pages load at once when a tab group opens, and the hidden page limit of the [memory policy](web-views.md#memory-policy);
- whether the pages' own icons show, on by default;
- the recent destinations of the destination picker and the extension's picker, per workspace, at most eight.
- whether the user unregistered the extension's native messaging host, so the app does not register it again at start;
- whether plugins are on, `plugins/enabled`, false when missing ([decision 0078](decisions/0078-plugins-are-experimental-and-off-by-default.md));
- whether plugin developer mode is on, `plugins/developerMode`, false when missing ([decision 0079](decisions/0079-plugin-developer-mode.md));
- the plugins' [debugging folders](plugins.md#debugging-folders), `plugins/debugFolders`, a list of absolute paths in the order added;
- the names of the plugins' [secrets](plugins.md#secrets), never their values: `plugins/secretNames/<workspace key>/<plugin id>`, a list of names in the order first set, and `plugins/secretsId`, a UUID made on first use. The workspace key is the workspace's id when it holds only letters, digits, `_` and `-`, else `h-` and 16 hexadecimal digits of its SHA-1, as the folders of web logins use.
- the [accounts](plugins.md#accounts) that plugins share, never their tokens: `plugins/accounts/<workspace key>`, a JSON array of `id`, `name`, `host`, `owners` and `header`.

The values of plugin secrets are in the system's key store, under the service "Mirante Pages plugins", each with the key `<secrets id>/<workspace key>/<plugin id>/<name>`. The secrets id ties them to the settings file that indexes them, so a second instance started with its own `--settings` file has secrets of its own, as a second computer would.

Web logins and the page cache are kept in the app's local data folder, under `profiles/<workspace id>/p-<profile id>`, never in the workspace.

Installed plugins are kept beside them, in `profiles/plugins.d` of the app's local data folder, one file per plugin named `<plugin id>.mpplugin`. Only the app writes there: installing copies the chosen file's bytes, as read and checked, through `QSaveFile`, and the folder is made with the first install. A file whose name is not its manifest's id followed by `.mpplugin` is refused. The `profiles` folder is the web data folder: a second instance started with `--web-data <folder>` keeps its plugins in `<folder>/plugins.d`, as a second computer would. A workspace id never holds a `.`, so `plugins.d` cannot collide with a workspace's folder of profiles. See [web views](web-views.md#plugin-pages).
