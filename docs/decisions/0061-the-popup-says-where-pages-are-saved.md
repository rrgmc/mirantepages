# 0061. The popup says where the pages to send are saved

- Status: Proposed
- Date: 2026-12-10

## Context

The extension adds every page it sends, even one the workspace holds already. The user may send a page that is saved in another tab group, or in the same one, without knowing. The popup should warn before the user picks a destination.

The protocol gave the extension names only, never the addresses of items, so the extension could not check this itself.

## Decision

A new request, `findPages`, takes up to 500 addresses and answers, for each one, the places that hold it: tab groups, with the names of their group, project and task, and the Inbox. Tab groups of closed tasks count; tasks in the trash do not.

Two addresses are the same page when they match after dropping a trailing `/` at the end of the path and an empty fragment (`#`), with the host's case and percent-encoding made the same. The scheme, the query and any other fragment must match.

When the popup opens and the app is running, it asks about the pages of every choice at once. Under "Send" it then says, for one page, "Already in Logs (Work › backend › SW-1234)"; for several, "2 of 6 pages are already saved, in Logs and the Inbox". Rows of tab groups that hold some of the pages say "Already here" or "2 of 6 here". Sending is still allowed.

The context menu and the keyboard shortcut send at once and show no popup, so they do not warn.

## Alternatives

- **The app skips pages it holds already.** A page may belong in two tab groups on purpose, and a skipped page with no word would surprise.
- **The extension gets every saved address** with `listDestinations`, and matches itself. It would send the whole workspace's addresses to the extension each time the popup opens. `findPages` answers only about addresses the extension already has.
- **Ignoring the fragment and the query.** Sites that route by fragment, such as `#/issues/12`, and search pages would all match each other, and the warning would be wrong more often than it helps.

## Consequences

- An app older than this answers `findPages` with `unknownType`; the popup then says nothing, as before.
- The warning needs the app to be running. Pages that wait in the queue for the Inbox are not checked.
- The protocol's number stays 1: the new request is optional for both sides.
