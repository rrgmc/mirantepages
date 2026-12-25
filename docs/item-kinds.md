# Item kinds

An item kind says what an item holds and how its tab shows it. The app has three kinds: Web page, Markdown and Plugin. Plugin is off by default. Kinds are classes registered in one list inside this repository, so a new kind needs no build options or separate repository. See [decision 0005](decisions/0005-item-kinds-in-an-internal-registry.md).

## The kind interface

Each kind implements `ItemKind` (in `src/kinds/ItemKind.h`):

| Member | Description |
|---|---|
| `id()` | The id stored in the item's `kind`, such as `web`. Never changed once released. |
| `name()`, `icon()` | Shown in the `+` menu and in dialogs |
| `usesProfile()` | Whether the item dialog offers a profile choice |
| `hasMobileVersion()` | Whether the item can show a site's [mobile version](web-views.md#mobile-version), from the item dialog and the tab's menu |
| `hasNewerChrome()` | Whether the item can [report a newer Chrome version](web-views.md#reported-chrome-version), from the item dialog and the tab's menu |
| `hasBrowserOnly()` | Whether the item can [open only in the browser](web-views.md#pages-that-open-only-in-the-browser), from the item dialog and the tab's menu |
| `hasZoom()` | Whether the item keeps a zoom in `config.zoom`, which the tab's menu can reset |
| `hasAutoRefresh()` | Whether the item can [reload on its own](#automatic-reload), from the item dialog |
| `defaultTitle(config)` | A title for a new item, such as the host name of an address |
| `acceptsUrl(url)` | Whether a pasted or dropped address can make an item of this kind |
| `configFromUrl(url)` | The configuration for such an item |
| `newConfig()` | The configuration of a new item made without an address, such as a new Markdown note |
| `newItemChoices()` | The entries the kind adds to the `+` menus, each a `NewItemChoice`. See [new items](#new-items). |
| `createView(ItemContext&)` | Makes the tab's widget, an `ItemView` |
| `viewKeys()` | Config keys the view saves itself. A change to only these keys does not make the view again, as in Mirante's [decision 0081](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0081-views-that-keep-their-own-keys.md). |

A kind with fields of its own for the item dialog, as Mirante's `createEditor()` gives, is left for a later kind; the item dialog knows the address field and, on its Advanced tab, the check boxes of the mobile version, the newer Chrome version and Open only in the browser, and the Reload row.

An `ItemView` (in `src/kinds/ItemView.h`) is the tab's widget. It may give a toolbar, which the tab group view shows under the tab strip on the tab group's tint. It hears `configChanged()` when its view keys change, and `tabListChanged()` after each change to the tab group that shows it. `fillTabMenu(menu)` adds the view's own actions to its tab's context menu; the default adds none, and a plugin from a debugging folder adds Inspect. A view that holds a web page is heavy: it starts unloaded, and has `load()` and `unload()` for [staged loading](ui.md#open-tab-groups) and the [memory policy](web-views.md#memory-policy).

`ItemContext` (in `src/kinds/ItemContext.h`) gives the view what it may use: the item's configuration, `updateConfig()`, the effective profile, `setPageTitle()`, `setPageIcon()`, the line icons, `openInBrowser(urls)`, `openTemporaryTab()` and `openNewWindow()` for links and pages that open new tabs, `canAddLink()` and `addLink()` for Add Link to Tab Group, and `tabList()`, the tabs of the tab group that shows the view, for a plugin's [`app.tabs`](plugins.md#tabs). `canUpdateConfig()` says, without telling the user, whether `updateConfig()` would be written now: it is false while the item's task file cannot be changed, and in a read-only workspace such as the sample. A temporary tab's view has a context too, without an item.

`KindRegistry` holds the kinds, in the order added. `src/kinds/registerKinds.cpp` adds each kind to it at start: web, Markdown, then plugin. It has two forms. `registerKinds(registry, plugins)` takes the `PluginServices` that `main.cpp` makes: the plugin library, the plugin profiles, and callbacks that open the Plugins dialog, Settings, and an address from synced data. `registerKinds(registry)` passes empty services, as tests do; the plugin kind then offers no new items, and its views show placeholders. Adding a kind means writing its class, adding one line there, and adding its tests.

### New items

`newItemChoices()` gives the entries a kind adds to the `+` menus. Each `NewItemChoice` (in `src/kinds/ItemKind.h`) holds the kind's id, the name shown in the menu, an icon (null for the kind's line icon), the new item's config and its title. The default is one entry from `name()`, `newConfig()` and `defaultTitle()`; Web page and Markdown keep it. A kind that returns none is not offered for new items. The plugin kind gives one entry per plugin that runs on this computer. See [decision 0075](decisions/0075-kinds-offer-several-new-item-choices.md).

`NewItemMenu::fill()` (in `src/ui/NewItemMenu.h`) fills the toolbar's New menu, a tab group's `+` button menu and its empty tab strip's menu: one action per choice of every kind, in the registry's order. Focus tab groups list only Web page and Markdown.

## Web page

Id: `web`. Uses a profile.

| Key | Type | Description |
|---|---|---|
| `url` | string | The saved address. `http` or `https` only. |
| `zoom` | number | Optional. The page's zoom factor, written only when not 1. |
| `mobile` | boolean | Optional. Shows the site's [mobile version](web-views.md#mobile-version), written only when true. |
| `newerChrome` | boolean | Optional. Reports a [newer Chrome version](web-views.md#reported-chrome-version) to the site, written only when true. |
| `browserOnly` | boolean | Optional. The item [opens only in the browser](web-views.md#pages-that-open-only-in-the-browser): its tab shows Open in Browser and loads no page. Written only when true. A change makes the view again. |
| `refresh` | number | Optional. [Reloads the page on its own](#automatic-reload) every so many seconds, from 1 to 86400 (a day). Written only when set. |

### Saved address

The item keeps its address as a bookmark does. Following links in the tab, or typing a new address, does not change it. Reopening the tab group starts at the saved address. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).

When the current address differs from the saved one, the [page toolbar](ui.md#the-page-toolbar) shows **Save this page** and **Back to saved**. Save this page asks for confirmation before it replaces the saved address. Addresses that differ only in the fragment (`#…`) count as the same.

An item without a saved address, as a new tab made with `+` is, takes the first address loaded in its tab as its saved address. See [decision 0026](decisions/0026-a-new-tab-is-a-page-without-an-address.md).

### Automatic reload

A web page item can reload its page on its own, for pages that show a status, such as a pipeline or a dashboard.

- The item dialog's **Reload** row, on its Advanced tab, has a check box, **Every**, a number and a unit, seconds or minutes. Checked, it sets `refresh` in seconds; unchecked, it removes the key. It starts at 5 minutes. Seconds that make whole minutes show in minutes.
- Only a loaded page reloads. A page that is not loaded, as one the [memory policy](web-views.md#memory-policy) unloaded, is not loaded for it; the wait starts again when the page loads.
- The wait counts from the end of the page's last load, any load, so following a link or reloading by hand starts it again. It stops while the page loads.
- A frozen page, as in a minimised window or a hidden app, does not reload: it waits another turn, so the reload does not wake it.
- The reload is the page toolbar's Reload: the page stays at its current address, which may differ from the saved one.
- A change in the dialog applies at once, and the wait starts again.

### Title and icon

- A new item takes the page's title when the page loads, and sets `titleFromPage`. Each later load updates the title while `titleFromPage` is set. Renaming the item clears it.
- An item the extension sends with a title keeps it, without `titleFromPage` ([decision 0046](decisions/0046-imported-titles-stay-as-chrome-showed-them.md)).
- An item's [title prefix](data-model.md#item) shows before the title, and changing it does not clear `titleFromPage` ([decision 0103](decisions/0103-a-title-prefix-on-items.md)).
- The page's icon is cached on this computer, in the app's `page-icons` folder of its local data, by the page's address, up to 64 pixels, written about a second after it changes. Its host keeps the icon of its first page, replaced only by its home page's, for pages that never loaded here, since a site such as GitHub shows a page's state in its icon ([decision 0091](decisions/0091-page-icons-cached-per-page.md)). Icons are not synced. A tab without a cached icon shows a generic one until its page loads. The sidebar, the switcher and the Inbox show the cached icon too. An item's own icon, or its host's, comes first, and the setting "Show the pages' own icons" can turn page icons off: see [icons](data-model.md#icons).

### View

A `QWebEngineView` in the item's profile, with the toolbar above it. See [web views](web-views.md).

## Markdown

Id: `markdown`. Uses no profile.

| Key | Type | Description |
|---|---|---|
| `text` | string | The note's Markdown text. Missing when empty. |

The view is the one of Mirante's Notes item, copied:

- An **Edit** and a **Preview** button. The tab opens in Preview when the note has text, else in Edit. `Ctrl+E` switches.
- Edit is a plain text editor with a fixed-width font.
- The text size of Edit and Preview is the system's, unless Markdown text size in [Settings](ui.md#settings) chooses one. It is a setting of this computer, not of the note.
- Preview renders the Markdown. It loads nothing remote. A click on a link opens it in a temporary tab of the same tab group.
- The text is saved 800 ms after the last change, when the editor loses focus, when switching to Preview, when the view closes, and when the window asks for pending edits: before it saves or leaves the workspace, and before a tab closes. `text` is a view key, so a save does not rebuild the view.
- A change from another computer replaces the text only when the view has no unsaved change.

The default title is "Notes".

## Plugin

Id: `plugin`. Uses no login profile: each plugin has a browser profile of its own. The item shows the page of a plugin installed on this computer, or of a debugging folder. Plugins are off by default ([decisions 0078](decisions/0078-plugins-are-experimental-and-off-by-default.md) and [0081](decisions/0081-plugins-are-no-longer-experimental.md)). How to write one is in [writing plugins](plugins.md); the design is in the [plugin system research](research/plugin-system.md) and [decision 0067](decisions/0067-plugins-are-pages-in-one-item-kind.md).

| Key | Type | Description |
|---|---|---|
| `plugin` | string | The plugin's id. |
| `pluginVersion` | string | Optional. The version of the plugin that last saved `data`. Written by the app, never by the page. The page reads it as `app.info.savedByVersion`. |
| `data` | object | Optional. The plugin's own data for this item, written only through the plugin API's `data.set`. At most 256 KB as compact JSON. |

`data` and `pluginVersion` are view keys: the page writes them, and a change from another computer reaches the page as an event, without loading it again.

- **New items.** While plugins are on, the `+` menus list one entry per plugin that runs on this computer, by name and icon, after Web page and Markdown. Choosing one makes an item `{"plugin": "<id>"}` titled with the plugin's name, and adds the plugin to the [workspace's plugin list](data-model.md#plugins-in-the-workspace). While plugins are off, or without a plugin library, the kind offers no entry. Focus tab groups' `+` does not offer plugins yet; a plugin item can still be added to focus from its tab.
- **Addresses.** The kind accepts no pasted or dropped address, and its items have none: Copy Address and Open in Browser behave as for a note.
- **Title.** The plugin's name, else its id. A new item has `titleFromPage` set, so the page's `setTitle` renames it until the user does.
- **Icon.** The item's own icon if it has one, else the running plugin's manifest icon, else the kind's line icon, a puzzle piece.
- **View.** `PluginView`, a heavy view: it starts unloaded and has `load()` and `unload()`, so [staged loading](ui.md#open-tab-groups) and the [memory policy](web-views.md#memory-policy) treat it as a web page. Loaded, it shows the plugin's page in a [plugin profile](web-views.md#plugin-pages), with a `PluginBridge` on a `QWebChannel` for the page's API.
- **Placeholders.** When the plugin does not run, the tab shows a `PluginPlaceholder` instead: the plugin's name, or its id, a line that says why, and at most one button. A view that shows a placeholder counts as loaded, so staged loading moves on, but it holds no page (`ItemView::holdsPage()` is false), so the pool of hidden pages does not count it. The item's config stays unchanged. The first reason that applies is shown:

  | Reason | Text | Button |
  |---|---|---|
  | Plugins are off | "Plugins are turned off in Settings." | **Settings…** |
  | The library is still reading the installed plugins at start | "Loading plugins…" | none |
  | Not installed, and not in the workspace's list | "notes-board is not installed on this computer.", with the plugin's id | **Plugins…** |
  | Not installed, but in the workspace's list | "Notes board is not installed on this computer.", with the list's name | **Get New Version**, when the entry has an `updateUrl` |
  | Refused | The rule the installed file or debugging folder breaks | **Plugins…** |
  | Duplicate | "Two debugging folders have this plugin's id." | **Plugins…** |
  | Inside a workspace | "This plugin's debugging folder is inside a workspace folder." | **Plugins…** |

  When the plugin starts to run, or runs another version, a shown tab loads its page at once, and a hidden one loads when it is shown. When it stops running, the page unloads into the placeholder.
- **The version bar.** When the workspace's list has a newer version of the plugin than the one that runs here, a bar above the page says "This workspace uses version 1.3.0. This computer has 1.2.0." It has **Get New Version** when the plugin has an `updateUrl`, and a close button that hides it until the tab loads again. The page still runs.
- **Tab menu.** For a plugin from a debugging folder, `fillTabMenu()` adds **Inspect**, which opens the page's developer tools in a window.
- Two items of the same plugin are two pages, each with its own `data`. They share the plugin's browser profile.

## Possible later kinds

None of these is planned. They show that the interface is wide enough:

- **Local file**: a PDF, image or text file in the workspace's `files/` folder.
- **Link list**: several addresses with descriptions, as Mirante's Links item.
- **Page snapshot**: a saved copy of a page, readable offline.
