# 0027. One window per open tab group, and closing a window closes its tab groups

- Status: Superseded by 0038
- Date: 2026-12-07

## Context

A top tab can move to its own window ([ui](../ui.md#open-tab-groups)). Two questions follow: can one tab group be open in two windows at once, and what does closing a detached window do?

## Decision

A tab group is open in at most one window. Opening it from the sidebar makes its tab current in the window that has it, and raises that window; otherwise it opens in the main window. Closing a detached window closes its tab groups, as closing their top tabs would: their pages are dropped, and nothing in the workspace changes. Move to Main Window brings a tab group back with its pages.

## Alternatives

- **Two copies of one tab group**, each with its own pages, as [web views](../web-views.md#views) allowed. It doubles memory for little use, and the sidebar could not say which copy to show.
- **Closing a window puts its tabs back in the main window**, as Mirante's detached dashboards do. With several tab groups per window, the main window would fill with tabs the user meant to close.

## Consequences

- The open tabs that are saved per workspace name each tab group once.
- A user who wants a tab group back in the main window uses Move to Main Window instead of closing the window.
