# M6 Focus: checks by hand

Run each on macOS, Windows and Linux, in a release build, with a workspace synced to a second computer or a second instance (`--workspace`, `--settings`, `--web-data`).

## Focus tab groups

- [ ] The Focus heading shows at the top of the sidebar in a new workspace. Its menu and the `+` button make a focus tab group with a name and colour.
- [ ] Edit Focus Tab Group… renames and recolours it; the sidebar, breadcrumb and tab strip tint follow.
- [ ] Focus tab groups reorder by dragging in the sidebar.
- [ ] Delete Focus Tab Group… asks, removes it, and Undo brings it back with its tabs. No item is removed.

## Adding and closing

- [ ] Add to Focus ▸ on a tab adds it; on three selected tabs adds all three in order.
- [ ] Add to Focus ▸ on an item row and on several selected item rows works the same.
- [ ] Dragging a tab, then an item row, onto a focus tab group in the sidebar adds it at the drop place.
- [ ] Adding an item that is in another focus tab group moves it there.
- [ ] A loaded page added to focus keeps its scroll position, its Back history and typed text in a form.
- [ ] The home tab shows "Open in Focus › Name"; Show in Focus goes there at that tab.
- [ ] Closing a focus tab with its button, a middle click, `Ctrl+W` and Close Tab removes it at once. The item is still in its home, and its page there keeps the state it had in focus.
- [ ] Remove from Focus on a focus item row in the sidebar does the same.

## Pages

- [ ] With the hidden page limit at 2 and 6 focus pages, switching among many tab groups never reloads a focus page.
- [ ] After a restart, every focus page loads without opening its focus tab group.
- [ ] Close in the breadcrumb's menu hides the focus tab group; showing it again reloads nothing.
- [ ] Minimising the window freezes focus pages, and they come back when it shows.

## New pages

- [ ] `+` in a focus tab group makes a page; the Inbox gains it; filing it keeps its focus tab.
- [ ] A link opened as a temporary tab in focus, then Keep, adds the item to the opener's home tab group and to the focus tab group next to the opener.
- [ ] Add Link to Tab Group in a focus page does the same without a temporary tab.

## Removal and sync

- [ ] Removing an item in the sidebar removes its focus tab; Undo brings both back.
- [ ] Trashing a task hides its items' focus tabs; restoring brings them back. Emptying the trash drops them.
- [ ] A focus tab group made on one computer appears on the other, with its pages loading.
- [ ] Adding the same item to different focus tab groups on two computers at once shows it in the first focus tab group only on both.
