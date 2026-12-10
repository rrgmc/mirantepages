# Web views

Web pages use Qt WebEngine, which embeds Chromium. Most rules here are copied from Mirante's [web views](https://github.com/rrgmc/mirante-core/blob/master/docs/web-views.md), with the code that implements them.

## Profiles

Each [profile](data-model.md#profile) of the open workspace has its own `QWebEngineProfile`, with storage name `<workspace id>_p-<profile id>`. Pages in different profiles cannot see each other's logins. See [decision 0008](decisions/0008-profiles-as-in-mirante.md).

- **Persistent.** Cookies, local storage and site permissions are kept on disk, with `ForcePersistentCookies`, so logins survive restarts.
- **User agent.** Chromium's user agent without the `QtWebEngine/<version>` part, so sites see an ordinary Chromium.
- **Location.** `profiles/<workspace id>/p-<profile id>` in the app's local data folder. Never synced: the user logs in once per profile on each computer.
- **One process per web data folder.** A `.lock` file in the `profiles` folder stops a second instance. A second start hands its request, such as a workspace to open or links to add, to the running instance and exits. A start with `--quit` asks the running instance to save and quit, and waits until it has ended; the Windows uninstaller uses it ([decision 0053](decisions/0053-the-windows-setup-closes-the-running-app.md)). `--web-data <folder>` chooses another web data folder, so two instances on one computer can open one workspace, with `--settings` for separate settings, to check sync.
- **Deleting or clearing a profile** removes its logins on this computer, as in Mirante. Views hear of it first: clearing unloads the pages of that profile and loads them again after, and deleting closes the temporary tabs and Inbox previews in it. A released profile stays until its last page closes; then its folder is removed. Meanwhile pages that ask for it get a temporary profile that keeps nothing.
- Profiles separate logins. They are not a security sandbox: all pages run in the same Chromium processes.

### Reported Chrome version

A web page item can report a newer Chrome version than the engine's, for sites that refuse older browsers, such as Slack. It is **Report Newer Chrome Version** in the tab's context menu, or the check box in the item dialog, kept in the item as `newerChrome`, so it is synced. Other pages of the same profile keep the engine's version. See [decision 0058](decisions/0058-each-page-can-report-a-newer-chrome-version.md), which replaced the profile setting of [decision 0054](decisions/0054-profile-setting-to-report-a-newer-chrome-version.md).

- **Version.** About the version of Chrome's stable channel today, counted from its four-week releases (`estimatedStableChromeMajor()`); it can be one version ahead for a few weeks. It moves on by itself. The item dialog names it. When it is not newer than the engine's, the page reports the engine's.
- **Requests.** The page's request interceptor, the same one as the [mobile version](#mobile-version)'s, sets `Chrome/<major>.0.0.0` in the user agent, and rewrites the Chromium and Google Chrome brands in the `Sec-CH-UA`, `Sec-CH-UA-Full-Version-List` and `Sec-CH-UA-Full-Version` headers that the request carries. Other brands keep theirs.
- **JavaScript.** The page's script shows the same user agent in `navigator.userAgent` and `appVersion`, and the version in `navigator.userAgentData.brands` and in the brands, full version list and full version of `getHighEntropyValues()`. It changes `NavigatorUAData`'s prototype, so `navigator.userAgentData` stays the browser's own object.
- **With the mobile version**, the page reports the newer version in its Android user agent.
- **Switching** reloads the page at its current address, bypassing the cache. An unloaded page takes it when it loads.
- **Limits.** The request that follows a redirect gets its client hints from Chromium after the interceptor, so its `Sec-CH-UA` names the engine's version; its user agent, and what the page's JavaScript sees, name the newer one. Workers keep the engine's values. Temporary tabs and sign-in windows report the engine's version. A site that believes the newer version may use a feature that the engine lacks, so the setting is for the sites that need it.

### Known risk: sign-in in an embedded browser

Some identity providers, Google in particular, refuse to sign in inside an embedded browser. Workarounds: sign in with email and password or an email code, or use [Open in Browser](#opening-pages-in-the-browser) for that site. The pages are set up as Mirante's, so the sites whose sign-in works in Mirante work here too. M3 checks this by hand before more is built.

### Known site problems

A site can break in this engine where Chrome works, because of a bug of the site that the engine's timing or version brings out. The app does not work around one site's bugs ([decision 0062](decisions/0062-no-workarounds-for-one-site.md)). This section lists the ones found, so they are not taken for the app's.

#### GitLab: the merge request file list is short

Found in December 2026, with Qt 6.10.3 and GitLab's rapid diffs page. On a merge request's Changes tab, the file list beside the diffs sometimes stops at 300 pixels instead of reaching the bottom of the window. Scrolling and resizing the window do not fix it. Reloading the page sometimes does.

- **Cause.** GitLab's `sticky_viewport_filler_height.vue` sets the list's height. It watches the list with an `IntersectionObserver`, and its callback reads only the first entry: `([root]) => { this.visible = root.isIntersecting }`. While the page is busy loading, Chromium can deliver two entries for the list in one callback: an early one, taken before layout, that says the list is not visible, and a later one that says it is. GitLab keeps the first, decides the list is hidden, and never measures the page or follows scrolling, so the height stays at the CSS minimum, `--file-tree-min-height: 300px`.
- **Why here more than in Chrome.** Probably the engine's version. GitLab turns off `content-visibility: auto` for Chrome versions below 138 (its `content_visibility_fix.js`), and the engine reports 134, so the page does more layout while it loads and the observer's callback is more often late. This is not proven.
- **Not the newer Chrome version setting.** The problem appears with the engine's own version, on a page without [Report Newer Chrome Version](#reported-chrome-version).
- **How it was checked.** A small Qt 6.10.3 program loaded a public gitlab.com merge request and logged the observer's entries. In three runs out of three, the callback got the "not visible" entry before the "visible" one, and the list stayed at 300 pixels. With a script that passed on only the last entry of each element, the list filled the window, 700 pixels, in three runs out of three.
- **Fix.** GitLab's callback should use the last entry. Until GitLab fixes it, reload the page.

## Views

- Each tab of an open tab group has its own view. A tab group is open at most once, in the main window ([decision 0038](decisions/0038-one-shown-tab-group-with-a-breadcrumb.md)). An item in a [focus tab group](ui.md#focus) has its page there, and its home tab group shows a placeholder for it, so each item has at most one page ([decision 0056](decisions/0056-focus-tab-groups-of-item-references.md)).
- A view is made when its tab first loads (see [loading](ui.md#open-tab-groups)), and dropped when its tab or tab group closes.
- A change to the item's saved address does not reload the page. A change of the item's profile makes the page again in the new profile.

## Memory policy

A heavy page uses a few hundred MB, and a tab group can hold many pages.

- The current tab of each window is never unloaded while the window shows.
- Pages of focus tab groups are never unloaded by the limit below, and do not count as hidden pages for it.
- When more than a set number of loaded pages are hidden (12 by default), the ones hidden longest are unloaded. Their tabs stay, looking as loaded tabs do, and load again when shown. Mirante's `ViewPool` does this.
- An unloaded page remembers its current address, so it reloads where the user was, not at the saved address.
- A tab group that loads its tabs in stages stops before it would pass the limit, so it never unloads pages it has just loaded. See [decision 0021](decisions/0021-load-all-tabs-a-few-at-a-time.md).
- Markdown views are cheap and are never unloaded.
- While a window is minimised, the app is hidden (`Cmd+H` on macOS), or the app is hidden to the tray, the pages of that window that Chromium allows to freeze are frozen, as in Mirante's `PageFreezer`. They become active when the window shows again. See decisions [0029](decisions/0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md) and [0034](decisions/0034-tray-global-hotkey-and-start-at-sign-in.md).
- When the main window stays hidden longer than a set delay (5 minutes by default, a device setting), every page unloads: those of tab groups, focus tab groups and Inbox previews, and pages that play sound. Nothing loads while it stays hidden. When it shows again, focus tab groups load their pages again in stages, and other pages load when shown. See [decision 0064](decisions/0064-unload-every-page-while-the-app-stays-hidden.md).

## Page behaviour

- **New tabs and windows.** A link that opens a new tab opens a [temporary tab](ui.md#temporary-tabs). A link opened in a new window, with "Open Link in Browser" in the page's menu or with Shift+click, opens in the browser, as [Open in Browser](#opening-pages-in-the-browser) does; a new window without an address still opens as a temporary tab. A window requested with a size, as OAuth sign-in does, opens in a dialog in the same profile. See [decision 0047](decisions/0047-new-windows-open-in-the-browser-and-links-can-be-added.md).
- **The page's menu** is Chromium's, with two changes on a link: "Open link in new window" reads "Open Link in Browser", and in a tab group "Add Link to Tab Group" follows it. That adds a web page item for an `http` or `https` link right of the page's item, in the page's profile, without showing it. From a temporary tab, the item goes where Keep would put that tab's item.
- **Permissions.** Clipboard access is asked once per site and profile, in a bar above the page. Notifications, camera, microphone, screen capture and location are denied without asking ([decision 0060](decisions/0060-notifications-denied-without-asking.md)). A site that was allowed notifications by an earlier version keeps that answer, since the profile stores it.
- **PDF files** open in the tab, in Chromium's PDF viewer. Every profile turns on plugins for this, since the viewer is a plugin.
- **Downloads** ask where to save, starting in the system's download folder.
- **Load failure.** A network error shows a message with the error and a Reload button. A server's own error page, such as a 404 page, is shown as it is.
- **A page that stops**, for example because its process crashed, shows "The page stopped" and a Reload button.
- **Keys.** App shortcuts come first, also while a page has focus, except editing keys in a text field. Qt WebEngine does this by itself, so Mirante's `PageKeys` is not copied.

## Mobile version

A web page item can show its site's mobile version, from **Mobile Version** in the tab's context menu or the check box in the item dialog. It is kept in the item as `mobile`, so it is synced. See [decision 0041](decisions/0041-mobile-version-of-a-page.md).

- **Requests.** A request interceptor set on that page only sends the reduced user agent of Chrome on Android, with this Chromium's major version or the page's [newer Chrome version](#reported-chrome-version), and `Sec-CH-UA-Mobile: ?1` and `Sec-CH-UA-Platform: "Android"`. The page stays in its profile, with its logins.
- **JavaScript.** A script that runs before the page's own, in every frame, shows the same user agent in `navigator.userAgent`, `appVersion`, `platform` and `userAgentData`, and a screen 412 by 915 pixels.
- **Width.** The page is shown in a column 412 CSS pixels wide, `412 × zoom` device-independent pixels, centred on the window's background, and never wider than the area. Scroll bars are hidden, as on a phone. The load failure message stays at full width.
- **Switching** reloads the page at its current address, bypassing the cache. An unloaded page takes the version when it loads.
- **Limits.** Touch is not emulated, so `(pointer: coarse)` and `(hover: none)` still report a mouse, and the page ignores its `<meta name="viewport">` tag. Workers keep the desktop values. A site with a separate mobile address may stay on it after switching back; Back to Saved returns. A temporary tab is always in the desktop version, and Open in Browser opens the browser's own version.

## Opening pages in the browser

The user can open the current page, or all web pages of a tab group, in the browser. See [decision 0014](decisions/0014-open-in-browser-through-the-extension.md).

1. **Through the extension**, when it is connected. The app sends `openTabs` to the extension (see [the protocol](browser-extension.md#protocol)). Chrome opens the pages in its last focused window and brings it to the front. A whole tab group opens as a new Chrome tab group with the same name and colour.
2. **In the system's default browser**, when the extension is not connected. The app calls `QDesktopServices::openUrl()` once per address. The browser opens each as a tab, without a tab group. The app needs no code to find a browser.

When the default browser is not Chrome, the two paths open pages in different browsers. The menu entry says which: "Open in Browser" when the extension is connected shows "(Chrome)" after it.

Only `http` and `https` addresses are sent. The page opens without its state: the browser has its own logins, so a page that needs a login asks for it there.
