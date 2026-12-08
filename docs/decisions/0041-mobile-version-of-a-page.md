# 0041. A page can show its mobile version

- Status: Proposed
- Date: 2026-12-08

## Context

Chrome on a phone has a setting that asks a site for its desktop version. The user asked for the opposite here: a setting on each tab that shows a site's mobile version. Some pages are easier to keep beside other work in a narrow mobile layout, and some sites have a simpler mobile version.

A site picks its mobile version in three ways, often more than one at once:

- On the server, from the `User-Agent` and `Sec-CH-UA-Mobile` request headers.
- In JavaScript, from `navigator.userAgent`, `navigator.userAgentData` or `screen.width`.
- In CSS, from the width of the page (`@media (max-width: …)`).

Qt WebEngine has no single switch for this. Its user agent belongs to the `QWebEngineProfile`, and all the pages of a profile share it with the profile's logins.

## Decision

A web page item has a **Mobile Version** setting, off by default, switched from the tab's context menu or the item dialog. It is kept in the item's configuration as `mobile`, so it follows the item to other computers, as the zoom does.

A page in mobile version:

- Sends the user agent of Chrome on Android, with the same Chrome version, and `Sec-CH-UA-Mobile: ?1`, through a request interceptor set on that page only.
- Shows the same values to JavaScript, through a script that runs before the page's own: `navigator.userAgent`, `navigator.platform`, `navigator.userAgentData` and a phone-sized `screen`.
- Is shown in a column 412 CSS pixels wide, centred, without scroll bars. The column grows with the zoom, so zooming makes the text larger and keeps the mobile layout.

Switching the setting reloads the page at its current address, bypassing the cache.

## Alternatives

- **A second profile with a mobile user agent.** One call sets the user agent for all its pages, but a profile has its own cookies, so the page would lose its logins ([decision 0008](0008-profiles-as-in-mirante.md)).
- **Chromium's DevTools protocol** (`Emulation.setDeviceMetricsOverride`, `setUserAgentOverride`, touch emulation). It is what Chrome's device mode uses, and it would also make the page follow its `<meta name="viewport">` tag and touch media queries. Qt offers it only through a remote debugging port, which lets any program on the computer control every page and its logins, or through a hidden DevTools window driven through its internals, which may break with each Qt version.
- **Width only, through the zoom.** No new code, but sites that choose by user agent keep their desktop version.
- **Touch emulation** (`maxTouchPoints`, `ontouchstart`). Some sites that see a touch screen stop answering mouse clicks, so it is left out.
- **A setting of this computer instead of the item.** The mode belongs to the page, as its zoom does, so it is synced with the item.

## Consequences

- Sites that choose their version by user agent, by JavaScript or by width show their mobile version.
- Media queries about the input, such as `(pointer: coarse)` and `(hover: none)`, still report a mouse, and the page ignores its `<meta name="viewport">` tag, as desktop Chrome does. The narrow column makes most pages lay out as on a phone anyway.
- Web workers and service workers keep the desktop values. A site that serves its pages from a service worker may keep its desktop version until its cache is renewed.
- A site with a separate mobile address, such as `en.m.wikipedia.org`, may stay on that address after switching back. Back to Saved returns to the saved address.
- Open in Browser opens the page in the browser's own version.
- A temporary tab starts in the desktop version and has no setting until it is kept.
