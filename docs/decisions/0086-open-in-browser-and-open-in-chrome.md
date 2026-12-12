# 0086. Open in Browser uses the default browser, and Open in Chrome the extension

- Status: Accepted
- Date: 2026-12-12

Supersedes [0014](0014-open-in-browser-through-the-extension.md).

## Context

Under decision 0014, "Open in Browser" went through the extension while it was connected, so pages opened in Chrome even when the system's default browser was another one. A user whose default browser is not Chrome, but who keeps the extension in Chrome, could not open a page in the default browser.

## Decision

"Open in Browser" always opens the addresses with `QDesktopServices::openUrl()`, in the system's default browser. While the extension is connected, the menu also offers "Open in Chrome", which sends `openTabs` to the extension, so a whole tab group opens as a Chrome tab group with its name and colour.

## Alternatives

- **Only the default browser.** Simplest, but a whole tab group could no longer become a Chrome tab group.
- **A setting that picks one of the two.** One menu entry, but switching between the browsers would need a trip to Settings.
- **Use the extension only when Chrome is the default browser.** The app would need code on each system to find the default browser.

## Consequences

- The menu shows one more entry while the extension is connected.
- The default browser opens each address as a tab, without a tab group, as it did when the extension was not connected.
- Links that a page opens outside the app go to the default browser.
