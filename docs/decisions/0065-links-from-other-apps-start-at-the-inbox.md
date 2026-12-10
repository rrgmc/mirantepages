# 0065. Links from other apps start at the Inbox

- Status: Proposed
- Date: 2026-12-10

## Context

[Decision 0042](0042-open-links-as-a-browser.md) sends a link opened from another app to the destination picker, titled "Add to", which starts at the shown tab group. The Inbox was rejected then, because each link would have to be filed later.

In use, a link from another app is often one to keep for later, not one for the work that shows. The user asked for the Inbox as a choice in the picker, and for it to be the default.

## Decision

The "Add to" picker offers **Inbox** as its first row, and starts there, so `Enter` adds the links to the Inbox. Each link becomes an Inbox entry of its own. The Inbox then shows, with the new entries selected. The Inbox is not recorded as a recent destination.

Any tab group can still be chosen, and "New tab group in this task…" still works. The picker no longer starts at the shown tab group or at the sidebar's tab group.

The Inbox row is offered only for links from other apps. "Move to…" and the other pickers do not offer it.

## Alternatives

- **The Inbox at once, without the picker.** One step fewer, but filing a link straight into a tab group would then need the Inbox's Move to… every time.
- **A setting for the picker's first row.** It keeps the old start for those who want it, but adds a setting for one keystroke.
- **The Inbox row, starting at the shown tab group as before.** It keeps 0042's start, but the user asked for the Inbox as the default.

## Consequences

- A link from another app lands in the Inbox with one `Enter`. Filing it into a tab group needs a second step, in the Inbox or by choosing the tab group in the picker.
- The picker takes the Inbox's id, `inbox`, as a destination; code that calls `DestinationPicker::setOffersInbox()` must handle it.
- An entry made from a link has the address's host as its title until its page loads in a preview or a tab.
