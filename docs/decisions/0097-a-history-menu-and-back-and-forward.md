# 0097. A History menu, and Back and Forward through what was shown

- Status: Accepted
- Date: 2026-12-15

## Context

Recent ([decision 0084](0084-recent-changed-and-opened-items.md)) lists the items changed and opened last, but only in its own view in the page area. The user wants those lists in a menu at the top of the window, as browsers have a History menu. The user also wants buttons to go back and forward through the tabs shown, as a web page's Back and Forward go through its addresses.

## Decision

A **History** menu, after View, holds **Back** and **Forward**, then two submenus, **Changed** and **Opened**. Each submenu lists the first 20 items of the same tab of Recent, following the group filter, and ends with **Show All**, which opens Recent at that tab.

**Back** and **Forward** move through what the page area showed: each step is a view and its current item, the same pair the window saves to restore at the next start. The toolbar has a Back and a Forward button after Sidebar. Showing another view, or another tab of the shown tab group, adds a step after the current one and drops the steps after it. A step whose tab group was deleted, or whose task went to the trash, is skipped and dropped. The list holds at most 100 steps, lives only in this run of the app, and starts again with each workspace, from what it restored.

The keys are those of VS Code's Go Back and Go Forward: `Control+-` and `Control+Shift+-` on macOS, `Ctrl+Alt+-` and `Ctrl+Shift+-` elsewhere.

**Switch to Last Tab**, in the same menu, goes between the last two things shown, so the user can look at two tabs in turn without Back moving further each time. Its key is `` Ctrl+` `` (`` Control+` `` on macOS), next to `Tab` and `1`, so the left hand reaches it alone.

## Alternatives

- **Back and Forward through Opened.** Opened keeps each item once, moved first when it shows again, so it cannot go forward, and it leaves out the Inbox, Favorites, Recent and the Trash.
- **`Alt+Left` and `Alt+Right`, or `Command+[` and `Command+]`.** These are a web page's Back and Forward in browsers; a page with the focus would take them, and users expect them to act on the page.
- **Keeping the steps in the settings of the computer.** A step names a view that may be gone at the next start, and browsers do not keep Back across a restart either.
- **Switch to Last Tab as Back.** Back from the second tab reaches the first, but Back again goes further, and Forward is another key.
- **`Ctrl+Tab` for the last tab, as some editors have it.** It already goes to the next tab of the tab group.
- **A History button in the toolbar.** The menu bar holds it already, and the toolbar has little free room.

## Consequences

- Back and Forward reach the Inbox, Favorites, Recent and the Trash as steps, like tab groups.
- A tab group whose item was removed shows another item when Back reaches it; that step then names the item shown.
