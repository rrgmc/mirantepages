# Recent: checks by hand

These are the checks for [Recent](../ui.md#recent) that tests cannot make. Run them on macOS, with Qt 6.10.3, in a dev build, on a copy of the sample:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build
cp -R resources/sample /tmp/recent-workspace
task run -- --workspace /tmp/recent-workspace
```

Tick each box, or note what is wrong next to it.

- [ ] The sidebar shows a Recent row with a clock after Favorites, with no number.
- [ ] Click the Recent row. The page area shows the view at its Changed tab, with the breadcrumb "Recent". Each row has the item's icon, title, "Group › Project › Task › Tab group", address and time.
- [ ] Rename a page: it moves to the top of Changed, with the current time.
- [ ] Type in a note: it moves to the top of Changed.
- [ ] Zoom a page with Ctrl+scroll, and mark one as a favorite: neither moves in Changed.
- [ ] Drag a page to another tab group: it moves to the top of Changed. Drag a page within its tab group: it does not move.
- [ ] Open three tab groups and click some tabs, then open the Opened tab: the items show in the order shown, last first.
- [ ] Double-click a row, and press Enter on a row: its tab group shows at that tab, and the item's row is selected in the sidebar.
- [ ] On Opened, select two rows and press Backspace: they leave the list, and the items stay in their tab groups. Backspace on Changed does nothing.
- [ ] Press Control+Shift+4: Recent shows. Command+Shift+4 still takes a screenshot.
- [ ] Quit with Recent shown and start again: Recent shows, and Opened did not change.
- [ ] Open `tasks/<uuid>.json` of a renamed page: the item has `"changedAt"`; items never changed have no `changedAt` key.
- [ ] With a second copy of the app on another computer, or by editing a task file by hand, rename an item there: Changed shows it with the time written there, and the file is not written again.
