# Mobile version: checks by hand

These are the checks for the [mobile version](mobile-version.md) that tests cannot make. Run them on macOS, with Qt 6.10.3, in a release build, on a copy of the sample:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
cp -R resources/sample /tmp/mobile-workspace
task run PRESET=release -- --workspace /tmp/mobile-workspace
```

Tick each box, or note what is wrong next to it. On macOS, `Ctrl` below means Command.

## Switching

- [ ] A web page tab's context menu shows Mobile Version, without a check mark. A note's and a temporary tab's menus do not show it.
- [ ] Choosing it reloads the page in a narrow centred column, without scroll bars. The menu then shows the check mark.
- [ ] Choosing it again reloads the page at full width, with scroll bars.
- [ ] With several tabs selected, some in mobile version, the entry has no check mark, and choosing it puts all of them in mobile version, loaded or not.

## Item dialog

- [ ] Rename… on a web page tab shows "Show the site's mobile version", checked when the page is in mobile version. A note's dialog does not show it.
- [ ] Checking it and choosing OK reloads the page in the column; unchecking it returns to full width.
- [ ] A new web page made with the dialog, with the box checked, opens in mobile version.

## Reset Zoom

- [ ] At 100 %, Reset Zoom in the tab's menu is disabled. After `Ctrl++`, it is enabled, and choosing it returns the page to 100 %.
- [ ] With several tabs selected, some zoomed and some not loaded, Reset Zoom returns all of them to 100 %.

## Sites

- [ ] `https://en.wikipedia.org/wiki/Qt_(software)` goes to `en.m.wikipedia.org` and shows Wikipedia's mobile layout. The toolbar shows Save this page and Back to saved.
- [ ] `https://www.whatismybrowser.com/` reports Chrome on Android, on a mobile device.
- [ ] A responsive site, such as `https://github.com`, shows its narrow layout with its menu button.
- [ ] A site the user is signed in to stays signed in after switching.

## Zoom and window

- [ ] `Ctrl++` makes the column wider and the text larger; the layout stays mobile. `Ctrl+0` returns to 412 pixels.
- [ ] Making the window narrower than the column shows the page at the window's width.
- [ ] A page in mobile version that fails to load shows the failure message at full width; Reload loads it in mobile version.

## Keeping the setting

- [ ] Closing and opening the tab group, and restarting the app, keep the mobile version.
- [ ] The task's file holds `"mobile": true` in the item, and no `mobile` key after switching back.
- [ ] Duplicate makes a tab in mobile version.
- [ ] On a second instance that opens the same workspace (`--web-data` and `--settings`), switching on one changes the page on the other after sync.
- [ ] Open in Browser opens the page in Chrome's own version.
