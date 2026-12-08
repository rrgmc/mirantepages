# 0028. Freeze the pages of minimised windows and of a hidden app

- Status: Proposed
- Date: 2026-12-07

## Context

[Web views](../web-views.md#memory-policy) say that pages are frozen while the app is hidden, as in Mirante's `PageFreezer`. Mirante hides its windows to the tray, so "hidden" there means its windows are hidden. Mirante Pages has no tray: closing the main window quits. A page that stays active keeps running scripts, timers and network requests that the user cannot see.

## Decision

A window is hidden while it is minimised. Every window is hidden while the app is hidden, which is Hide (`Cmd+H`) on macOS. While a window is hidden, its pages are frozen when Chromium recommends it, as in Mirante. They become active again when the window shows. Pages are never discarded.

Qt refuses to freeze a page that Chromium sees as visible. Minimising a window already tells its pages that they are hidden, but hiding the app does not, so the app marks each page not visible before freezing it, and visible again, if its tab is shown, when it thaws it.

## Alternatives

- **Freeze only when every window is minimised or the app is hidden.** Simpler, but a minimised detached window with heavy pages would keep running while the user works in the main window.
- **Discard pages instead of freezing them.** It frees more memory, but a discarded page loads again when shown and loses what the user typed. The [view pool](../web-views.md#memory-policy) already unloads the pages hidden longest.
- **Freeze hidden tabs in a shown window.** Chromium already slows the timers of hidden pages, and freezing them would break pages the user expects to keep working, such as a chat in another tab.

## Consequences

- Pages that a hidden window loads later, for example by staged loading, are frozen when the window is hidden again, not at once.
- A page that plays sound keeps playing while its window is minimised, since Chromium does not recommend freezing it.
