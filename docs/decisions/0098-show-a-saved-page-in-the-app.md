# 0098. The popup shows a saved page in the app

- Status: Accepted
- Date: 2026-12-15

## Context

[Decision 0061](0061-the-popup-says-where-pages-are-saved.md) made the popup say where the pages to send are saved already, in a grey note under the choices. The user wants the note where it is seen first, and a way to go to the saved page in the app instead of saving it again.

The service worker answered only the request kinds it listed by hand, and `findPages` was not among them, so the note never showed in Chrome. The tests called the service directly and did not see it.

## Decision

- The note moves to the top of the popup, on the notice's background, with a **Show in App** button. The button shows the first place the note names, at the page's tab, brings the window to the front and closes the popup.
- `findPages` names, with each place, the first item that holds the page there (`itemId`), or the first Inbox entry (`entryId`). A place is named once, as before.
- `openInApp` takes an optional `itemId` with `tabGroupId`, or `inbox: true` with an optional `entryId`. An item that is not in the tab group, or an entry that is gone or hidden by the group filter, is left out: the tab group or the Inbox shows alone.
- The service worker takes its list of request kinds from one table that the compiler checks against every kind the pages send.

## Alternatives

- **Opening the tab group only, as after a send.** The user would have to find the page among the tab group's tabs.
- **A new request, such as `showPage` with the address.** The app would look the address up a second time; the ids from `findPages` already name the page, and `openInApp` already shows a tab group.
- **Show in App for each place.** The note names one place and counts the others; a button per place would make the popup long for a page saved in several places.

## Consequences

- The extension learns item and entry ids. They name nothing beyond the places it already learns.
- An older app ignores `itemId` and shows the tab group; it refuses `inbox: true` as a bad request, which the popup shows as an error.
