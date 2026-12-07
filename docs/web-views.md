# Web views

Web pages use Qt WebEngine, which embeds Chromium. Most rules here are copied from Mirante's [web views](https://github.com/rrgmc/mirante-core/blob/master/docs/web-views.md), with the code that implements them.

## Profiles

Each [profile](data-model.md#profile) of the open workspace has its own `QWebEngineProfile`, with storage name `<workspace id>_p-<profile id>`. Pages in different profiles cannot see each other's logins. See [decision 0008](decisions/0008-profiles-as-in-mirante.md).

- **Persistent.** Cookies, local storage and site permissions are kept on disk, with `ForcePersistentCookies`, so logins survive restarts.
- **User agent.** Chromium's user agent without the `QtWebEngine/<version>` part, so sites see an ordinary Chromium.
- **Location.** `profiles/<workspace id>/p-<profile id>` in the app's local data folder. Never synced: the user logs in once per profile on each computer.
- **One process per web data folder.** A `.lock` file in the `profiles` folder stops a second instance. A second start hands its request, such as a workspace to open, to the running instance and exits.
- **Deleting or clearing a profile** removes its logins on this computer, as in Mirante.
- Profiles separate logins. They are not a security sandbox: all pages run in the same Chromium processes.

### Known risk: sign-in in an embedded browser

Some identity providers, Google in particular, refuse to sign in inside an embedded browser. Workarounds: sign in with email and password or an email code, or use [Open in Chrome](#opening-pages-in-chrome) for that site. M3 tests sign-in to the sites the user needs before more is built.

## Views

- Each tab of an open tab group has its own view. If one item is open in two windows, through two open copies of a tab group, each has its own page.
- A view is made when its tab first loads (see [loading](ui.md#open-tab-groups)), and dropped when its tab or tab group closes.
- A change to the item's saved address does not reload the page. A change of the item's profile makes the page again in the new profile.

## Memory policy

A heavy page uses a few hundred MB, and a tab group can hold many pages.

- The current tab of each window is never unloaded.
- When more than a set number of loaded pages are hidden (12 by default), the ones hidden longest are unloaded. Their tabs stay, with a dimmed icon, and load again when shown. Mirante's `ViewPool` does this.
- An unloaded page remembers its current address, so it reloads where the user was, not at the saved address.
- Markdown views are cheap and are never unloaded.
- While the app is hidden, pages that Chromium allows to freeze are frozen, as in Mirante's `PageFreezer`.

## Page behaviour

- **New tabs and windows.** A link that opens a new tab or window opens a [temporary tab](ui.md#temporary-tabs). A window requested with a size, as OAuth sign-in does, opens in a dialog in the same profile.
- **Permissions.** Clipboard access and notifications are asked once per site and profile, in a bar above the page. Camera, microphone, screen capture and location are denied without asking.
- **Downloads** ask where to save, starting in the system's download folder.
- **Load failure.** A network error shows a message with the error and a Reload button. A server's own error page, such as a 404 page, is shown as it is.
- **A page that stops**, for example because its process crashed, shows "The page stopped" and a Reload button.
- **Keys.** App shortcuts come first, also while a page has focus, except editing keys in a text field.

## Opening pages in Chrome

The user can open the current page, or all web pages of a tab group, in Chrome. See [decision 0014](decisions/0014-open-in-chrome-through-the-extension.md).

1. **Through the extension**, when it is connected. The app sends `openTabs` to the extension (see [the protocol](browser-extension.md#protocol)). Chrome opens the pages in the last focused window and brings it to the front. A whole tab group opens as a new Chrome tab group with the same name and colour.
2. **By starting Chrome**, when the extension is not connected. The app runs Chrome with the addresses as arguments. Chrome opens them in a new window of its last used profile, without a tab group.
   - macOS: `open -a "Google Chrome" <url>…`.
   - Windows: `chrome.exe <url>…`, found under `App Paths` in the registry.
   - Linux: `google-chrome <url>…`, or `chromium`, found on `PATH`.
   - The path can be set by hand in [settings](ui.md#settings).
3. **The system's default browser**, with `QDesktopServices::openUrl()`, when Chrome is not found. A message says so once.

Only `http` and `https` addresses are sent. The page opens without its state: Chrome has its own logins, so a page that needs a login asks for it there.
