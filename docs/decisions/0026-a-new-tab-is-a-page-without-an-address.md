# 0026. A new tab is a web page item without an address

- Status: Proposed
- Date: 2026-12-07

## Context

The tab strip's `+` button and `Ctrl+T` add a web tab with its address field focused, as in Chrome. Until the user types an address, the tab has nothing to save. An item needs a saved address, and [decision 0007](0007-saved-address-changes-only-on-request.md) says that browsing does not change it.

## Decision

`+` and `Ctrl+T` add a web page item at once, titled "New Page" with `titleFromPage` set, and with no `url` in its config. The first address loaded in its tab becomes its saved address. After that, decision 0007 applies as for every item.

## Alternatives

- **A temporary tab** that the user keeps with Keep. A page opened this way would be lost on closing the tab group unless the user remembers Keep, which differs from Chrome, where a new tab stays.
- **The New Web Page dialog**, asking for the address and title first. It is slower than typing in the tab, and the menus already offer it.

## Consequences

- A new tab closed before any address is loaded leaves no trace beyond the Undo bar, but closing it asks, as for any item, unless Shift is held.
- An item without `url` can exist in a file. The Web page kind already treats a missing `url` as no address.
