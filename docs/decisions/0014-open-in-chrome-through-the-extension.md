# 0014. Open in Chrome through the extension, else by starting Chrome

- Status: Proposed
- Date: 2026-12-07

## Context

The user wants to open the current page in Chrome, for example to use Chrome's logins or extensions.

## Decision

"Open in Chrome" is offered for a page and for a whole tab group. When the extension is connected, the app sends it `openTabs`, and Chrome opens the pages in its last focused window, as a Chrome tab group for a whole tab group. Otherwise the app starts Chrome with the addresses. When Chrome is not found, the system's default browser opens them.

## Alternatives

- **Only start Chrome.** Works without the extension, but cannot make a Chrome tab group or choose the window.
- **Only the default browser**, as Mirante's "Open in browser". Not Chrome when another browser is the default.

## Consequences

- The extension keeps its native messaging port open while Chrome runs.
- Each system needs its own way to find Chrome.
