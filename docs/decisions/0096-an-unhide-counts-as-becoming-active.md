# 0096. An unhide counts as becoming active for a Dock click

- Status: Superseded by 0112
- Date: 2026-12-14

## Context

[Decision 0082](0082-a-dock-click-can-hide-the-app.md) tells a Dock click on the app in front by time: a reopen event within half a second of the app becoming active is the click that activated it, so the app does not hide.

A Dock click on the hidden app unhides it, and the tray then brings the window back. The reopen event of that click often comes before macOS tells the app it became active. The app then took the click for one on the app in front. When the window was already back, the click hid it again, so a quick click after hiding only made the window flash.

## Decision

Unhiding counts as becoming active. The app notes the time when it is unhidden as well as when it becomes active, and a reopen event within half a second of either does not hide the app.

## Alternatives

- **Ignore Dock clicks for a moment after the window is shown.** It covers the same case, but adds a second timer next to the one decision 0082 already keeps.
- **Wait for the activation notice before handling the reopen event.** macOS does not promise that the notice comes, as when the app never lost the focus.

## Consequences

- A Dock click within half a second of the app being unhidden only brings it to the front, as a click within half a second of it becoming active already did.
