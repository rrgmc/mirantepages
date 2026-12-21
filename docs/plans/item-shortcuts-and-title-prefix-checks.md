# Item shortcuts and title prefix: checks by hand

These are the checks for the [item shortcuts](../ui.md#item-shortcuts) and the [title prefix](../ui.md#item-dialog) that tests cannot make. Run them on each system you can, with Qt 6.10.3, in a dev build, on a copy of the sample. The code plan is [item-shortcuts-and-title-prefix.md](item-shortcuts-and-title-prefix.md).

Tick each box, or note what is wrong next to it.

## Title prefix

- [ ] Open Edit Item… on a web page whose title follows its page. Type `REVIEW` in Title prefix and press OK. The tab, the sidebar row, its tooltip, Favorites and the switcher show "REVIEW " and the title.
- [ ] Reload the page after it changes its own title (or point the item at another page): the title changes, and the prefix stays in front.
- [ ] Ctrl+K, type `review`: the switcher finds the item.
- [ ] Clear the prefix: the title shows alone, and still follows the page.
- [ ] The task file has `"titlePrefix": "REVIEW"` while it is set, and no key after it is cleared.
- [ ] Recent's Changed tab lists the item after the prefix changed.

## Shortcuts

- [ ] Edit Item… on a page shows a Shortcut row. Press Ctrl+Alt+J (Command+Option+J on macOS) in it and press OK; the task file has `"shortcut": "Ctrl+Alt+J"`.
- [ ] In the field, Return accepts the dialog and Escape cancels it, without being recorded.
- [ ] Press J alone, Shift+J, Ctrl+C, Ctrl+Shift+2 (Go to Favorites) and the global hotkey in the field: OK refuses each with a line saying why.
- [ ] Give a second page Ctrl+Alt+J: OK refuses it, naming the first page.
- [ ] Open another tab group, click into a page's text field, and press Ctrl+Alt+J: the first page's tab group shows at its tab, and its sidebar row is selected.
- [ ] Press the keys while a detached window has the focus: the main window comes to the front at the page.
- [ ] Ctrl+Shift+2, then the Shortcuts tab: the page is listed with its keys as menus show them, its icon, title and where it lives. Double-click and Enter open it; Delete takes its keys away.
- [ ] Edit a task file by hand to give two items the same keys: both rows say "(shared)", and the keys open the first in the sidebar's order.
- [ ] Send the page's task to the trash: the keys do nothing, and the row leaves the list. Undo brings both back.
- [ ] Duplicate the page: the copy has no shortcut.
- [ ] Edit Item… on an Inbox item has no Shortcut row.
