# 0084. Recent lists changed and opened items in two tabs

- Status: Proposed
- Date: 2026-12-11

## Context

The user wants a list near the Inbox of the items changed last, to get back to pages and notes they worked on, wherever these live in the tree. The switcher finds items by name, and [Favorites](0059-favorites-as-a-flag-on-items.md) lists items marked by hand, but nothing lists items by time.

"Latest" can mean two things. Items changed last are the same on every computer, since changes are synced. Items opened last differ per computer. An item stores only `addedAt`, so the app cannot tell when an item last changed. The user asked for both, changed first.

## Decision

A **Recent** row after Favorites in the sidebar opens a view in the page area with two tabs, **Changed** and **Opened**, as Favorites opens its list. Each lists at most 50 items of tab groups, with where each lives, its address and its time.

**Changed** sorts items by a new optional item field, `changedAt`, else by `addedAt`. The model sets `changedAt` when an edit on this computer changes the title, config, icon, profile or kind of an item of a tab group, or puts it in another tab group. A change of the zoom alone, of the favorite flag, of the item's place within its tab group, and a title that follows the page do not count: they happen without the user meaning to change the item, or Favorites already covers them. The store turns the stamping off while it applies files read from disk, which carry their own times, so a reload never writes a file back.

**Opened** comes from a list of item ids and times kept in the settings of this computer, per workspace, like the destination picker's recent tab groups. The window adds the item of every tab shown, except while it restores what it showed at the last start.

## Alternatives

- **One list, of opened items only.** No synced field would be needed, but edits made on another computer would not show.
- **Opened times in the task files.** They would sync, but every tab shown would write a task file and make conflicts with other computers likely.
- **Stamping in each command of `EntityActions`.** About twenty commands and the extension's protocol change items of tab groups; stamping in `Model::setTask()`, where they all pass, misses none, and the store already marks the one path, reloading, that must not stamp. Items in the Inbox are not listed, so their edits are not stamped.
- **Counting every config change, zoom included.** Ctrl+scroll would move a page to the top of Changed.

## Consequences

- Items gain a synced field. Older versions of the app keep it as an unknown field and do not update it, so their edits show by their old time.
- A note's typing, and a plugin's saved data, move the item to the top of Changed, and write `changedAt` with each save.
- Opened is lost when the settings of the computer are removed, and differs between computers.
