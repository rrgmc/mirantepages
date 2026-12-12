# 0090. A middle click on a link shows the new tab, and Shift leaves it behind

- Status: Accepted
- Date: 2026-12-12

## Context

A page that opens a new tab opens a [temporary tab](../ui.md#temporary-tabs). Chromium says where it wants the tab: a middle click or `Ctrl+click` on a link asks for a background tab (`InNewBackgroundTab`), and the same with Shift asks for a new tab in front (`InNewTab`), as Chrome does. The app followed it, so a middle click left the new tab behind, and Shift+middle click showed it. The user asked for the two to be swapped: in this app a middle-clicked link is usually what they want to read next.

A link with `target="_blank"`, or a script's `window.open()`, also asks for `InNewTab`, without Shift. The request does not say which keys were held.

## Decision

- A request for a background tab shows the new temporary tab: a middle click or `Ctrl+click` on a link.
- A request for a new tab while Shift is held leaves it behind: Shift+middle click or `Ctrl+Shift+click`.
- A request for a new tab without Shift, as for `target="_blank"`, shows it, as before.

`showsNewTab()` in `WebPage` decides it from the request's destination and the keys held when the request arrives, read with `QGuiApplication::queryKeyboardModifiers()`. Tab groups and the Inbox's previews both use it.

## Alternatives

- **Showing every new tab.** Simpler, but there would be no way left to open a link behind the current tab.
- **Recording the mouse button and keys of each click on the page.** It would not need the keys still held when the request arrives, but it means watching Chromium's widget for events, for a request that comes a few milliseconds after the click.
- **A setting.** One more choice for a single user who knows which way they want.

## Consequences

- A middle click on a link shows the new page at once; Shift+middle click keeps the current page in front.
- It is the other way round from Chrome, which the user accepts.
- A script that opens a new tab while the user happens to hold Shift opens it behind.
