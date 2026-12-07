# 0004. Tab groups and items are stored in their task's file

- Status: Proposed
- Date: 2026-12-07

## Context

[Decision 0002](0002-files-in-a-synced-folder.md) stores one file per entity. Tab groups and items are small and always read with their task.

## Decision

A task's file holds its tab groups, and each tab group holds its items, as Mirante's task file holds its items. The Inbox is the exception: each entry is its own file, so two computers that add pages at the same time never change the same file.

## Alternatives

- **One file per tab group.** Fewer conflicts when two computers edit two tab groups of one task, but many more files, and moves between tasks would touch three files.

## Consequences

- Moving a tab group to another task changes two files. The new one is written first.
- Two computers editing the same task at the same time produce a conflict copy of the whole task.
