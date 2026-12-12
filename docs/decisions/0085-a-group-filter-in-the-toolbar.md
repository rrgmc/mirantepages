# 0085. A group filter in the toolbar

- Status: Proposed
- Date: 2026-12-12

## Context

The user keeps unrelated work in separate groups, such as "Work" and "Personal", and wants to see only one of them at a time: the sidebar, the Inbox, Favorites, Recent and what the browser extension adds. Groups hold projects, tasks, tab groups and items, so these belong to one group already. Inbox entries and focus tab groups sit outside the hierarchy and belong to no group.

## Decision

A combo box in the toolbar chooses **All Groups**, the default, or one group. Every view and list asks one `GroupFilter` object what it shows. The filter changes nothing in the workspace. Each workspace keeps its choice in the settings of this computer, as it keeps what it shows.

Inbox entries and focus tab groups gain an optional synced field, `group`: the group chosen when they were made. With one group chosen, only those of that group show. Those made with All Groups, and every one made before this change, have no group and show only with All Groups.

With one group chosen, the extension's `listDestinations` and `findPages` answer for that group only, and its Inbox entries take that group.

Move to Group and the project and task dialogs still list every group, so work can still move between groups.

## Alternatives

- **Inbox entries and focus tab groups always shown.** No new field would be needed, but the Inbox and the Focus section would not be filtered, which the user asked for.
- **Entries without a group shown under every group.** Existing entries would stay in sight, but then the Inbox is not filtered either, and an entry would show under groups it has nothing to do with.
- **Filtering each focus tab group's tabs by their home group.** Focus tab groups would need no field, but a focus tab group would show a part of its tabs, and reordering by dragging would move tabs past hidden ones.
- **The choice synced in the workspace.** Every computer would show the same group, but two computers used for different work would fight over it.

## Consequences

- Inbox entries and focus tab groups gain a synced field. Older versions of the app keep it as an unknown field and show every entry.
- Entries made with All Groups are out of sight while a group is chosen; choosing All Groups shows them.
- Every view that lists groups, entries or focus tab groups has to ask the filter, so a new view must too.
