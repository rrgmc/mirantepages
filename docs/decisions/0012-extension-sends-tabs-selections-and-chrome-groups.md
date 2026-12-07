# 0012. The extension sends the current tab, the selected tabs or a Chrome tab group

- Status: Accepted
- Date: 2026-12-07

## Decision

The popup offers what applies: the current tab, the selected (highlighted) tabs, or the current tab's Chrome tab group. A Chrome tab group arrives with its name and colour. Sending all tabs of a window is not offered.

## Consequences

- The extension needs the `tabs` and `tabGroups` permissions.
- Chrome's tab group colours are used for tab groups in the app, so a group keeps its look both ways.
