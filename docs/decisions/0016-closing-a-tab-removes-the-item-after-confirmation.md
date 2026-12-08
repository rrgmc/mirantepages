# 0016. Closing a tab removes the item, after confirmation

- Status: Superseded by 0039
- Date: 2026-12-07

## Context

A tab is an item of a saved tab group. Closing it could mean "remove it" or only "hide it for now".

## Decision

Closing an item's tab, with `×`, a middle click or `Ctrl+W`, removes the item from its tab group. A dialog asks first. Holding Shift, with a click on `×`, a middle click or `Ctrl+Shift+W`, removes without asking. After a removal, an Undo bar shows for ten seconds. A temporary tab closes without asking.

## Alternatives

- **Remove with Undo only**, as Chrome does with a saved tab group. Faster, but a slip of the mouse loses an item once the bar is gone.
- **Only unload the page**, and remove with a menu entry. Safe, but tab groups would only grow.

## Consequences

- Removing many tabs quickly needs Shift.
- The Undo bar needs to keep the removed item, with its place, until it closes.
