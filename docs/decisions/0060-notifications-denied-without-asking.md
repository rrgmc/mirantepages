# 0060. Notifications are denied without asking

- Status: Proposed
- Date: 2026-12-10

## Context

Pages asked for two permissions in a bar above the page: clipboard access and notifications. Mirante does the same, and the [M3 plan](../plans/m3-tabs-and-pages.md) copied it. All other permissions, such as the camera, the microphone and the location, are denied without asking.

Many sites ask to show notifications as soon as they load, so the bar comes up often. The app sets no notification presenter on its profiles, so a site that is allowed to send notifications shows nothing. The user asked for these requests to be denied without asking.

## Decision

`permissionHandling()` denies notifications without asking, like the camera and the location. Only clipboard access is still asked, in the bar above the page.

The profiles keep storing permissions on disk. A site that was allowed notifications earlier keeps that answer.

## Alternatives

- **A setting to choose between asking and denying.** Nothing is shown for a granted notification, so asking gains nothing today.
- **Show notifications, through a presenter on each profile.** It would make the question useful, but the user wants no notifications from pages.
- **Also remove the notification answers that profiles stored before.** Qt WebEngine can list and reset a profile's stored permissions, but those answers have no visible effect, and the code would run at every start.

## Consequences

- No bar appears for notifications. Sites that wait for an answer get a denial at once.
- No site can get notifications in a new profile, or in one that never allowed them.
- If the app later shows notifications, a new decision must say how a site asks for them.
