# 0040. Select several sidebar rows of one kind

- Status: Proposed
- Date: 2026-12-08

## Context

The sidebar acted on one row at a time. Moving five items to another tab group, or five tasks to another project, meant five drags. Sending several pages back to their saved addresses meant opening each tab. The tab strip can already select several tabs ([decision 0037](0037-select-several-tabs-as-in-chrome.md)). The user asked for the same in the sidebar: several selected rows, dragged together, with the commands they share, such as Back to Saved.

## Decision

- **Selecting follows the system's lists.** Ctrl+click (Command+click on macOS) adds a row to the selection or takes it out. Shift+click adds the rows from the last one clicked to the one clicked now, as in Finder.
- **The selected rows are of one kind.** Selecting a row of another kind starts a new selection with that row. A Shift+click range keeps only the rows of the clicked row's kind. The Inbox and the Trash are always selected alone. Collapsing a row takes the rows under it out of the selection.
- **A plain click opens** a tab group or an item, as before. A click with Ctrl or Shift only selects.
- **Dragging takes every selected row** as one drag, in the sidebar's order. When dropped, they all go before the same row, in that order, under the same rules as one row. This replaces 0037's rule that only items move several at a time.
- **Delete, and Backspace on macOS, act on every selected row.** Projects and tasks go to the trash without a question; with Shift they are deleted for good after one question. Groups are deleted after one question. Tab groups and items are removed after one question, unless Shift is held, with one Undo for all of them. `F2` edits the current row only.
- **The menu of a selected row acts on the selection.** The menu of a row outside the selection acts on that row alone, which becomes the selection. The Menu key and Shift+F10 open the menu of the current row. With several rows, the menu holds the commands they share:

  | Rows | Commands |
  |---|---|
  | Groups | Delete N Groups… |
  | Projects | Move to Group ▸, Delete N Projects… |
  | Tasks | State ▸, Delete N Tasks… |
  | Tab groups | Open in Browser, Copy All Addresses, Move to Task…, Remove N Tab Groups… |
  | Items | Reload, Back to Saved, Copy Addresses, Open in Browser, Move to…, Remove N Items… |

- **Items get the tab's page commands in the sidebar too,** for one item or several: Reload and Back to Saved, while one of the items has a page view in an open tab group, and Copy Address or Copy Addresses, and Open in Browser. They act as the same commands do in the tab's menu.
- **The selection survives the tree's rebuild,** by id, as the current row does.

## Alternatives

- **Selections of mixed kinds.** Finder allows them, but here the kinds have different commands, different drop targets and different ways to delete. A drag of a task and an item together would have no place to go. One kind keeps every command and every drop clear.
- **Only one kind per drag, but mixed selections.** The menu would then hold only the commands every kind has, which is almost nothing, and Delete would have to ask in a different way for each kind.
- **Leave Back to Saved in the tab strip only.** The sidebar shows items of every open tab group at once, so it is the one place to reset pages from several tab groups.

## Consequences

- `SidebarModel` writes all the dragged rows in its drag data, with the existing `more` list, and accepts several rows of any kind.
- `Sidebar` reports the selected rows to its menu filler and with `removeRequested()`.
- `SidebarTree` keeps the selection to shown rows of one kind with its own selection model, which drops the other rows before Qt records them, so a later Shift+click cannot bring them back.
- `EntityActions` gains commands on several rows: `fillRowsMenu()`, `removeRows()`, `removeTabGroups()`, `moveTabGroupsTo()`, and reload, Back to Saved, copy and open commands for items. Its Undo puts back several tab groups. It reaches the open page views through a function the window sets.
