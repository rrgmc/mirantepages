# Decision records

Each file records one design decision: what was decided, what else was considered, and why. A record is not rewritten after it is accepted. A later change gets a new record that supersedes it, and the old one's status becomes "Superseded by NNNN". The format is Mirante's.

"Proposed" records were made while writing the plan and wait for the user's review.

## Index

| No. | Decision | Status |
|---|---|---|
| [0001](0001-qt6-in-its-own-repository.md) | Qt 6 in its own repository, copying from Mirante | Accepted; Qt version by 0023, C++ standard by 0051 |
| [0002](0002-files-in-a-synced-folder.md) | One JSON file per entity in a synced folder | Accepted |
| [0003](0003-tab-groups-only-in-tasks.md) | Tab groups live only in tasks | Accepted |
| [0004](0004-tab-groups-and-items-in-the-task-file.md) | Tab groups and items are stored in their task's file | Proposed |
| [0005](0005-item-kinds-in-an-internal-registry.md) | Item kinds in an internal registry | Accepted |
| [0006](0006-several-open-tab-groups-as-top-tabs.md) | Several open tab groups, as top tabs | Superseded by 0038 |
| [0007](0007-saved-address-changes-only-on-request.md) | The saved address changes only on request | Accepted |
| [0008](0008-profiles-as-in-mirante.md) | Login profiles, as in Mirante | Accepted |
| [0009](0009-three-platforms.md) | macOS, Windows and Linux | Accepted |
| [0010](0010-native-messaging-for-the-extension.md) | The extension talks to the app through native messaging | Accepted |
| [0011](0011-english-only-first.md) | English only in the first version | Accepted |
| [0012](0012-extension-sends-tabs-selections-and-chrome-groups.md) | The extension sends the current tab, the selected tabs or a Chrome tab group | Accepted |
| [0013](0013-destination-picker-and-inbox.md) | A destination picker, and an Inbox | Accepted |
| [0014](0014-open-in-browser-through-the-extension.md) | Open in the browser through the extension, else the default browser | Superseded by 0087 |
| [0015](0015-name-mirante-pages.md) | Name the app Mirante Pages | Accepted |
| [0016](0016-closing-a-tab-removes-the-item-after-confirmation.md) | Closing a tab removes the item, after confirmation | Superseded by 0039 |
| [0017](0017-extension-for-chrome-only.md) | The extension is for Chrome only | Accepted |
| [0018](0018-extension-loaded-unpacked-from-the-app.md) | The extension is loaded unpacked from the app's folder | Accepted; it reloads itself after an update by 0115 |
| [0019](0019-import-chrome-open-tab-groups.md) | Import Chrome's open tab groups through the extension | Accepted |
| [0020](0020-no-priority-or-focus.md) | No priority and no Focus view | Accepted |
| [0021](0021-load-all-tabs-a-few-at-a-time.md) | An opened tab group loads all its tabs, a few at a time | Accepted |
| [0022](0022-mirante-look.md) | Mirante's look, through its `AppStyle` | Accepted |
| [0023](0023-qt-6-10.md) | Qt 6.10 instead of 6.8 LTS | Accepted |
| [0024](0024-qt-from-qt-root-dir-and-modules-when-used.md) | Qt found through `QT_ROOT_DIR`, and Qt modules added when first used | Accepted |
| [0025](0025-trash-as-a-list-in-a-top-tab.md) | The trash is a list in a top tab | Proposed; shown in place of a top tab by 0038 |
| [0026](0026-a-new-tab-is-a-page-without-an-address.md) | A new tab is a web page item without an address | Proposed |
| [0027](0027-detached-windows-close-their-tab-groups.md) | One window per open tab group, and closing a window closes its tab groups | Superseded by 0038 |
| [0028](0028-bin-folder-as-in-mirante.md) | A bin folder in each build, as in Mirante | Accepted |
| [0029](0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md) | Freeze the pages of minimised windows and of a hidden app | Proposed |
| [0030](0030-packages-from-cmake-install-and-cpack.md) | Packages from `cmake --install` and CPack, as in Mirante | Proposed |
| [0031](0031-releases-from-a-version-tag.md) | Releases from a version tag, built and signed on GitHub Actions | Proposed |
| [0032](0032-changelog-fragments.md) | Changelog fragments in `changelog.d` | Proposed; no fragment required by CI by 0077 |
| [0033](0033-tiered-ci.md) | Tiered CI: Linux on a branch, every system on master | Superseded by 0108 |
| [0034](0034-tray-global-hotkey-and-start-at-sign-in.md) | A tray icon, a global hotkey and starting at sign-in, as in Mirante | Proposed |
| [0035](0035-app-icon-monte-with-a-bookmark.md) | The app icon is Mirante's "Monte" with a bookmark, in teal | Proposed |
| [0036](0036-macos-bin-folder-signed-ad-hoc.md) | The macOS copy in the bin folder is signed ad hoc | Proposed |
| [0037](0037-select-several-tabs-as-in-chrome.md) | Select several tabs, as in Chrome | Proposed; several rows of any kind dragged by 0040 |
| [0038](0038-one-shown-tab-group-with-a-breadcrumb.md) | One tab group shown at a time, with a breadcrumb | Proposed |
| [0039](0039-tabs-do-not-remove-items.md) | Tabs have no close button; items are removed in the sidebar only | Proposed |
| [0040](0040-select-several-sidebar-rows-of-one-kind.md) | Select several sidebar rows of one kind | Proposed |
| [0041](0041-mobile-version-of-a-page.md) | A page can show its mobile version | Proposed |
| [0042](0042-open-links-as-a-browser.md) | Mirante Pages opens links as a browser, through the destination picker | Proposed; the picker starts at the Inbox by 0065 |
| [0043](0043-appearance-setting.md) | Settings can choose a light or dark appearance | Proposed |
| [0044](0044-main-window-comes-to-the-current-desktop.md) | The main window comes to the current desktop | Proposed |
| [0045](0045-task-colours-and-any-colour-for-tab-groups.md) | Tasks have an optional colour, and tab groups may have any colour | Proposed |
| [0046](0046-imported-titles-stay-as-chrome-showed-them.md) | Imported titles stay as Chrome showed them | Proposed |
| [0047](0047-new-windows-open-in-the-browser-and-links-can-be-added.md) | New windows open in the browser, and the page's menu can add a link to the tab group | Proposed |
| [0048](0048-temporary-tabs-after-the-items-with-a-separator.md) | Temporary tabs go after the items, behind a separator | Proposed |
| [0049](0049-custom-item-icons.md) | Items may have a custom icon: a brand logo or an image file, per item or per host | Proposed |
| [0050](0050-master-only-through-pull-requests.md) | `master` takes changes only through pull requests with a passing `CI result` | Accepted; when CI runs, and which pull requests, by 0108 |
| [0051](0051-cpp20-and-cmake-3-25.md) | C++20 and CMake 3.25 | Accepted |
| [0052](0052-check-for-updates-with-personal-ai-shared.md) | Check for updates with personal-ai-shared's update-check | Proposed |
| [0053](0053-the-windows-setup-closes-the-running-app.md) | The Windows setup closes the running app | Accepted |
| [0054](0054-profile-setting-to-report-a-newer-chrome-version.md) | A profile setting reports a newer Chrome version | Superseded by 0058 |
| [0055](0055-a-toolbar-across-the-top-of-the-window.md) | A toolbar across the top of the window | Proposed |
| [0056](0056-focus-tab-groups-of-item-references.md) | Focus tab groups hold references to items | Proposed; two pages per item in focus by 0083 |
| [0057](0057-the-breadcrumb-on-a-band-with-a-chip.md) | The breadcrumb on a band, with a chip on the shown tab group | Proposed |
| [0058](0058-each-page-can-report-a-newer-chrome-version.md) | Each page can report a newer Chrome version | Proposed |
| [0059](0059-favorites-as-a-flag-on-items.md) | Favorites are a flag on items, listed like the Inbox | Proposed |
| [0060](0060-notifications-denied-without-asking.md) | Notifications are denied without asking | Proposed |
| [0061](0061-the-popup-says-where-pages-are-saved.md) | The popup says where the pages to send are saved | Proposed |
| [0062](0062-no-workarounds-for-one-site.md) | No workarounds for one site | Proposed |
| [0063](0063-a-pinned-app-stays-in-the-dock-while-hidden.md) | An app kept in the Dock stays there while hidden | Superseded by 0116 |
| [0064](0064-unload-every-page-while-the-app-stays-hidden.md) | Unload every page while the app stays hidden | Proposed |
| [0065](0065-links-from-other-apps-start-at-the-inbox.md) | Links from other apps start at the Inbox | Proposed |
| [0066](0066-guard-qt-accessibility-on-macos.md) | Guard Qt's accessibility on macOS | Proposed |
| [0067](0067-plugins-are-pages-in-one-item-kind.md) | Plugins are web pages in one general item kind | Accepted |
| [0068](0068-plugins-installed-on-each-computer.md) | Plugins are zip files installed on each computer, and the workspace lists them | Accepted |
| [0069](0069-installing-is-the-only-trust-decision.md) | Installing a plugin is the only trust decision | Accepted |
| [0070](0070-plugin-versions-are-semver.md) | Plugin versions are SemVer, and are compared | Accepted |
| [0071](0071-a-sandboxed-profile-per-plugin.md) | Plugin pages run in a sandboxed profile per plugin | Accepted |
| [0072](0072-one-bridge-method-for-the-plugin-api.md) | The plugin API is one QWebChannel object with one call method | Accepted |
| [0073](0073-debugging-folders-outside-workspaces.md) | Debugging folders, outside every workspace, are the only unpacked plugins | Accepted |
| [0074](0074-plugin-secrets-in-the-system-key-store.md) | Plugin secrets are kept in the system's key store | Accepted |
| [0075](0075-kinds-offer-several-new-item-choices.md) | An item kind can offer several entries for new items | Accepted |
| [0076](0076-miniz-and-qtkeychain.md) | miniz for zip files, and QtKeychain for secrets | Accepted |
| [0077](0077-no-fragment-required-by-ci.md) | CI does not require a changelog fragment | Proposed |
| [0078](0078-plugins-are-experimental-and-off-by-default.md) | Plugins are experimental, and off by default | Superseded in part by 0081 |
| [0079](0079-plugin-developer-mode.md) | Debugging folders need plugin developer mode | Accepted |
| [0080](0080-a-style-kit-for-plugin-pages.md) | The app serves an optional style kit to plugin pages | Accepted |
| [0081](0081-plugins-are-no-longer-experimental.md) | Plugins are no longer experimental, and stay off by default | Accepted |
| [0082](0082-a-dock-click-can-hide-the-app.md) | A click on the Dock icon can hide the app | Superseded in part by 0112 |
| [0083](0083-an-item-in-focus-keeps-its-home-page.md) | An item in focus keeps its page in its home tab group | Proposed |
| [0084](0084-recent-changed-and-opened-items.md) | Recent lists changed and opened items in two tabs | Proposed |
| [0085](0085-a-group-filter-in-the-toolbar.md) | A group filter in the toolbar | Proposed |
| [0086](0086-no-other-browser-identity-for-google-sign-in.md) | No other browser's identity for Google sign-in | Proposed; signing in inside the app by 0114 |
| [0087](0087-open-in-browser-and-open-in-chrome.md) | Open in Browser uses the default browser, and Open in Chrome the extension | Accepted |
| [0088](0088-advanced-settings-on-their-own-tab.md) | Advanced settings of the item dialog on their own tab | Accepted |
| [0089](0089-pages-that-open-only-in-the-browser.md) | Pages that open only in the browser | Proposed |
| [0090](0090-a-middle-click-shows-the-new-tab.md) | A middle click on a link shows the new tab, and Shift leaves it behind | Accepted |
| [0091](0091-page-icons-cached-per-page.md) | Page icons cached per page, with the host's as a fallback | Accepted |
| [0092](0092-one-downloads-window-for-the-app.md) | One downloads window for the whole app, as Chrome's downloads list | Proposed; saving without a dialog by 0093 |
| [0093](0093-downloads-save-straight-to-the-folder.md) | Downloads save straight to the download folder, as in Chrome | Proposed; a chosen folder by 0094 |
| [0094](0094-a-setting-for-the-download-folder.md) | A setting chooses the download folder, as Chrome's Location | Proposed |
| [0095](0095-a-focus-tab-group-chooses-its-group.md) | A focus tab group's group is chosen in its dialog | Proposed |
| [0096](0096-an-unhide-counts-as-becoming-active.md) | An unhide counts as becoming active for a Dock click | Superseded by 0112 |
| [0097](0097-a-history-menu-and-back-and-forward.md) | A History menu, and Back and Forward through what was shown | Accepted |
| [0098](0098-show-a-saved-page-in-the-app.md) | The popup shows a saved page in the app | Accepted |
| [0099](0099-add-to-says-where-links-are-saved.md) | "Add to" says where links are saved | Accepted |
| [0100](0100-a-window-lists-duplicate-pages.md) | A window lists duplicate pages, to remove the extra copies | Proposed |
| [0101](0101-the-window-keeps-a-place-per-monitor-setup.md) | The main window keeps a place per monitor setup | Proposed |
| [0102](0102-a-copy-with-its-own-web-data-says-so.md) | An instance with its own web data folder says so, and leaves the sign-in item alone | Proposed |
| [0103](0103-a-title-prefix-on-items.md) | An item's title can have a prefix of its own | Proposed |
| [0104](0104-shortcut-keys-that-open-items.md) | Shortcut keys open items, listed on a tab of Favorites | Proposed |
| [0105](0105-plugins-can-list-the-tabs-of-their-tab-group.md) | Plugins can list the tabs of their tab group | Accepted |
| [0106](0106-plugins-share-accounts-that-the-app-keeps.md) | Plugins share accounts that the app keeps | Accepted |
| [0107](0107-ci-can-be-paused.md) | CI can be paused, and `master` leaves macOS to the merge queue | Superseded by 0108 |
| [0108](0108-an-integration-branch-with-promotions.md) | Changes gather in `next`, and CI tests them when they are promoted to `master` | Accepted |
| [0109](0109-a-colour-for-the-window-frame.md) | Settings can give the window's frame a colour | Accepted |
| [0110](0110-window-colours-of-their-own.md) | The window colour has presets of its own | Accepted |
| [0111](0111-settings-on-tabs.md) | The settings window has tabs | Accepted |
| [0112](0112-dock-clicks-are-told-apart-by-idle-time.md) | Dock clicks are told apart by the app's idle time | Accepted |
| [0113](0113-the-window-shows-before-its-unloaded-pages-load.md) | The window shows before its unloaded pages load | Accepted |
| [0114](0114-google-sign-in-pages-see-the-real-engine.md) | Google's sign-in pages see the real engine | Accepted |
| [0115](0115-the-extension-reloads-itself-after-an-update.md) | The extension reloads itself after an update of the app | Proposed |
| [0116](0116-a-hidden-app-leaves-command-tab.md) | A hidden app leaves Command-Tab, also when kept in the Dock | Accepted |

## Template

```markdown
# NNNN. Title

- Status: Proposed | Accepted | Superseded by NNNN
- Date: YYYY-MM-DD

## Context

What problem or need led to this decision.

## Decision

What was decided, in a few sentences.

## Alternatives

Other options and why they were not chosen.

## Consequences

What becomes easier or harder because of this decision.
```
