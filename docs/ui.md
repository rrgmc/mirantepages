# User interface

## Main window

```
┌───────────────┬──────────────────────────────────────────────────────────┐
│ Workspace     │ [● Review MR 13500 ×] [● Release 4.2 ×] [● Inbox]        │  open tab groups
│ ▸ Inbox (3)   ├──────────────────────────────────────────────────────────┤
│ ▾ Work        │ [MR !13500 ×] [Jira SW-1234 ×] [Notes ×] [+]             │  items as tabs
│   ▾ backend   ├──────────────────────────────────────────────────────────┤
│     ▾ SW-1234 │ ← → ⟳  gitlab.com/…/merge_requests/13500   ★  ⧉ Browser  │  page toolbar
│       ● Review│                                                          │
│       ● Logs  │                    (the page)                            │
│     ▸ SW-1250 │                                                          │
│ ▸ Personal    │                                                          │
└───────────────┴──────────────────────────────────────────────────────────┘
```

- **Sidebar**, on the left: the workspace name, the Inbox, then groups, projects, tasks and tab groups as a tree. A tab group shows its colour dot and its number of items.
- **Top tab bar**: one tab per [open tab group](#open-tab-groups), with a dot in the tab group's colour. The Inbox can also be open here.
- **Item tab strip**: the items of the current tab group, as tabs, in their order. See [tabs](#tabs).

How these are drawn is in [look](#look).
- **Page area**: the current tab's view. A web page shows a toolbar above it. See [the page toolbar](#the-page-toolbar).

## Sidebar

- Each level can be collapsed. The state is kept on this computer.
- Done and archived tasks are hidden. A filter button shows them, dimmed.
- **Open a tab group**: click it, or select it and press `Enter`. If it is already open, its top tab becomes current.
- **Context menus** create, rename, recolour, move and delete each entity. A task's menu has "New tab group". A tab group's menu has "Open", "Open in Browser", "Copy all addresses" and "Move to task…".
- **Drag and drop** reorders siblings and moves projects, tasks and tab groups to new parents. Dropping an item from a tab strip on a tab group in the sidebar moves the item there.
- **Expanding a tab group** in the sidebar lists its items. Clicking an item opens its tab group and selects that tab.

## Open tab groups

Several tab groups can be open at once, as tabs of the top tab bar. See [decision 0006](decisions/0006-several-open-tab-groups-as-top-tabs.md).

- Opening a tab group adds its top tab after the current one and makes it current.
- **Loading.** The tab that becomes current loads at once. The others load a few at a time after it (three by default), so a group of twenty pages does not start twenty loads at once. Loading stops when the [hidden page limit](web-views.md#memory-policy) is reached; the remaining tabs load when shown. See [decision 0021](decisions/0021-load-all-tabs-a-few-at-a-time.md).
- Closing a top tab closes the tab group: its pages are dropped. Nothing in the workspace changes.
- A top tab can be dragged out to its own window, or moved there with "Move to new window". A window shows one or more open tab groups, with the same layout as the main window but without the sidebar.
- The open tab groups, and the current tab in each, are restored at the next start. Pages load again as described above.
- When a tab group is changed elsewhere, for example by another computer or by the extension, its tab strip updates in place. Open pages keep their state.

## Tabs

Each item of the open tab group is one tab, in the tab group's order.

- The tab shows the page's icon and the item's title. A Markdown tab shows a note icon.
- **Reorder** by dragging. The new order is saved.
- **Move** a tab to another open tab group by dragging it onto that top tab, or to any tab group with "Move to…".
- **Add** with the `+` button or `Ctrl+T`. A web tab starts with the address field focused. "New Markdown note" is in the `+` menu.
- **Paste** an address onto the tab strip, or drop a link from another program, to add a web page item.
- **Close** with `×`, middle click or `Ctrl+W`. This removes the item from the tab group. A dialog asks first: "Remove 'title' from 'tab group'?", with Remove and Cancel. Holding Shift, with a click on `×`, a middle click or `Ctrl+Shift+W`, removes without asking. After a removal, a bar shows "Removed 'title'. Undo" for ten seconds. A temporary tab closes without asking, since it is not saved. See [decision 0016](decisions/0016-closing-a-tab-removes-the-item-after-confirmation.md).
- **Duplicate**, **Rename**, **Copy address** and **Open in Browser** are in the tab's context menu.
- `Ctrl+Tab` and `Ctrl+Shift+Tab` move between tabs. `Ctrl+1` to `Ctrl+9` select a tab.

### Temporary tabs

A page can open a new tab, for example with a link that has `target="_blank"`, or when the user middle-clicks a link.

- The new page opens as a **temporary tab**, right of the tab that opened it. Its title is in italics.
- A temporary tab is not an item, and is not saved. Closing it, or closing its tab group, drops it.
- **Keep** (the pin button on the tab, or `Ctrl+S`) makes it an item at its current position.
- A window that a page opens with a size, such as an OAuth sign-in window, opens in a dialog instead, as in Mirante.

## The page toolbar

A web page tab has a toolbar:

- **Back**, **Forward**, **Reload**.
- **Address**: the page's current address. Typing a new address and pressing `Enter` loads it, but does not change the saved address.
- **Saved address marker.** When the current address differs from the item's [saved address](item-kinds.md#saved-address), the toolbar shows two buttons: **Save this page**, which makes the current address the saved one, and **Back to saved**, which loads the saved address. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).
- **Open in Browser** (`Ctrl+Shift+O`): opens the current address in the browser. See [opening pages in the browser](web-views.md#opening-pages-in-the-browser).
- **Find in page** (`Ctrl+F`) and **zoom** (`Ctrl++`, `Ctrl+-`, `Ctrl+0`) work as in Chrome.

A Markdown tab has an Edit and Preview switch instead. See [Markdown](item-kinds.md#markdown).

## Opening a tab group in the browser

"Open in Browser" on a tab group, in the sidebar or on its top tab, opens all its web page items in the browser. When the extension is connected, they open in a new Chrome tab group with the same name and colour. See [opening pages in the browser](web-views.md#opening-pages-in-the-browser).

## Inbox

- The sidebar's Inbox entry shows the number of entries. Opening it shows a list, not tabs: title, address, the date it arrived, and the Chrome tab group it came from.
- Double-clicking an entry opens it in a temporary preview tab in the Inbox's top tab.
- **File** an entry by dragging it onto a tab group in the sidebar, or with "Move to…" (`M`), which opens the [destination picker](#destination-picker).
- Selecting several entries and choosing "New tab group from selection…" asks for a task and a name. When the entries came from one Chrome tab group, its name is suggested.
- Deleting an entry asks no question and shows an Undo bar.

## Destination picker

"Move to…" opens a dialog to choose a tab group. The extension's popup offers the same choices; see [the popup](browser-extension.md#the-popup).

- A search field at the top filters by group, project, task and tab group names.
- Recent destinations come first.
- The tree below lists active tasks only.
- "New tab group in this task…" is offered on a task.

## Switcher

`Ctrl+K` opens a switcher. It finds tab groups by name, and items by title or address, across the workspace. Choosing a tab group opens it. Choosing an item opens its tab group at that tab.

## Profiles

Profiles > Manage Profiles… lists the profiles, as in Mirante: add, rename, delete, set the default, and "Clear Data…", which removes a profile's logins on this computer. The group dialog, the tab group dialog and the item dialog of a web page each have a profile choice.

## Look

Mirante Pages looks like Mirante. Standard controls, such as buttons, menus, lists and dialogs, keep the platform's own look. A few controls are drawn by the app itself, the same way on every platform, so the app looks calm on macOS as well as on Windows and Linux. The code is Mirante's `AppStyle`, a `QProxyStyle` around the platform style, copied with its rules. No style sheets are used for these controls. See [decision 0022](decisions/0022-mirante-look.md).

- **Tool buttons** outside a toolbar, such as the sidebar buttons and the page toolbar, are flat. A light rounded fill shows when the mouse is over one, and a stronger one while it is pressed or on.
- **Tabs**, in the top tab bar and in the item tab strip, are rounded fills. The current tab is filled with the highlight colour, the same colour as the sidebar's selected row. Its text, icon and close button take the highlighted text colour. The tab under the mouse has a light grey fill. Each bar has its own current tab, so both show one.
- **Top tabs** show a small dot in the tab group's colour before the name, as Chrome's tab groups do. On the current top tab, the dot keeps its colour with a thin light edge, so it still shows on the highlight.
- **Close buttons on tabs** are on the right. They show on the current tab and on the tab under the mouse only.
- **The item tab strip** and the page toolbar sit on a light tint of the tab group's group colour, 12% mixed into the window colour, as Mirante's item cell headers do. The tab group's place in the hierarchy shows without reading.
- **The sidebar** has a light grey background, a little darker than the window, with rounded row shapes, as in macOS sidebars:
  - The selected row is a rounded shape in the highlight colour, inset from the sidebar's edges. It keeps its full colour when the sidebar loses the focus.
  - Groups are headings: bold, a little larger, with the name in a pill of the group's colour, a light tint with a thin edge in a stronger tint.
  - Project rows have a light tint of their group's colour, in the same rounded shape.
  - Tab group rows have a dot in their colour and their number of items, dimmed, on the right.
  - Done and archived tasks, when shown, are dimmed.
- **Icons** are single-colour line drawings, 16 by 16, with a 1.2 pixel stroke in grey (`#4b5563`), as Mirante's. The style redraws them in the highlighted text colour on the current tab. Mirante's icons are copied where they fit, such as back, reload, open in browser, filter, expand and collapse. New ones, such as tab group, Inbox, Markdown, keep and save page, are drawn in the same way. A page's own icon (favicon) is shown in its colours.
- **The warning bar** and the Undo bar have dark text on amber, with no frame.
- **Push buttons** show no focus ring. The default button still shows by its colour.
- **Forms** in dialogs fill the dialog's width and start at its top left on every platform.
- **Dialogs on macOS** are attached to the window they belong to, as child windows, so they stay directly above it. The code is Mirante's `AttachedDialogs`, in `src/platform/`.
- **Light and dark.** Every colour is taken from the palette or mixed into it, so the look works in the system's light and dark modes.

## Settings

Settings… (Mirante Pages > Settings… on macOS) holds this computer's options:

- how many pages load at once when a tab group opens;
- the hidden page limit;
- the browser extension: whether the native messaging host is registered, with Register and Unregister buttons, whether the extension is connected, and **Install the Extension…**, which shows the steps. See [browser extension](browser-extension.md#installing-the-extension).
