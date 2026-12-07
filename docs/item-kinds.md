# Item kinds

An item kind says what an item holds and how its tab shows it. The first version has two kinds: Web page and Markdown. Kinds are classes registered in one list inside this repository, so a new kind needs no build options or separate repository. See [decision 0005](decisions/0005-item-kinds-in-an-internal-registry.md).

## The kind interface

Each kind implements `ItemKind` (in `src/kinds/ItemKind.h`):

| Member | Description |
|---|---|
| `id()` | The id stored in the item's `kind`, such as `web`. Never changed once released. |
| `name()`, `icon()` | Shown in the `+` menu and in dialogs |
| `usesProfile()` | Whether the item dialog offers a profile choice |
| `defaultTitle(config)` | A title for a new item, such as the host name of an address |
| `acceptsUrl(url)` | Whether a pasted or dropped address can make an item of this kind |
| `configFromUrl(url)` | The configuration for such an item |
| `newConfig()` | The configuration of a new item made without an address, such as a new Markdown note |
| `createView(ItemContext&)` | Makes the tab's widget |
| `createEditor(...)` | Optional. Extra fields for the item dialog |
| `viewKeys()` | Config keys the view saves itself. A change to only these keys does not make the view again, as in Mirante's [decision 0081](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0081-views-that-keep-their-own-keys.md). |

`ItemContext` gives the view what it may use: the item's configuration, `updateConfig()`, `onConfigChanged()`, the effective profile, `setTitle()`, `setIcon()`, and `openInBrowser(urls)`.

`KindRegistry` holds the kinds. `src/kinds/registerKinds.cpp` adds each kind to it at start. Adding a kind means writing its class, adding one line there, and adding its tests.

## Web page

Id: `web`. Uses a profile.

| Key | Type | Description |
|---|---|---|
| `url` | string | The saved address. `http` or `https` only. |
| `zoom` | number | Optional. The page's zoom factor, written only when not 1. |

### Saved address

The item keeps its address as a bookmark does. Following links in the tab, or typing a new address, does not change it. Reopening the tab group starts at the saved address. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).

When the current address differs from the saved one, the [page toolbar](ui.md#the-page-toolbar) shows **Save this page** and **Back to saved**. Addresses that differ only in the fragment (`#…`) count as the same.

### Title and icon

- A new item takes the page's title when the page loads, and sets `titleFromPage`. Each later load updates the title while `titleFromPage` is set. Renaming the item clears it.
- The page's icon is cached on this computer, in the app's local data folder, by host name. Icons are not synced. A tab without a cached icon shows a generic one until its page loads.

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
- The text is saved 800 ms after the last change, when the editor loses focus, when switching to Preview, and when the view closes. `text` is a view key, so a save does not rebuild the view.
- A change from another computer replaces the text only when the view has no unsaved change.

The default title is "Notes".

## Possible later kinds

None of these is planned. They show that the interface is wide enough:

- **Local file**: a PDF, image or text file in the workspace's `files/` folder.
- **Link list**: several addresses with descriptions, as Mirante's Links item.
- **Page snapshot**: a saved copy of a page, readable offline.
