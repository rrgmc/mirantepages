# 0019. Import Chrome's open tab groups through the extension

- Status: Accepted
- Date: 2026-12-07

## Context

The user already keeps work in Chrome's tab groups.

## Decision

The extension has an import page that lists every tab group open in Chrome, in all windows. The user picks groups and a destination for each, the Inbox or a task, and they are copied into the app with their names and colours.

## Alternatives

- **Import Mirante's web items** or **a bookmarks folder.** Not wanted now.

## Consequences

- Chrome's extension API sees only tab groups that are open in a window. A saved tab group that is closed must be opened in Chrome first.
- Importing uses `addItems` and needs no new message.
