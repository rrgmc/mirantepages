# Favorites: checks by hand

These are the checks for [Favorites](../ui.md#favorites) that tests cannot make. Run them on macOS, with Qt 6.10.3, in a dev build, on a copy of the sample:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build
cp -R resources/sample /tmp/favorites-workspace
task run -- --workspace /tmp/favorites-workspace
```

Tick each box, or note what is wrong next to it.

- [ ] The sidebar shows a Favorites row with a star after the Inbox, with no number.
- [ ] Right-click a page in the sidebar: "Add to Favorites" is after "Add to Focus". Choose it. The Favorites row shows 1.
- [ ] Right-click a tab, and two selected tabs: "Add to Favorites" or "Remove from Favorites" is there.
- [ ] Click the Favorites row. The page area shows the list, with the breadcrumb "Favorites". Each row has the page's icon, title, "Group › Project › Task › Tab group" and address.
- [ ] Mark a page of a done task: its row is dimmed.
- [ ] Double-click a row: its tab group shows at that tab, and the page's row is selected in the sidebar, with its parents expanded.
- [ ] Press Enter on a row of the list: the same happens.
- [ ] Rename a favorite page, and move it to another tab group: the list follows.
- [ ] Select two rows and press Backspace: they leave the list, and the pages stay in their tab groups.
- [ ] Quit with Favorites shown and start again: Favorites shows.
- [ ] Open `tasks/<uuid>.json` of a favorite page: the item has `"favorite": true`; other items have no `favorite` key.
