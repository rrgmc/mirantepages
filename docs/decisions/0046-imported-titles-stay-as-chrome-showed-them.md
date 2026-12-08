# 0046. Imported titles stay as Chrome showed them

- Status: Proposed
- Date: 2026-12-08

## Context

Items that the extension sends set `titleFromPage`, so their title followed the page's own title. The app reads a page's title when the page finishes loading. Single-page apps such as Jira show a short title at that point, such as "Jira", and set the full title later from a script. Opening an imported item therefore replaced the full title that Chrome showed with the short one.

## Decision

An item that the extension sends keeps the tab's title as Chrome showed it, and does not set `titleFromPage`. An entry that comes without a title is named after its host, as before, and sets `titleFromPage`, so it takes its page's title when it loads.

Items made in the app, with `+`, `Ctrl+T` or a link opened in a new tab, still follow their page's title.

## Alternatives

- Follow every later change of the page's title, not only the title at the end of a load. Imported titles would still change on their own, and pages that put counters in their title, such as "(3) Inbox", would rewrite their task file each time.
- Keep the imported title only until the item is first opened. The title would still change on its own, which is what was reported.

## Consequences

- An imported title changes only when the user renames the item.
- Items imported before this change keep `titleFromPage` in their files. Renaming such an item in its dialog clears it.
