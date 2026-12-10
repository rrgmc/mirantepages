# Item kinds

An item kind says what an item holds and how its tab shows it. The first version has two kinds: Web page and Markdown. Kinds are classes registered in one list inside this repository, so a new kind needs no build options or separate repository. See [decision 0005](decisions/0005-item-kinds-in-an-internal-registry.md).

## The kind interface

Each kind implements `ItemKind` (in `src/kinds/ItemKind.h`):

| Member | Description |
|---|---|
| `id()` | The id stored in the item's `kind`, such as `web`. Never changed once released. |
| `name()`, `icon()` | Shown in the `+` menu and in dialogs |
| `usesProfile()` | Whether the item dialog offers a profile choice |
| `hasMobileVersion()` | Whether the item can show a site's [mobile version](web-views.md#mobile-version), from the item dialog and the tab's menu |
| `hasNewerChrome()` | Whether the item can [report a newer Chrome version](web-views.md#reported-chrome-version), from the item dialog and the tab's menu |
| `hasZoom()` | Whether the item keeps a zoom in `config.zoom`, which the tab's menu can reset |
| `hasAutoRefresh()` | Whether the item can [reload on its own](#automatic-reload), from the item dialog |
| `defaultTitle(config)` | A title for a new item, such as the host name of an address |
| `acceptsUrl(url)` | Whether a pasted or dropped address can make an item of this kind |
| `configFromUrl(url)` | The configuration for such an item |
| `newConfig()` | The configuration of a new item made without an address, such as a new Markdown note |
| `createView(ItemContext&)` | Makes the tab's widget, an `ItemView` |
| `viewKeys()` | Config keys the view saves itself. A change to only these keys does not make the view again, as in Mirante's [decision 0081](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0081-views-that-keep-their-own-keys.md). |

A kind with fields of its own for the item dialog, as Mirante's `createEditor()` gives, is left for a later kind; the item dialog knows the address field, the check boxes of the mobile version and the newer Chrome version, and the Reload row.

An `ItemView` (in `src/kinds/ItemView.h`) is the tab's widget. It may give a toolbar, which the tab group view shows under the tab strip on the tab group's tint. It hears `configChanged()` when its view keys change. A view that holds a web page is heavy: it starts unloaded, and has `load()` and `unload()` for [staged loading](ui.md#open-tab-groups) and the [memory policy](web-views.md#memory-policy).

`ItemContext` (in `src/kinds/ItemContext.h`) gives the view what it may use: the item's configuration, `updateConfig()`, the effective profile, `setPageTitle()`, `setPageIcon()`, the line icons, `openInBrowser(urls)`, `openTemporaryTab()` and `openNewWindow()` for links and pages that open new tabs, and `canAddLink()` and `addLink()` for Add Link to Tab Group. A temporary tab's view has a context too, without an item.

`KindRegistry` holds the kinds. `src/kinds/registerKinds.cpp` adds each kind to it at start. Adding a kind means writing its class, adding one line there, and adding its tests.

## Web page

Id: `web`. Uses a profile.

| Key | Type | Description |
|---|---|---|
| `url` | string | The saved address. `http` or `https` only. |
| `zoom` | number | Optional. The page's zoom factor, written only when not 1. |
| `mobile` | boolean | Optional. Shows the site's [mobile version](web-views.md#mobile-version), written only when true. |
| `newerChrome` | boolean | Optional. Reports a [newer Chrome version](web-views.md#reported-chrome-version) to the site, written only when true. |
| `refresh` | number | Optional. [Reloads the page on its own](#automatic-reload) every so many seconds, from 1 to 86400 (a day). Written only when set. |

### Saved address

The item keeps its address as a bookmark does. Following links in the tab, or typing a new address, does not change it. Reopening the tab group starts at the saved address. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).

When the current address differs from the saved one, the [page toolbar](ui.md#the-page-toolbar) shows **Save this page** and **Back to saved**. Addresses that differ only in the fragment (`#…`) count as the same.

An item without a saved address, as a new tab made with `+` is, takes the first address loaded in its tab as its saved address. See [decision 0026](decisions/0026-a-new-tab-is-a-page-without-an-address.md).

### Automatic reload

A web page item can reload its page on its own, for pages that show a status, such as a pipeline or a dashboard.

- The item dialog's **Reload** row has a check box, **Every**, a number and a unit, seconds or minutes. Checked, it sets `refresh` in seconds; unchecked, it removes the key. It starts at 5 minutes. Seconds that make whole minutes show in minutes.
- Only a loaded page reloads. A page that is not loaded, as one the [memory policy](web-views.md#memory-policy) unloaded, is not loaded for it; the wait starts again when the page loads.
- The wait counts from the end of the page's last load, any load, so following a link or reloading by hand starts it again. It stops while the page loads.
- A frozen page, as in a minimised window or a hidden app, does not reload: it waits another turn, so the reload does not wake it.
- The reload is the page toolbar's Reload: the page stays at its current address, which may differ from the saved one.
- A change in the dialog applies at once, and the wait starts again.

### Title and icon

- A new item takes the page's title when the page loads, and sets `titleFromPage`. Each later load updates the title while `titleFromPage` is set. Renaming the item clears it.
- An item the extension sends with a title keeps it, without `titleFromPage` ([decision 0046](decisions/0046-imported-titles-stay-as-chrome-showed-them.md)).
- The page's icon is cached on this computer, in the app's local data folder, by host name, up to 64 pixels, written about a second after it changes. Icons are not synced. A tab without a cached icon shows a generic one until its page loads. The sidebar, the switcher and the Inbox show the cached icon too. An item's own icon, or its host's, comes first, and the setting "Show the pages' own icons" can turn page icons off: see [icons](data-model.md#icons).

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
- Preview renders the Markdown. It loads nothing remote. A click on a link opens it in a temporary tab of the same tab group.
- The text is saved 800 ms after the last change, when the editor loses focus, when switching to Preview, when the view closes, and when the window asks for pending edits: before it saves or leaves the workspace, and before a tab closes. `text` is a view key, so a save does not rebuild the view.
- A change from another computer replaces the text only when the view has no unsaved change.

The default title is "Notes".

## Possible later kinds

None of these is planned. They show that the interface is wide enough:

- **Local file**: a PDF, image or text file in the workspace's `files/` folder.
- **Link list**: several addresses with descriptions, as Mirante's Links item.
- **Page snapshot**: a saved copy of a page, readable offline.
