# Item shortcuts and title prefix: code plan

Two item fields the user asked for together: a title prefix, such as "REVIEW", that does not stop the title following its page ([decision 0103](../decisions/0103-a-title-prefix-on-items.md)), and keys that open an item from any window, listed on a new tab of Favorites ([decision 0104](../decisions/0104-shortcut-keys-that-open-items.md)). The checks by hand are in [item-shortcuts-and-title-prefix-checks.md](item-shortcuts-and-title-prefix-checks.md).

## Data

- `Item` gains `titlePrefix` and `shortcut`, both strings written only when set. `shortcut` holds one combination in `QKeySequence::PortableText`.
- `edits::changesContent()` counts a change of `titlePrefix`, not of `shortcut`, so Recent lists a prefix change and the Changed time is set.

## Title prefix

- `displaynames::itemTitle()` returns the trimmed prefix, a space and the title (or its fallback). Every view that names an item already calls it: tabs, the sidebar and its tooltip, the switcher, the Inbox list, Favorites, Recent, the Trash, the duplicates window and the Undo bar's texts. The switcher's search sees the prefix through it.
- `ItemDialog` has a **Title prefix** row under Title (`titlePrefix` line edit). `value()` stores it trimmed; it does not touch `title` or `titleFromPage`.
- `EntityActions::editItem()` copies `titlePrefix` over the item as it is now when the dialog changed it.

## Item shortcuts

### New: `src/ui/ItemShortcuts.h` and `.cpp`

- `itemshortcuts::keysOf(item)`, `stored(keys)`, `shown(keys)`: read the field, write it, and show it as menus do on this system.
- `itemshortcuts::refusal(keys)`: why keys cannot be an item's on their own: not one combination, no Ctrl, Alt or Meta unless a function key, or one of a list of `QKeySequence::StandardKey` bindings (copy, paste, undo, find, save, close, zoom and the like).
- `itemshortcuts::entries(model, kinds)`: every item of a tab group with valid keys, skipping trashed tasks and projects, of every group, sorted by `shown()` with a numeric `QCollator`, then in the sidebar's order; `shared` marks keys two items have. `allKeys()` and `itemsWith()` give the distinct keys and the items with given keys.
- `ItemShortcutKeys`: one `QShortcut` per distinct keys, child of the main window, named `itemShortcut`, with `Qt::ApplicationShortcut`. It follows the model's signals, skips keys `setAppUses()` says the app has, and on a press emits `openRequested(tabGroupId, itemId)` for the first item with the keys. `refresh()` is public for a change of the app's keys.

### Changed

- `ItemDialog::setShortcutCheck(usedBy)` adds the **Shortcut** row: a `QKeySequenceEdit` of one combination with a clear button. An event filter sends Return, Enter and Escape alone to the dialog. `accept()` refuses changed keys that `refusal()` or `usedBy` names, with the line; the keys the item opened with are kept as they are.
- `EntityActions::setAppKeys(usedBy)` says what of the app uses keys. `newItem()` and `editItem()` (not for Inbox items) give the dialog a check that names the app's user, else another item with the keys. `editItem()` copies a changed `shortcut`. `duplicateItem()` clears it. `removeShortcuts(ids)` and `fillShortcutsMenu()` serve the Shortcuts tab.
- `MainWindow`: `appKeyUser(keys)` names the global hotkey, else the `iconText()` of a `QAction` of the window with the keys, else any other `QShortcut`. After `buildMenus()`, it makes `ItemShortcutKeys`, passes `appKeyUser` to it and to `EntityActions`, and opens the item with `bringToFront()`, `openTabGroup()` and `Sidebar::reveal()`. Settings refreshes the keys after the global hotkey changes.
- `FavoritesView` puts its list on a **Favorites** tab, and adds a **Shortcuts** tab (`shortcutsList`): Shortcut, Title with the icon, and Where; dimmed rows for closed tasks; "(shared)" after keys two items have. Enter and double-click open; Delete removes the shortcuts; the menu holds Open, Show in Sidebar, then `fillShortcutsMenu()`. `selectedIds()`, `select()` and `open()` act on the tab shown, so Show Selected in Sidebar follows it.

## Tests

- `tst_entities`: both fields read, written and left out when empty.
- `tst_edits`: a prefix counts for Recent, a shortcut does not.
- `tst_display_names`: the prefix before the title and before the fallback, trimmed.
- `tst_dialogs`: the prefix row keeps `titleFromPage`; the Shortcut row shows only with a check, refuses keys without a modifier, with Shift alone, standard keys and taken keys, accepts a function key, and keeps the keys the item opened with.
- `tst_favorites_view`: `entries()` order, trash and Inbox left out, shared keys; `refusal()` and `keysOf()`; the Shortcuts tab's columns, selection, opening and Delete; the prefix in both lists; `ItemShortcutKeys` presses, model changes and app keys; `removeShortcuts()` and its menu; a duplicate has no keys.
