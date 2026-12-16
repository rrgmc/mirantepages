# 0100. A window lists duplicate pages

- Status: Proposed
- Date: 2026-12-16

## Context

A page can be saved more than once: in two tab groups, twice in one tab group, or in a tab group and again in the Inbox. [Decision 0061](0061-the-popup-says-where-pages-are-saved.md), [decision 0098](0098-show-a-saved-page-in-the-app.md) and [decision 0099](0099-add-to-says-where-links-are-saved.md) warn before a page is saved again, but copies made before them, on another computer, or on purpose and no longer needed, stay. The user wants to find them all at once and remove the extra copies.

## Decision

- **File > Find Duplicate Pages…** opens a window, Duplicate Pages, that does not block the main window. A second use brings the same window to the front.
- **What counts.** Web page items of tab groups, of active and closed tasks, and of the Inbox. Two items are copies when their saved addresses are the same page by the rule of decision 0061 (`samepage::key()`). Tasks and projects in the trash are left out. Focus tab groups hold references, not copies, so they add none. The [group filter](../ui.md#group-filter) applies, as in other views: with one group chosen, only its tab groups and Inbox entries count.
- **The list** has one row per set of copies, with the first copy's title and the number of copies, such as "Grafana (3 copies)", and under it one row per copy: its title, where it is ("Work › backend › SW-1234 › Logs" or "Inbox") and its address. Sets come in the order of their first copy; copies in the sidebar's order, then the Inbox's. Copies in done and archived tasks are dimmed. The list follows changes to the workspace and to the group filter at once.
- **Go To**, a double-click or `Enter` on a copy shows it: a tab group at the copy's tab, with its row selected in the sidebar, or the Inbox with the entry selected. The window stays open.
- **Remove** (`Delete`, and `Backspace` on macOS) removes the selected copies. **Keep Only This** removes the other copies of the selected copy's set. Both use the app's removal: one question naming what goes, unless `Shift` is held, then the Undo bar of the main window, whose Undo brings back items and Inbox entries together. Items do not go to the trash, which holds only projects and tasks.
- The window keeps nothing of its own: the sets are found again from the model each time.

## Alternatives

- **A view in the page area, like Favorites.** Going to a copy would hide the list, and the user would come back to it for each set. A window beside the main window keeps the list in sight while copies show.
- **Removing duplicates at once, keeping the first copy.** Which copy to keep depends on the tab group it is in; the user chooses.
- **Merging copies into one item.** Copies may differ in title, profile or icon, and merging would have to pick for each; removing is simpler and can be undone.
- **Counting items of plugins and notes.** Only web pages have addresses to compare.

## Consequences

- `EntityActions` gets one removal for items and Inbox entries together, so one Undo brings back both.
- The search walks every item each time the workspace changes while the window is open. Workspaces hold a few thousand items at most, so this is fast enough.
- The window is closed and made again when another workspace opens, so it never shows the copies of the workspace left.
