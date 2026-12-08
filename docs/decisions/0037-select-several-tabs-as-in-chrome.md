# 0037. Select several tabs, as in Chrome

- Status: Proposed
- Date: 2026-12-08

## Context

The item tab strip acted on one tab at a time. Moving five pages to another tab group meant five drags or five "Move to…" pickers, and sending a tab group's pages back to their saved addresses meant visiting each tab. The user asked to select several tabs, to drag them together, and to run common commands, such as Back to saved, on all of them.

## Decision

- **Selecting follows Chrome.** Ctrl+click (Command+click on macOS) adds a tab to the selection or takes it out; Shift+click selects the tabs from the last one clicked; Ctrl+Shift+click adds that range. The tab clicked into the selection becomes current. The current tab is always selected, and any other change of the current tab, by a plain click, a key or the app, selects it alone.
- **A press on a selected tab keeps the selection,** so the selected tabs can be dragged. A click without a drag then selects that tab alone.
- **Dragging along the strip** moves the selected items together: they go, in their order, before the first other item right of where the pressed tab is let go. Temporary tabs among them stay where they are, as they do when dragged alone.
- **Dragging out of the strip** takes the selected items as one drag. The sidebar row drag data carries the other ids in a `more` list, so a drop on a sidebar tab group or a top tab moves them all, in their order. Only items move several at a time.
- **The tab menu acts on the selection** when the tab clicked is one of the selected tabs, else on that tab alone. With several, it holds Reload, Back to Saved, Copy Addresses, Open in Browser, Move to… and Close N Tabs; one picker serves all the items, and one question and one Undo all the removals. Reload and Back to Saved are also in the menu of one web page tab.
- **Ctrl+W closes the selected tabs.** The `×` of a tab closes that tab alone.
- **Back to Saved on an unloaded page** does not load it; the page loads its saved address when shown.

## Alternatives

- **Checkboxes or a selection mode.** More visible, but foreign to a tab strip, and slower than the keys every browser uses.
- **A new drag format for several items.** The sidebar and the top tabs read the row format already; a `more` list keeps one format and lets an older reader still take the first item.
- **Move the selected tabs during the drag.** QTabBar moves one tab; moving the others along would mean drawing the strip's drag ourselves. They join the dragged tab when it is let go.

## Consequences

- `EntityActions` gains `removeItems()` and `moveItemsTo()`, and its Undo puts back several items.
- `ItemView` gains `isAwayFromSaved()`, `backToSaved()` and `reload()`, which only `WebView` implements.
