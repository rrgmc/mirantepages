# 0020. No priority and no Focus view

- Status: Accepted
- Date: 2026-12-07

## Context

Mirante gives projects and tasks a priority (Urgent, High, Normal, Low) and lists active tasks by priority in a Focus view.

## Decision

Mirante Pages has neither. Projects, tasks and tab groups keep the user's manual order, and tasks have a state: active, done or archived.

## Alternatives

- **Priority only**, as a marker in the sidebar.
- **Priority and Focus**, as in Mirante.

## Consequences

- Entities have no `priority` field. If one arrives in a file, it is kept like any unknown field, so adding priority later needs no migration of old data.
- Adding priority later needs a new decision.
