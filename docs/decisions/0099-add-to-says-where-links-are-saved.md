# 0099. "Add to" says where links are saved

- Status: Accepted
- Date: 2026-12-16

## Context

A link from another app opens the destination picker, titled "Add to" ([decision 0065](0065-links-from-other-apps-start-at-the-inbox.md)). The picker added the link without looking it up, so a page saved already got a second item. The extension's popup warns about saved pages ([decision 0061](0061-the-popup-says-where-pages-are-saved.md), [decision 0098](0098-show-a-saved-page-in-the-app.md)). The user expected the picker to do the same.

## Decision

- The picker, when it adds links, says where they are saved already, with the popup's wording and rules. A note above the search field names the first place and counts the others. A tab group's row, or the Inbox row, says "Already here" or "2 of 6 here" in a second column.
- It still lets the links be added.
- Places are found with `samepage::places()` in `src/core/SamePage.cpp`: tab groups of active and closed tasks, then the Inbox, each once. The trash and what the group filter hides are left out. Two addresses are the same page by `samepage::key()`, as for the extension.
- The picker has no Show in App button. "Move to…" does not show the note, since the items it moves are saved by definition.

## Alternatives

- **Not adding a page saved already.** The user may want it in a second tab group, as the popup allows.
- **Asking before adding.** It adds a dialog after the picker; the note is seen before choosing.
- **Putting the label in the row's text.** The search matches row text, and tests and code find rows by name.

## Consequences

- The bridge's `findPages` keeps its own loop, which also builds the protocol's answer. Both follow the same rules; a change to one must be made to the other.
