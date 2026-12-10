# 0038. One tab group shown at a time, with a breadcrumb

- Status: Proposed
- Date: 2026-12-08

## Context

[Decision 0006](0006-several-open-tab-groups-as-top-tabs.md) made each open tab group a tab of a top tab bar. Every tab group opened from the sidebar added a top tab, so the bar filled with the tab groups the user had visited, and the user had to close them by hand. The tab group being worked on was one tab among many, and its place in the hierarchy showed only in a tooltip. The user asked for no such history at the top, and a breadcrumb that shows the current tab group instead.

## Decision

The main window shows one tab group at a time, or the Inbox or the Trash. A breadcrumb above the item tabs shows its group, project and task, then the tab group's name with its colour dot, such as "Work › Backend › Release 2.4 › Review". The top tab bar is gone.

- Opening a tab group shows it. The tab groups shown before stay loaded out of sight, so showing one again keeps its pages. The hidden page limit unloads their pages as it does for any hidden page.
- A click on the group, project or task in the breadcrumb selects its row in the sidebar. A click on the last segment selects the tab group's row too; at first it opened the menu, which the user found surprising. A right click on the breadcrumb opens its menu: Show in Sidebar, Open in Browser, Copy All Addresses, Edit Tab Group… and Close. Close drops the tab group's pages; the empty state shows.
- Detached windows are gone, with Move to New Window and Move to Main Window. This supersedes [decision 0027](0027-detached-windows-close-their-tab-groups.md).
- Only the shown tab group, the Inbox or the Trash, is saved per workspace and comes back at the next start, with the tab group's current item. Settings saved before keep their keys; only the main window's current tab group and its item are read.

## Alternatives

- **Keep the top tab bar, and replace the current top tab when opening from the sidebar.** Fewer tabs, but the bar still shows a history the user did not ask for, and the hierarchy still hides in a tooltip.
- **Close the shown tab group when another opens.** Simplest, but going back to a tab group reloads every page, which decision 0006 set out to avoid.
- **Keep detached windows, each showing one tab group with its own breadcrumb.** More code to keep for a feature the user did not ask to keep.

## Consequences

- The window shows where the current tab group lives without reading a tooltip.
- There is no list of the tab groups that stay loaded. The sidebar, the switcher (`Ctrl+K`) and the extension show them again.
- An item can no longer be dropped on a top tab to move it to another open tab group. The sidebar and "Move to…" still move it.
- Tab groups shown earlier keep their views until the workspace changes or the user closes them. Their pages unload under the hidden page limit, but the views themselves stay.
