# 0048. Temporary tabs go after the items, behind a separator

- Status: Proposed
- Date: 2026-12-08

## Context

A [temporary tab](../ui.md#temporary-tabs) opened right of the tab that opened it. Temporary tabs were mixed in with the items' tabs, so it was hard to see which tabs were saved and which would be lost when closed. Mirante keeps its Focus and preview slots apart from the tabs, after a thin separator ([Mirante's decision 0048](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0048-focus-and-preview-slots.md)). The user asked for the same here.

## Decision

- The tab strip shows the items' tabs first, in the items' order, then the temporary tabs. A thin vertical line before the first temporary tab separates them.
- A new temporary tab opens at the end of the strip. Temporary tabs keep the order they opened in, and the user can drag them among themselves. A temporary tab let go among the items goes back after them. An item's tab let go among the temporary tabs goes last of the items.
- Each temporary tab remembers the item whose page opened it, directly or through other temporary tabs. **Keep** puts the new item right of that item. If that item was removed, the item goes right of the item that was left of it; with none, at the end of the items. Add Link to Tab Group from a temporary tab places its item the same way.
- Closing the current temporary tab selects the next temporary tab, else the one before it, else the item that opened it.
- It is one tab strip, so selection, `Ctrl+Tab`, drags and the menus work as before.

## Alternatives

- **A second tab bar on the right, as Mirante's slots.** Temporary tabs would always stay in view, but selection, `Ctrl+Tab`, drags and the tab menus would have to work across two bars. One strip keeps all of that.
- **Keep the temporary tab where it is, at the end of the items.** The tab would move the least, but the item would land far from the page it came from.

## Consequences

- With many tabs, temporary tabs can scroll out of view, as any tab can.
- The tab strip measures the first temporary tab again when the separator moves to another tab, since `QTabBar` keeps tab widths when tabs move.
