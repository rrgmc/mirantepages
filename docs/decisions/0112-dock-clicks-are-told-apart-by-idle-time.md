# 0112. Dock clicks are told apart by the app's idle time

- Status: Accepted
- Date: 2026-12-28
- Supersedes: [0096](0096-an-unhide-counts-as-becoming-active.md), and [0082](0082-a-dock-click-can-hide-the-app.md) on how the app tells a click on an active app

## Context

When "Clicking the Dock icon hides Mirante Pages when it is in front" is on, the app must tell a Dock click on the app in front from one that brings it to the front. macOS sends the same reopen event for both. Until now, a reopen event that came more than half a second after the app became active, or was unhidden, hid the app. The logs of a day's use showed two faults in this:

- **The event can wait.** While the app shows its window and its pages, its event loop is busy. One click's event waited 0.93 seconds, so the click that showed the window also hid it.
- **The event can come before the notice.** After a click from another app, macOS can hand over the reopen event while it activates the app. `NSApp.isActive` is then already `YES`, but the notice that the app became active has not come. The app compared the event with the time of an earlier activation, and hid instead of coming to the front.

## Decision

- **Only macOS's notices say whether the app is in front:** became active and unhidden, against resigned active and will hide. `NSApp.isActive` is not used for this.
- **Only idle time counts.** The app adds up the time its event loop has waited for events since it came to the front. A click counts as one on the app in front once that sum reaches half a second. While the app is busy, the sum stands still, so clicks that waited meanwhile only bring the app to the front.

`DockClicks` in `src/platform/` holds this rule. It is shared code, so it is tested on every system.

## Alternatives

- **A longer limit.** Any limit in clock time fails when the app is busy for longer, and a long one ignores real clicks.
- **The time of the click.** The reopen event does not carry it. The time of the last mouse click is known, but it is wrong when the user clicks again while the app is busy.

## Consequences

- Clicks made while the app is still showing its window do not hide it.
- A click within half a second of idle time after the app comes to the front does not hide it, as before.
