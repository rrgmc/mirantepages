# 0058. Favorites are a flag on items, listed like the Inbox

- Status: Proposed
- Date: 2026-12-10

## Context

Some pages are used often but live deep in the tree, such as a team's dashboard in one task of one project. The switcher finds them by name, but the user wants a fixed list of them, near the Inbox, that shows where each one lives and opens it in its tab group.

[Focus tab groups](0056-focus-tab-groups-of-item-references.md) already gather items from anywhere, but they keep their pages loaded and show them as tabs. Favorites are a list to go to a page from, not a place to work in.

## Decision

An item has an optional `favorite` field, written only when true, in its task's file. "Add to Favorites" and "Remove from Favorites" are in the menus of item rows and of tabs.

A **Favorites** row after the Inbox in the sidebar opens a list in the page area, as the Inbox and the Trash do. It lists every favorite item, except those in the trash, in the sidebar's order, with its title, where it lives ("Group › Project › Task › Tab group") and its address. Opening a row shows the item's tab group at its tab, and selects the item's row in the sidebar.

## Alternatives

- **A file of favorite item ids**, as a focus tab group's references. It would keep a manual order, but an id would need cleaning when its item is removed, and two computers adding favorites at once would change the same file. A flag moves, is removed and comes back with Undo together with its item.
- **A Favorites section in the sidebar tree**, with a row per item. It would grow with every favorite and push the groups down; the list in the page area has room for the path and the address.
- **A focus tab group named Favorites.** Its pages would all stay loaded, and an item can be in only one focus tab group.

## Consequences

- No new file kind, and no migration: older versions of the app keep the field as an unknown field.
- The list's order is the sidebar's; it cannot be reordered by hand.
- Items of the Inbox cannot be favorites until they are filed.
