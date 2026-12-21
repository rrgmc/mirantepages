# 0104. Shortcut keys open items, listed on a tab of Favorites

- Status: Proposed
- Date: 2026-12-21

## Context

[Favorites](0059-favorites-as-a-flag-on-items.md) and the switcher get to a page in a few steps. For the handful of pages the user goes to all day, they want one key combination per page, inside the app, and a place that lists which page has which key.

## Decision

An item of a tab group has an optional `shortcut` field, written only when set, in its task's file: one key combination in Qt's portable text, such as `"Ctrl+Alt+J"`, which shows as `⌘⌥J` on macOS. The item dialog has a **Shortcut** row, with a field that records the combination and a button that clears it.

Pressing the combination in any window of the app, also while a page has the focus, opens the item as Favorites does: its tab group shows at its tab, and its row is selected in the sidebar. The main window comes to the front.

The dialog refuses a combination:

- without Ctrl, Alt or Meta (Command, Option or Control on macOS), unless it is a function key, so typing in a page never opens an item;
- that the app uses already, in its menus and windows, or that is the global hotkey;
- that is a standard key of the system, such as copy, paste, undo or find;
- that another item has already, naming that item.

Favorites gets two tabs, **Favorites** and **Shortcuts**. Shortcuts lists every item with a shortcut, sorted by its keys, with the keys, the item's icon and title, and where it lives. Two items with the same keys, which sync from two computers can make, are both listed, marked; the keys open the first in the sidebar's order. `Delete` takes the shortcuts of the selected rows away.

Items of the Inbox, and items whose task or project is in the trash, do not open by their keys and are not listed. A duplicated item has no shortcut.

## Alternatives

- **Keys kept on each computer, in the device settings.** Keyboards differ between computers, but the user wants the same keys everywhere, and Qt's portable text already turns Ctrl into Command on macOS. A field on the item moves, goes to the trash and comes back with Undo together with its item, as the favorite flag does.
- **Ctrl+Shift+1 to 9 for the first nine favorites.** No choice of keys, and the keys would change when the list changes.
- **System-wide hotkeys, as the global hotkey.** The user asked for keys inside the app; system-wide ones would take combinations away from other apps, and registering many of them fails on some systems.
- **Taking the keys from another item that has them.** It would change two items in one edit, without the user seeing the other one. The dialog names the other item instead.

## Consequences

- No migration: older versions of the app keep the field as an unknown field, and do nothing with it.
- The app's own keys cannot be given to an item. A key the app adds later wins over an item's; the item's keys then do nothing until the user picks others.
- On Windows and Linux, Ctrl+Alt is AltGr on some keyboard layouts, which types characters such as `@`. A shortcut of Ctrl+Alt and such a key then takes the character from pages.
