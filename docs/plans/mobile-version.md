# Mobile version: code plan

A web page item can show its site's mobile version. See [decision 0041](../decisions/0041-mobile-version-of-a-page.md). The checks by hand are in [mobile-version-checks.md](mobile-version-checks.md).

## What the user sees

- The tab's context menu has **Mobile Version**, with a check mark. It is shown for web page items, alone or among the selected tabs, and not for notes or temporary tabs. It is checked when every selected web page item is in mobile version. Choosing it sets all of them to the opposite.
- A page in mobile version is shown in a column 412 CSS pixels wide, centred on the window's background, without scroll bars. The column is `412 × zoom` pixels wide, and fills the area when the area is narrower.
- Switching reloads the page at its current address, bypassing the cache. The saved address does not change.
- The setting is kept in the item's configuration as `mobile: true`, and removed when off. Duplicate copies it, since it copies the configuration.

Added after the first version, at the user's request: a check box in the item dialog, and **Reset Zoom** in the tab's context menu, enabled while a selected web page item keeps a zoom. Both change the item's configuration, which the views follow. `ItemKind` has `hasZoom()` for the menu, and `showsMobileVersion()`, `withMobileVersion()`, `hasSavedZoom()` and `withoutZoom()` read and change the keys.

## New: `src/web/MobileMode.h` and `.cpp`

The values a page in mobile version shows, and the interceptor that sends them.

- `constexpr int kMobileWidth = 412;` The width, in CSS pixels, of a common Android phone.
- `QString mobileUserAgent(const QString &chromiumVersion)`: the reduced user agent of Chrome on Android, with the major version of `chromiumVersion`: `Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/<major>.0.0.0 Mobile Safari/537.36`. The caller passes `qWebEngineChromiumVersion()`. Pure.
- `int mobileColumnWidth(double zoom)`: `qRound(kMobileWidth * zoom)`. Pure.
- `QString mobileScript(const QString &userAgent)`: the JavaScript that runs before the page's own. It defines getters on `Navigator.prototype` for `userAgent`, `appVersion` (the user agent without `Mozilla/`) and `platform` (`Linux armv81`), and on `Screen.prototype` for `width`, `availWidth` (412), `height` and `availHeight` (915). It replaces `navigator.userAgentData` with an object that keeps the real `brands`, has `mobile: true` and `platform: "Android"`, and whose `getHighEntropyValues()` and `toJSON()` give the same values, with `model: ""` and `platformVersion: "10.0.0"`. It does nothing when the getters cannot be defined. Touch values are left alone (see the decision).
- `class MobileRequestInterceptor : public QWebEngineUrlRequestInterceptor`: made with the user agent. `interceptRequest()` sets `User-Agent`, `Sec-CH-UA-Mobile: ?1` and `Sec-CH-UA-Platform: "Android"` on every request of its page.

The file is shared by all systems.

## Changed

### `WebPage`

- `void setMobile(bool on)` and `bool isMobile() const`. On: makes a `MobileRequestInterceptor` as the page's child and sets it with `setUrlRequestInterceptor()`; inserts a `QWebEngineScript` named `mirantepages-mobile`, at `DocumentCreation`, in `MainWorld`, with `runsOnSubFrames` set; and turns off `QWebEngineSettings::ShowScrollBars`. Off: undoes each. It does not reload; the caller does.

### `PageArea`

- `void setColumnWidth(int pixels)`: 0 shows the view at full width, as now. Otherwise the view sits in a centred column of that width, at most the area's width, on the window's background colour. The failure message stays full width.
- `void reload(bool bypassCache = false)`: as now, with `ReloadAndBypassCache` when asked. After a failed load it still loads the address that failed.

### `WebView`

- `mobileOf(config)`: `config.value("mobile").toBool()`. `Private::mobile` holds it.
- `ensureArea()` calls `page->setMobile(mobile)` and `area->setColumnWidth(mobile ? mobileColumnWidth(zoom) : 0)` before the page loads anything.
- `applyZoom()` updates the column width while in mobile version.
- `configChanged()`: when `mobile` changed and the page exists, applies it as above, then `area->reload(true)` if the page has an address. An unloaded view only keeps the value.
- `bool isMobile() const`, for tests.

### `ItemKind` and `WebKind`

- `ItemKind::hasMobileVersion()`, false by default; `WebKind` gives true. The menu asks this instead of testing the kind's id.
- `WebKind::viewKeys()` adds `mobile`, so a change reaches `configChanged()` instead of making the view again, and the page keeps its history.

### `TabGroupView`

- `addMobileAction(menu, ids)`, called from `fillMenu()` and `fillSelectionMenu()` after `addPageActions()`. It takes the ids that are not temporary and whose item's kind has a mobile version. With none, it adds nothing. Otherwise it adds the checkable action and a separator. Choosing it inserts or removes `mobile` in each item's configuration through `services.actions.setItemConfig()`.

## Tests

| Executable | Checks |
|---|---|
| `web/tst_mobile_mode` (new) | `mobileUserAgent()` format and major version; `mobileColumnWidth()`; a page with `setMobile(true)` that loads from a local `QTcpServer` sends the Android user agent and `Sec-CH-UA-Mobile: ?1` for the page and for an image in it; `navigator.userAgent`, `navigator.userAgentData.mobile`, `navigator.platform` and `screen.width` read through `runJavaScript()`, in the page and in an iframe; after `setMobile(false)` and a reload, the desktop values are back |
| `web/tst_page_area` | a column width centres the view at that width; 0 restores the full width; the column is never wider than the area; `reload(true)` after a failed load loads the failed address |
| `kinds/tst_web_view` | `mobile` in the configuration applies before the first load; a configuration change switches and reloads a loaded page, and only keeps the value in an unloaded one; the zoom changes the column width; a configuration without `mobile` is desktop |
| `ui/tst_tab_group_view` | the menu shows Mobile Version for a web page item, not for a note or a temporary tab; the check mark for one, all and some of the selected items; choosing it writes `mobile: true` to each, and choosing it again removes the key |

## Order of work

1. **Prove the interceptor first.** Write `MobileMode` and `WebPage::setMobile()` with `tst_mobile_mode`. If Qt 6.10.3 ignores a `User-Agent` set by the interceptor, stop and report: the decision then needs the user's view, since only the script and the width would remain.
2. `PageArea` column and `reload(bool)`, with its tests.
3. `WebView`, `ItemKind` and `WebKind`, with their tests.
4. `TabGroupView` menu, with its tests.
5. Documents and changelog, below.
6. `task test` and `task test PRESET=release`, then the checks by hand.

## Documents to update with the code

- `docs/item-kinds.md`: the `mobile` key in the web page table.
- `docs/ui.md`: Mobile Version in the tab's context menu.
- `docs/web-views.md`: a "Mobile version" section with what is sent, the column, and the limits from the decision.
- `docs/architecture.md`: `MobileMode` in the `web` area, and `tst_mobile_mode` in the test list.
- `changelog.d/`: an "added" fragment.
