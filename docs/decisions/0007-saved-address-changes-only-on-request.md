# 0007. The saved address changes only on request

- Status: Accepted
- Date: 2026-12-07

## Context

Browsing inside a tab moves away from the page the item was made for.

## Decision

A Web page item keeps its address, as a bookmark does. When the current address differs, the toolbar offers **Save this page** and **Back to saved**.

## Alternatives

- **Follow the current page**, as Chrome's saved tab groups do. Items would drift away from what they were saved for.
- **Keep both** a saved and a last address. More state, and two ideas of "the item's address" to explain.

## Consequences

- Reopening a tab group always starts at known pages.
- An unloaded page reloads at its current address while the tab group stays open; only reopening returns to the saved one.
