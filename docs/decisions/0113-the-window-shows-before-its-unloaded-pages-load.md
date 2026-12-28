# 0113. The window shows before its unloaded pages load

- Status: Accepted
- Date: 2026-12-28

## Context

Every page unloads while the app stays hidden ([decision 0064](0064-unload-every-page-while-the-app-stays-hidden.md)). When the app came back, the shown page was made and loaded again before the window was on the screen. In the log of a week's use, the window then took about 0.25 seconds to show, and up to 1.8 seconds. After a short hide, with the pages still loaded, it took less than 0.1 seconds.

## Decision

The window shows first. The main window tells `PageUnloader` that it is back 50 milliseconds after it shows, and only then do pages load. Until then, a page that becomes visible does not load by itself. If the app hides again within that time, the pages stay unloaded.

## Alternatives

- **Load as soon as the event loop runs again.** The load could then start before macOS has drawn the window.
- **Keep the shown page loaded while hidden.** It uses the memory that decision 0064 frees.

## Consequences

- After a long hide, the page area is empty for a moment while the page loads.
