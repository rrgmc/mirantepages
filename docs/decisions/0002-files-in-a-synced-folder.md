# 0002. One JSON file per entity in a synced folder

- Status: Accepted
- Date: 2026-12-07

## Context

The same tab groups should be available on several computers without a server.

## Decision

Store the workspace as JSON files, one per group, project, task and Inbox entry, in a folder that Dropbox, iCloud Drive, OneDrive or Syncthing keeps in step. Follow Mirante's rules: safe writes, `schemaVersion`, unknown fields kept, external changes reloaded, conflict copies offered to the user.

## Alternatives

- **SQLite.** Easier queries, but sync tools copy the file whole and can damage it.

## Consequences

- Conflicts are rare and visible. Mirante's code for them can be copied.
- Logins, window state and open tabs stay on each computer.
- Search across the workspace runs over the model in memory, which is fine for the expected size.
