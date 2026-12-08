# 0047. New windows open in the browser, and the page's menu can add a link to the tab group

- Status: Proposed
- Date: 2026-12-08

## Context

The page's context menu is Chromium's. It has "Open link in new tab" and "Open link in new window". Both opened a [temporary tab](../ui.md#temporary-tabs), because the app handled every new window that was not a sign-in popup in the same way. The user saw two items that did the same thing.

To keep a linked page as an item, the user had to open it as a temporary tab and then choose Keep. The user asked for a way to add a link to the tab group in one step.

## Decision

- **A new window opens in the browser.** A request for a new window (`InNewWindow`) opens its address with Open in Browser: through the extension when it is connected, else in the system's default browser. In the page's menu, "Open link in new window" is renamed "Open Link in Browser". Shift+click on a link sends the same request, so it also opens the link in the browser. A new window without an address, which a script fills in later, still opens as a temporary tab.
- **Add Link to Tab Group.** In a tab group, the page's menu has "Add Link to Tab Group" after "Open Link in Browser" on an `http` or `https` link. It adds a web page item for the link right of the page's tab, as Keep would place a temporary tab that the page opened. The new item has the page's profile, unless it would inherit it. The page's tab stays current, and nothing loads until the new tab is shown.
- The Inbox's previews have no tab group, so their menu has no Add Link to Tab Group.

## Alternatives

- **A real window for "new window".** The app would need a window that holds one page apart from any tab group. It would be one more kind of window to keep track of, for little use.
- **"Add Link to…" through the destination picker.** It would let the user choose any tab group, but it adds a dialog to every use. The link usually belongs with the page it came from.
- **Removing "Open link in new window".** Simple, but the browser is a useful place for links that do not belong in the tab group.

## Consequences

- Shift+click on a link opens it in the browser instead of a temporary tab.
- The page opened in the browser does not keep the page's logins, as with Open in Browser.
- The app builds the page's menu itself from Chromium's (`createStandardContextMenu()`), so later changes to the menu are easy to make.
