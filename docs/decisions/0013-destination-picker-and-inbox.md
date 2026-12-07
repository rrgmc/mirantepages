# 0013. A destination picker, and an Inbox

- Status: Accepted
- Date: 2026-12-07

## Decision

The popup shows recent destinations and a searchable tree of groups, projects, active tasks and tab groups, from the app. **Send to Inbox** sends without choosing; the Inbox is filed later in the app.

## Alternatives

- **Picker only.** Every save needs a decision at once.
- **Inbox only.** One click, but all filing moves to the app.

## Consequences

- The protocol needs `listDestinations`.
- When the app is closed, Inbox sends wait in the extension until it opens.
