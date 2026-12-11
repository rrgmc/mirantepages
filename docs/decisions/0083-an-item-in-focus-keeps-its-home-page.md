# 0083. An item in focus keeps its page in its home tab group

- Status: Proposed
- Date: 2026-12-11

## Context

[Decision 0056](0056-focus-tab-groups-of-item-references.md) gives an item one page. Once the item is in a focus tab group, its page moves there. Its tab in its home tab group shows a placeholder, "Open in Focus › Name", with a Show in Focus button.

In use, the user opens the home tab group to work on the task, and finds the item's tab empty. The item looks gone from its place, although it is still there. Working on the task means going to the focus tab group and back.

## Decision

An item in a focus tab group has two pages: one in the focus tab group and one in its home tab group. This supersedes the "One page per item" rule of decision 0056. The rest of decision 0056 stands.

- **The home tab group** shows the item's page in its tab as for any other item. Adding the item to a focus tab group, or removing it, does not touch this page. The placeholder and its Show in Focus button are gone.
- **The focus tab group** makes its own page for the item and loads it. It is always loaded, as decision 0056 says. Removing the item from the focus tab group closes this page.
- **The home page** follows the [hidden page limit](../web-views.md#memory-policy), as every page in a tab group does.
- **Moves without a reload** stay within each kind of view. An item moved to another tab group keeps its home page. An item moved to another focus tab group, as Add to Focus does, keeps its focus page. A page never goes from a tab group to a focus tab group or back.
- **The two pages are separate.** Each has its own history, scroll position and form state. Both use the item's profile, so they share its cookies and logins. A change saved from one, such as a saved address or a title, reaches the item, and so the other tab's title and address.

## Alternatives

- **Keep one page, with the placeholder** (decision 0056). It saves memory, but the item's tab in its home tab group is empty.
- **One page that follows the tab shown.** The page would move to whichever tab is shown, and the other would show the placeholder. It loads once, but the page moves at each switch, and the placeholder still shows when both tabs are seen in turn.

## Consequences

- The item's home tab group looks the same whether or not the item is in focus.
- An item in focus uses the memory of two pages while its home tab group is open. The home page counts towards the hidden page limit, so the limit still bounds it.
- The two pages can show different addresses of the same item.
- `TabArea` owns two `PageOwners`: one for tab groups and one for focus tab groups. `FocusPlaceholder` is removed.
