# 0063. Unload every page while the app stays hidden

- Status: Proposed
- Date: 2026-12-10

## Context

Mirante Pages is meant to run all the time, mostly hidden in the tray. Memory use is a main concern. [Decision 0029](0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md) freezes the pages of a hidden window, but a frozen page keeps its memory. A heavy page uses a few hundred MB, and the [view pool](../web-views.md#memory-policy) keeps up to 12 hidden pages loaded, besides the current tab and every page of the focus tab groups. A hidden app can so hold several GB that nobody looks at.

## Decision

- When the main window has stayed hidden for a set delay, every page unloads. The window is hidden while it is hidden to the tray, minimised, or hidden with the app (`Cmd+H` on macOS), as decision 0029 defines it.
- "Every page" means the pages of all tab groups, temporary tabs, focus tab groups and Inbox previews. A page that plays sound unloads too. Its tab stays, and the page remembers its current address, as after any unload.
- The delay is a device setting, "Unload pages when hidden after", 5 minutes by default, from 0 to 240 minutes. 0 is "Never".
- While the window stays hidden, the request repeats at each delay, and no staged loading starts. A tab that sync adds to a focus tab group meanwhile does not load.
- When the window shows again, each focus tab group loads its pages again, a few at a time, as at start. Other tab groups load their current page, and the other pages when they are shown.
- `PageUnloader` in `src/web/` keeps the timer. The main window tells it when it is hidden; tab group views and the Inbox unload their pages when it asks.

## Alternatives

- **Unload at once on hide.** Showing the app again soon after hiding it, as with the global hotkey, would reload every page.
- **Keep focus tab groups and pages that play sound loaded.** Focus tab groups exist to stay loaded, and a page may play music in the background. The user chose memory over both: the app is hidden, so nobody sees these pages.
- **Discard pages with Chromium's lifecycle state.** A discarded page keeps its view and some memory, and Qt WebEngine reloads it only when it becomes visible again. Unloading through the views frees the whole page and reuses the existing unload path.
- **Lower the hidden page limit while hidden.** The current tab and focus pages would stay loaded.

## Consequences

- A hidden app holds only the memory of the app itself and of the pages loaded since, until the next request.
- What the user typed in a page and did not send is lost once the delay passes. Notes are not pages, so they keep their text.
- A page that plays music stops when the delay passes.
- Showing the app after the delay reloads the current page, and every focus page in stages, which takes time and network.
