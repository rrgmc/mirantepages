# 0003. Tab groups live only in tasks

- Status: Accepted
- Date: 2026-12-07

## Context

Some links belong to a whole project rather than to one task.

## Decision

Only tasks hold tab groups. Links for a whole project go in an ordinary task, such as "Overview", as Mirante does with its items.

## Alternatives

- **Tab groups in tasks and projects.** More flexible, but every list, picker and move would need two kinds of parent.

## Consequences

- One rule for every tab group, so the sidebar, the picker and the protocol stay simple.
