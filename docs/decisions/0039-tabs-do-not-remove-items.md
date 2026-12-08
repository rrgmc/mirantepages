# 0039. Tabs have no close button; items are removed in the sidebar only

- Status: Proposed
- Date: 2026-12-08

## Context

[Decision 0016](0016-closing-a-tab-removes-the-item-after-confirmation.md) made closing an item's tab remove the item, after a question. The `×` button sits next to the tab's title, so a slip of the mouse starts a removal. With Shift held, or with a quick answer to the question, the item is gone once the Undo bar closes.

## Decision

The item tab strip has no close button. A middle click, `Ctrl+W` and the tab's menu do not close an item's tab. An item is removed only in the sidebar, with "Remove Item…", which asks first and shows the Undo bar as before. `Ctrl+Shift+W` is gone.

A temporary tab is not saved, so it still closes: with a middle click, `Ctrl+W`, or Close Tab in its menu. The menu of a selection that holds temporary tabs offers Close N Temporary Tabs.

The Inbox's preview tabs keep their close buttons, since closing a preview removes nothing.

## Alternatives

- **Remove only the `×` button**, and keep removal with a middle click, `Ctrl+W` and the menu. Fewer slips, but the tab strip would still remove items.
- **A close button that only unloads the page.** Tabs show every item of the tab group, so a closed tab would have to come back, and the strip would no longer show the tab group as it is.

## Consequences

- Removing an item from an open tab group takes a trip to the sidebar.
- `Ctrl+W` does nothing on an item's tab.
