# 0089. Pages that open only in the browser

- Status: Proposed
- Date: 2026-12-12

## Context

Some sites do not work inside the app. Google refuses to sign in a personal Google account in an embedded browser, on Google's own sites and through other sites' "Sign in with Google", with a password or a passkey ([decision 0086](0086-no-other-browser-identity-for-google-sign-in.md)). The user still wants such pages in their tab groups, beside the pages that work, and asked for a setting, set by hand on the item, after which selecting the item shows a way to open it in the browser instead of a page that cannot sign in.

Open in Browser opens a page in the default browser, and Open in Chrome opens it in Chrome through the extension while it is connected ([decision 0087](0087-open-in-browser-and-open-in-chrome.md)).

## Decision

A web page item has an **Open Only in Browser** setting, off by default, switched from the tab's context menu or the item dialog's Advanced tab, and kept in the item's configuration as `browserOnly`, so it is synced, as `newerChrome` is ([decision 0058](0058-each-page-can-report-a-newer-chrome-version.md)).

An item with the setting gets a light view, `BrowserOnlyView`, instead of a page. Its body shows the site's host, a line that says the page opens only in the browser, an Open in Browser button, an Open in Chrome button while the extension is connected, and how to show the page here again. Its toolbar shows the saved address, read only, and Open in Browser. Selecting the item, in the sidebar or the tab strip, shows that body. Nothing opens in the browser until the user asks.

`browserOnly` is not one of the web kind's view keys, so a change makes the tab's view again: a page, or the light view. Temporary tabs and Inbox previews always show their page.

## Alternatives

- **Opening the browser at once when the item is selected.** It saves a click, but selecting an item to move or rename it, or going through tabs with `Ctrl+Tab`, would open browser tabs each time.
- **A list of sites in the profile that open in the browser.** Every item of such a site would follow, with no setting per item, but it would be a second place, beside the items, to choose how a site is shown, as decision 0058 found for the Chrome version.
- **Detecting Google's refusal page and showing Open in Browser over it.** No setting would be needed, but the page and its text belong to Google and change, and a work account in another profile signs in to the same site.
- **The page itself, with an Open in Browser bar above it.** The page would still load and fail, using memory for nothing.

## Consequences

- Pages that need a personal Google account stay in their tab groups and open in the browser with one click.
- Such an item loads no page, so it uses no memory, and staged loading and the pool of hidden pages skip it.
- The item file gets an optional `browserOnly`. Older apps keep it as an unknown key and show the page.
