# Web views

Web pages use Qt WebEngine, which embeds Chromium. Most rules here are copied from Mirante's [web views](https://github.com/rrgmc/mirante-core/blob/master/docs/web-views.md), with the code that implements them.

## Profiles

Each [profile](data-model.md#profile) of the open workspace has its own `QWebEngineProfile`, with storage name `<workspace id>_p-<profile id>`. Pages in different profiles cannot see each other's logins. See [decision 0008](decisions/0008-profiles-as-in-mirante.md).

- **Persistent.** Cookies, local storage and site permissions are kept on disk, with `ForcePersistentCookies`, so logins survive restarts.
- **User agent.** Chromium's user agent without the `QtWebEngine/<version>` part, so sites see an ordinary Chromium. Google's sign-in pages see [the engine's own](#engine-identity).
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

### Engine identity

On `https://accounts.google.com` and `https://accounts.youtube.com`, every page reports Qt WebEngine's own user agent, with `QtWebEngine/<version>`. Google refuses to sign in a browser that looks like Chrome and is not. See [decision 0114](decisions/0114-google-sign-in-pages-see-the-real-engine.md).

- **Requests.** The profile's request interceptor (`EngineIdentityInterceptor`) sets the user agent on requests to these origins.
- **Redirects.** Qt [ignores the headers](external-bugs.md#qt-webengine-headers-set-on-a-request-after-a-redirect-are-ignored) that the app sets on a request that follows a redirect. So the first request of a sign-in that a redirect starts has the usual user agent, which Google accepted, and the first request after Google sends the user back to a site names the engine. The requests after it do not.
- **JavaScript.** A script in the profile shows the same user agent in `navigator.userAgent` and `appVersion` on these origins, in every frame. Workers keep the usual one.
- **With a page's own identity**, the [mobile version](#mobile-version) and the [newer Chrome version](#reported-chrome-version) do not change what these origins are told. The mobile version's column width stays.
- **Plugin pages** have profiles of their own and are not affected.

### Known risk: sign-in in an embedded browser

Some identity providers, Google in particular, refuse to sign in inside an embedded browser. Workarounds: sign in with email and password or an email code, or use [Open in Browser](#opening-pages-in-the-browser) for that site. The pages are set up as Mirante's, so the sites whose sign-in works in Mirante work here too. M3 checks this by hand before more is built.

**Google.** Google has blocked sign-in from embedded browser frameworks on purpose since January 2021. Its page says "Couldn't sign you in. This browser or app may not be secure." Since 2026-12-29 the app reports its [real engine](#engine-identity) on Google's sign-in pages, and Google's check accepts it: a personal account signed in on macOS that day, with "Try another way" at the passkey step. Google can change the check at any time. To test it without an account, enter an address that does not exist: "Couldn't find this account" means that the browser was accepted.

What was seen and tried before that:

- The account decides, not the site. With Qt 6.10.3 (Chromium 134), on 2026-12-12, a personal Google account was refused both on the Google Cloud console and in claude.ai's "Continue with Google" popup. A work account in another profile signed in to other Google sites and to claude.ai. Work accounts often sign in through their company's own sign-in service, which skips Google's password page.
- Mirante's successful Google sign-ins, with Qt 6.8.3 on 2026-10-29, also used a work account.
- The user agent had no `QtWebEngine/<version>`, and [Report Newer Chrome Version](#reported-chrome-version) did not help. The version is not what Google checks.
- On macOS, Google refuses right after the email is entered. Its page offers only "Try again", with no other way to sign in.
- A passkey does not help. On Windows, on 2026-12-12, the app showed Windows' own passkey window; a passkey on a phone, through its QR code, was accepted, and Google still refused the personal account after it. On macOS, Qt WebEngine handles only physical security keys, through `QWebEngineWebAuthUxRequest`, which web pages do not handle; passkeys in iCloud Keychain or on a phone cannot be used.

If Google refuses again, the workaround is Open in Browser for that page, or [Open Only in Browser](#pages-that-open-only-in-the-browser) for its item. The app does not pose as another browser on Google's pages, which Google's rules forbid ([decision 0086](decisions/0086-no-other-browser-identity-for-google-sign-in.md)).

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

- Each tab of an open tab group has its own view. A tab group is open at most once, in the main window ([decision 0038](decisions/0038-one-shown-tab-group-with-a-breadcrumb.md)). An item in a [focus tab group](ui.md#focus) has a page there, and another in its home tab group while that tab group is open ([decision 0083](decisions/0083-an-item-in-focus-keeps-its-home-page.md)). The focus page is always loaded; the home page follows the hidden page limit.
- A view is made when its tab first loads (see [loading](ui.md#open-tab-groups)), and dropped when its tab or tab group closes.
- A change to the item's saved address does not reload the page. A change of the item's profile makes the page again in the new profile.

## Memory policy

A heavy page uses a few hundred MB, and a tab group can hold many pages.

- The current tab of each window is never unloaded while the window shows.
- Pages of focus tab groups are never unloaded by the limit below, and do not count as hidden pages for it.
- When more than a set number of loaded pages are hidden (12 by default), the ones hidden longest are unloaded. Their tabs stay, looking as loaded tabs do, and load again when shown. Mirante's `ViewPool` does this.
- An unloaded page remembers its current address, so it reloads where the user was, not at the saved address.
- A tab group that loads its tabs in stages stops before it would pass the limit, so it never unloads pages it has just loaded. See [decision 0021](decisions/0021-load-all-tabs-a-few-at-a-time.md).
- Markdown views are cheap and are never unloaded. Plugin views are heavy, and follow these rules as web pages do.
- While a window is minimised, the app is hidden (`Cmd+H` on macOS), or the app is hidden to the tray, the pages of that window that Chromium allows to freeze are frozen, as in Mirante's `PageFreezer`. They become active when the window shows again. See decisions [0029](decisions/0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md) and [0034](decisions/0034-tray-global-hotkey-and-start-at-sign-in.md).
- When the main window stays hidden longer than a set delay (5 minutes by default, a device setting), every page unloads: those of tab groups, focus tab groups and Inbox previews, and pages that play sound. Nothing loads while it stays hidden. When it shows again, the window comes first; then focus tab groups load their pages again in stages, and other pages load when shown. See [decision 0064](decisions/0064-unload-every-page-while-the-app-stays-hidden.md) and [decision 0113](decisions/0113-the-window-shows-before-its-unloaded-pages-load.md).

## Page behaviour

- **New tabs and windows.** A link that opens a new tab opens a [temporary tab](ui.md#temporary-tabs). A link opened in a new window, with "Open Link in Browser" in the page's menu or with Shift+click, opens in the browser, as [Open in Browser](#opening-pages-in-the-browser) does; a new window without an address still opens as a temporary tab. A window requested with a size, as OAuth sign-in does, opens in a dialog in the same profile. See [decision 0047](decisions/0047-new-windows-open-in-the-browser-and-links-can-be-added.md).
- **The page's menu** is Chromium's, with two changes on a link: "Open link in new window" reads "Open Link in Browser", and in a tab group "Add Link to Tab Group" follows it. That adds a web page item for an `http` or `https` link right of the page's item, in the page's profile, without showing it. From a temporary tab, the item goes where Keep would put that tab's item.
- **Permissions.** Clipboard access is asked once per site and profile, in a bar above the page. Notifications, camera, microphone, screen capture and location are denied without asking ([decision 0060](decisions/0060-notifications-denied-without-asking.md)). A site that was allowed notifications by an earlier version keeps that answer, since the profile stores it.
- **PDF files** open in the tab, in Chromium's PDF viewer. Every profile turns on plugins for this, since the viewer is a plugin.
- **Downloads** go straight to the download folder, the system's unless Settings chose another, as in Chrome, unless "Ask where to save each file" is on in [Settings](ui.md#settings). Every download, from any window and profile, then shows in the [Downloads window](ui.md#downloads). See [downloads](#downloads).
- **Load failure.** A network error shows a message with the error and a Reload button. A server's own error page, such as a 404 page, is shown as it is.
- **A page that stops**, for example because its process crashed, shows "The page stopped" and a Reload button.
- **Keys.** App shortcuts come first, also while a page has focus, except editing keys in a text field. Qt WebEngine does this by itself, so Mirante's `PageKeys` is not copied.

## Downloads

`ProfileManager` places each download of every profile, then hands the accepted download to `DownloadList`, the one list of the app. See decisions [0092](decisions/0092-one-downloads-window-for-the-app.md) and [0093](decisions/0093-downloads-save-straight-to-the-folder.md).

- **Where it goes.** Straight to the folder chosen in Settings, else the system's download folder, else the home folder, made if missing. A chosen folder that cannot be made or written gives way to the system's folder, and a warning is logged ([decision 0094](decisions/0094-a-setting-for-the-download-folder.md)). A name that a file there, or another download of this run, already has gets a number before its extension, as Chrome does: "report (1).pdf". A double extension such as ".tar.gz" stays whole. With "Ask where to save each file" on, a save dialog asks instead, starting in the download folder; cancelling it cancels the download.

- The list follows each download of this run: its bytes, its size, its speed over the last second, measured every second while it runs, so a stalled download shows no speed, and whether it runs, is paused, finished, was cancelled or failed, with Qt WebEngine's reason.
- A paused download, or one that failed in this run and that Qt WebEngine can resume, can go on. A failure that cannot be resumed, such as a missing file on the server, has no Retry. A download of an earlier run cannot: Qt WebEngine resumes only downloads of the running app.
- The list is kept in `downloads.json` in the web data folder, never synced: each download's address, path, start time, state and sizes, up to the newest 200. It is written when a download starts, changes state or is removed, not on each byte. A download still running when it is written is kept as cancelled, so after a crash or a quit it shows as cancelled.
- Removing a download from the list cancels it if it runs, and never deletes the file.
- A download whose profile is cleared or removed while it runs ends as cancelled.
- Plugin profiles cancel every download, so plugin downloads never reach the list.

## Mobile version

A web page item can show its site's mobile version, from **Mobile Version** in the tab's context menu or the check box in the item dialog. It is kept in the item as `mobile`, so it is synced. See [decision 0041](decisions/0041-mobile-version-of-a-page.md).

- **Requests.** A request interceptor set on that page only sends the reduced user agent of Chrome on Android, with this Chromium's major version or the page's [newer Chrome version](#reported-chrome-version), and `Sec-CH-UA-Mobile: ?1` and `Sec-CH-UA-Platform: "Android"`. The page stays in its profile, with its logins.
- **JavaScript.** A script that runs before the page's own, in every frame, shows the same user agent in `navigator.userAgent`, `appVersion`, `platform` and `userAgentData`, and a screen 412 by 915 pixels.
- **Width.** The page is shown in a column 412 CSS pixels wide, `412 × zoom` device-independent pixels, centred on the window's background, and never wider than the area. Scroll bars are hidden, as on a phone. The load failure message stays at full width.
- **Switching** reloads the page at its current address, bypassing the cache. An unloaded page takes the version when it loads.
- **Limits.** Touch is not emulated, so `(pointer: coarse)` and `(hover: none)` still report a mouse, and the page ignores its `<meta name="viewport">` tag. Workers keep the desktop values. A site with a separate mobile address may stay on it after switching back; Back to Saved returns. A temporary tab is always in the desktop version, and Open in Browser opens the browser's own version.

## Plugin pages

A [plugin](plugins.md) item's tab shows the plugin's page. It is a web page like the others, but the app serves it and keeps it in a sandbox. See decisions [0071](decisions/0071-a-sandboxed-profile-per-plugin.md) and [0072](decisions/0072-one-bridge-method-for-the-plugin-api.md), and the [plugin system research](research/plugin-system.md#the-sandbox).

While plugins are off, the app reads no plugin, makes no plugin profile, and serves nothing. Turning them off unloads every plugin page; profiles already made stay unused until the app quits.

### Where plugins come from

`PluginLibrary` (in `src/plugins/`) holds the plugins of this computer: the files installed in `plugins.d` of the web data folder, one `<plugin id>.mpplugin` each, and the [debugging folders](plugins.md#debugging-folders) kept in the device settings. See [data model](data-model.md#device-settings).

- When plugins are turned on, the installed files are read on the library's own threads, so large files do not stall the start. Until they are read, plugin tabs show "Loading plugins…".
- Each file is read once into memory, checked against the [archive rules](plugins.md#archive-rules), and kept as a `PluginSnapshot` that never changes. Files are never unpacked to disk, and never read again for a request. Installing reads the new file and replaces the snapshot; the pages of that plugin then load again from the new one.
- A debugging folder is read again into a new snapshot before each page load of its plugin.
- Only the app writes `plugins.d`, so the folder is not watched.

### The `mirante-plugin` scheme

`plugins::registerScheme()` (in `src/web/PluginScheme.cpp`) registers the scheme `mirante-plugin` before `QApplication` is made, as Qt requires. Its flags are `SecureScheme`, so a page is a secure context, and `FetchApiAllowed`, so a page can `fetch()` its own files. It has no `LocalAccessAllowed`, `ServiceWorkersAllowed`, `ContentSecurityPolicyIgnored` or `CorsEnabled`. Module scripts as Vite builds them load without `CorsEnabled`.

`PluginSchemeHandler` serves one plugin, at `mirante-plugin://<plugin id>/<path>`:

- Only `GET` requests whose host is the plugin's id are served; others fail with `UrlInvalid`.
- `/` serves the manifest's entry. Any other path is percent-decoded and used only as the name of a file of the snapshot, never as a path on disk, so `..` or an encoded `/` can only miss. A missing file fails with `UrlNotFound`. The page's `fetch()` then sees 404, but the body never ends, because of a [Qt WebEngine bug](external-bugs.md#qt-webengine-a-failed-scheme-request-gives-fetch-a-body-that-never-ends).
- `/_mirante/` is the app's own: `/_mirante/api.js` is the plugin API, from the resource `:/plugin-api/api.js`, and `/_mirante/qwebchannel.js` is Qt's `qwebchannel.js`. The [style kit](plugins.md#the-style-kit) is there too: `/_mirante/theme-1.css`, made at each request from the application's palette and font, and `/_mirante/ui-1.css`, from `:/plugin-api/ui-1.css`. A plugin file under `_mirante/` is never served.
- The handler asks for the snapshot to serve once per request, through `PluginLibrary::served()`, which never reads. It is the snapshot that the last page load of the plugin was given, so one request never mixes files of two reads.
- The MIME type comes from the name's extension: `html`, `js`, `mjs`, `css`, `json`, `svg`, `png`, `jpg`, `jpeg`, `gif`, `webp`, `ico`, `woff`, `woff2`, `ttf` and `txt`; anything else is `application/octet-stream`.
- Every reply carries the content security policy below.

### Plugin profiles

`PluginProfiles` (in `src/web/`) makes one `QWebEngineProfile` per plugin id, on first use:

- **Off the record.** No storage name, no HTTP cache, no persistent cookies. A plugin shares no cookies, cache or storage with the login profiles or with other plugins, and nothing outlives the app. Lasting data goes in the item's `data`.
- **User agent.** The app's, as the login profiles have it.
- **The scheme handler** of that plugin only.
- **A request interceptor** that blocks every request whose scheme is not `mirante-plugin` or whose host is not the plugin's id, compared as parts of the URL, never as text. WebSocket connections reach it too. `data:` and `blob:` addresses do not reach interceptors; the content security policy limits them.
- **No downloads.** A download request is cancelled.
- Profiles live as long as the app: plugins belong to the computer, not to a workspace.

Inspect's developer tools page lives in an off-the-record profile of its own, never the plugin's, since the plugin's interceptor would block `devtools://`.

### The sandbox

A plugin page runs in Chromium's renderer sandbox, as every page does. `PluginPage` (in `src/web/`) and the profile add these limits. They hold even though the user trusts their own plugins: they bound what a bug, or crafted `data`, can make a plugin do.

| Limit | How |
|---|---|
| No network from the page | The profile's interceptor. Images, scripts, styles and fonts must be files of the plugin. The page reaches its listed hosts only through the API's `fetch`, which the app makes: see [plugin requests](#plugin-requests-and-secrets). |
| No navigation | `acceptNavigationRequest` accepts only `mirante-plugin://<plugin id>/`, compared as parts. A refused link is not opened elsewhere either: plugins open links through the API. |
| No windows | `createWindow` returns none. `JavascriptCanOpenWindows` and `NavigateOnDropEnabled` are off, and `DnsPrefetchEnabled` stays off. |
| No permissions | Every permission request is denied without asking, and so are file system access, screen sharing, WebAuthn and protocol handler requests. |
| No service workers | The scheme does not allow them. |
| WebRTC limited | `WebRTCPublicInterfacesOnly` is on, and a script injected at document creation, in every frame, removes `RTCPeerConnection`, `webkitRTCPeerConnection` and `RTCDataChannel` before the page's own scripts run. This is best effort: the tests record that a new frame's `contentWindow` still has `RTCPeerConnection`. |
| Content security policy | `default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; connect-src 'self'; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'; webrtc 'block'`, on every reply, scripts included. It allows no inline script, no `eval` and no WebAssembly. `webrtc 'block'` is not enforced by the Chromium of Qt 6.10. The interceptor is the real boundary; the policy is a second layer. |
| Limits on the API | The page reaches the app only through one `QWebChannel` object, `PluginBridge`, which checks the rate, the method, the permission and the arguments of each call, in that order. `fetch` needs the manifest's `fetch` permission, `secrets.*` its `secrets` permission, `tabs.list` its `tabs` permission, and `accounts.*` and `fetch` with an `account` the `accounts` permission; the other calls need none. |

Console messages reach the app's log, with the plugin's id, only for plugins from debugging folders.

**What the sandbox does not stop.** It protects the user from a plugin's mistakes, not from a plugin written to do harm. Such a plugin can reach the network through WebRTC in a new frame. `<link rel="preconnect">` and `<link rel="dns-prefetch">` do not reach the interceptor, and a DNS lookup can carry a few bytes. That is why installing a plugin is the trust decision ([decision 0069](decisions/0069-installing-is-the-only-trust-decision.md)).

### Plugin requests and secrets

The API's `fetch`, `secrets` and `accounts` calls are served by three objects that `main.cpp` makes, whether plugins are on or off; they do nothing until a page calls them. The rules plugin authors see are in [writing plugins](plugins.md#fetch); the code plan is [m8-plugins-network.md](plans/m8-plugins-network.md).

- **`PluginNetwork`** (in `src/web/`) makes every `fetch` with one `QNetworkAccessManager`. Each request loads and saves no cookies, uses no cache, reuses no credentials, and sends the plugin profiles' user agent. Redirects are followed by hand, each one checked again against the manifest's hosts by `PluginFetchRules` (in `src/plugins/`), which also checks every request before it is sent. Certificate errors are never ignored. Each plugin has a queue: at most 4 requests run at once, and at most 100 wait. A timer per request measures its time limit from when it leaves the queue to its last byte, across redirects. An answer over 10 MB is stopped. When a page unloads, its requests are cancelled and their answers dropped.
- **`PluginSecrets`** (in `src/web/`) checks each secrets call, keeps the names of a plugin's secrets per workspace in device settings, and the values in the system's key store through `KeychainStore`, which wraps QtKeychain under the service "Mirante Pages plugins". Store jobs run one at a time, in order, so a job that waits for the key store to ask the user holds every later one; nothing times them out, since moving on would break the order of the index and the store. Names are kept in lower case, since Windows compares them without case. A name is added to the index before its value is written, and removed after its value is deleted, so **Forget Secrets** always finds every value. QtKeychain's plain-text fallback stays off: without a key store, the calls fail. `MainWindow` tells it the open workspace's id, which a page reads once when it loads.
- **`PluginAccounts`** (in `src/web/`) keeps the accounts that plugins share ([decision 0106](decisions/0106-plugins-share-accounts-that-the-app-keeps.md)): their fields per workspace in device settings, under `plugins/accounts/`, and their tokens through `PluginSecrets`, in the same queue, under the id `_accounts`, which no plugin can have. For a `fetch` with an `account`, `PluginBridge` finds the account with `PluginAccountRules`, reads its token, and adds the header before `PluginNetwork` gets the request; the page gets only the answer. `followRedirect()` drops that header when the host changes. An account whose host changes needs its token typed again, so a token goes only to the host it was entered for. `accounts.request` reaches `MainWindow`, which shows `AccountDialog`.

## Opening pages in the browser

The user can open the current page, or all web pages of a tab group, in the browser. See [decision 0087](decisions/0087-open-in-browser-and-open-in-chrome.md).

1. **Open in Browser** opens the pages in the system's default browser. The app calls `QDesktopServices::openUrl()` once per address. The browser opens each as a tab, without a tab group. The app needs no code to find a browser.
2. **Open in Chrome** is offered while the extension is connected. The app sends `openTabs` to the extension (see [the protocol](browser-extension.md#protocol)). Chrome opens the pages in its last focused window and brings it to the front. A whole tab group opens as a new Chrome tab group with the same name and colour.

Only `http` and `https` addresses are sent. The page opens without its state: the browser has its own logins, so a page that needs a login asks for it there.

### Pages that open only in the browser

A web page item can open only in the browser, for a site that does not work in the app, such as a Google page for a personal Google account (see [the known risk](#known-risk-sign-in-in-an-embedded-browser)). It is **Open Only in Browser** in the tab's context menu, or the check box "Open only in the browser" on the item dialog's Advanced tab, kept in the item as `browserOnly`, so it is synced. See [decision 0089](decisions/0089-pages-that-open-only-in-the-browser.md).

- **The tab** loads no page. Its body shows the site's host, the line "This page opens only in the browser.", an **Open in Browser** button, an **Open in Chrome** button while the extension is connected, and how to show the page in the app again. Selecting the item in the sidebar shows this body, as for any item.
- **The toolbar** holds the saved address, read only, Copy Address and Open in Browser. `Ctrl+Shift+O` opens the saved address, as in a page's toolbar.
- **The buttons** open the saved address as the menus' entries do: Open in Browser in the default browser, Open in Chrome through the extension.
- **No page.** The view is light, like a note's: staged loading and the pool of hidden pages skip it, and the tab's menu has no Reload or Back to Saved. Copy Address, Open in Browser on a tab group, and the other commands use the saved address.
- **Switching** makes the tab's view again. Turned off, the page loads at its saved address once its tab shows.
- **Switching** in a [focus tab group](ui.md#focus), which keeps all its pages loaded, loads the page at once.
- Temporary tabs and Inbox previews always show their page.
