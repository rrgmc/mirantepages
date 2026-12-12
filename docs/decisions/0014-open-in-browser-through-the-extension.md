# 0014. Open in the browser through the extension, else the default browser

- Status: Superseded by 0087
- Date: 2026-12-07

## Context

The user wants to open the current page, or a whole tab group, outside the app, for example to use the browser's logins or extensions.

## Decision

"Open in Browser" is offered for a page and for a whole tab group. When the extension is connected, the app sends it `openTabs`, and Chrome opens the pages in its last focused window, as a Chrome tab group for a whole tab group. Otherwise the app opens each address with `QDesktopServices::openUrl()`, in the system's default browser.

## Alternatives

- **Start Chrome by its path.** Always Chrome, but the app would need code on each system to find it, and a setting for when it is not found.
- **Only the default browser.** Simplest, but a whole tab group could not become a Chrome tab group.

## Consequences

- The app needs no code to find a browser.
- When the default browser is not Chrome, a page opens in Chrome while the extension is connected and in the default browser otherwise. The menu entry shows "(Chrome)" when it goes through the extension.
- The extension keeps its native messaging port open while Chrome runs.
