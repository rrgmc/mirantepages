# 0025. The trash is a list in a top tab

- Status: Proposed
- Date: 2026-12-07

## Context

Projects and tasks go to the trash before they are deleted, as in Mirante ([data model](../data-model.md#trash)). Mirante shows the trash as one of four lists chosen by tabs at the bottom of its sidebar: Projects, Active, Done and Trash. Mirante Pages has no Active and Done lists: its sidebar shows active tasks, and a filter button adds done and archived ones.

## Decision

The trash opens as a top tab, like the Inbox. A **Trash** row after the Inbox in the sidebar opens it, and shows the number of projects and tasks in the trash. The row is shown only while the trash holds something.

The Trash tab lists trashed projects, each with its tasks, then trashed tasks whose project is not trashed, with where each was and when it was trashed. Its buttons are Restore, Delete Permanently… and Empty Trash….

## Alternatives

- **Mirante's sidebar tabs.** Four tabs for two lists would be empty space, and the filter button already covers done tasks.
- **A Trash section at the end of the sidebar tree.** It scrolls out of sight in a long tree, and its rows would need their own drag and open rules.
- **A dialog.** It hides the window while open, and the Inbox already shows that lists open as top tabs.

## Consequences

- The sidebar needs no list switch, and its tree stays the same in every state.
- Deleting a project or task for good happens in the Trash tab, or with Shift in a sidebar menu.
