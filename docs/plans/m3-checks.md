# M3 checks by hand

These are the checks for [milestone M3](../roadmap.md#m3-tabs-and-pages) that tests cannot make. Run them on macOS, with Qt 6.10.3, in a release build, on a copy of the sample:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
cp -R resources/sample /tmp/m3-workspace
task run PRESET=release -- --workspace /tmp/m3-workspace
```

Tick each box, or note what is wrong next to it.

## Pages

- [ ] Opening a tab group shows its web pages. The current tab loads first, then the others a few at a time.
- [ ] Back, Forward and Reload work. Reload shows Stop while the page loads.
- [ ] Typing an address in the address field and pressing `Enter` loads it. Save this page and Back to saved appear. Back to saved loads the saved address; Save this page makes the current one saved, and the buttons go away.
- [ ] A link that only changes the `#…` part of the address does not show the two buttons.
- [ ] The tab takes the page's title and icon. After a restart, the icon shows before the page loads.
- [ ] `Cmd+F` finds text in the page; `Enter` and `Shift+Enter` move between matches; `Escape` closes the bar.
- [ ] `Cmd++`, `Cmd+-` and `Cmd+0` zoom. The zoom is kept after closing and opening the tab group.
- [ ] Open in Browser (`Cmd+Shift+O`) opens the current address in the default browser.
- [ ] A page with a network error, such as `https://does-not-exist.invalid`, shows the error and a Reload button.
- [ ] A site asking for notifications or the clipboard asks in a bar above the page. A site asking for the camera gets no question and no access.
- [ ] A download asks where to save, starting in the Downloads folder.

## Markdown

- [ ] A note with text opens in Preview, an empty one in Edit. `Cmd+E` switches.
- [ ] Typing in Edit saves the note: the task file changes about a second later.
- [ ] Typing in a note and at once opening another workspace from Open Recent keeps the last typing. Closing the note's tab right after typing and pressing Undo brings it back with the last typing.
- [ ] A link in the Preview opens in a temporary tab.

## Tabs

- [ ] Dragging a tab reorders it, and the order is kept. Dragging a temporary tab past item tabs leaves it where it was dropped.
- [ ] Dragging a tab past another one and then down out of the strip takes the dragged tab, not the one it passed.
- [ ] Dragging a tab onto another top tab moves the item to that tab group. Dragging it onto a tab group in the sidebar does the same.
- [ ] `+` and `Cmd+T` add "New Page" with the address field focused. The first address loaded becomes its saved address, and the page's title its title.
- [ ] The `+` menu adds a Markdown note.
- [ ] Copying an address and pressing `Cmd+V` on the tab strip adds a page. Dropping a link from another app on the strip does the same.
- [ ] Closing a tab with `×`, a middle click or `Cmd+W` asks first; with Shift, or `Cmd+Shift+W`, it does not. The Undo bar brings the item back.
- [ ] The tab menu's Duplicate, Rename…, Copy Address, Open in Browser and Move to… work.
- [ ] `Control+Tab`, `Control+Shift+Tab` and `Cmd+1` to `Cmd+9` select tabs.

## Temporary tabs

- [ ] A link with `target="_blank"`, or a middle click on a link, opens a temporary tab in italics right of its tab.
- [ ] Keep, or `Cmd+S`, makes it an item at its place; its title is no longer in italics. With two temporary tabs from one page, keeping the first leaves the second right of it.
- [ ] Closing a temporary tab asks nothing. Closing and opening the tab group drops it.
- [ ] A sign-in popup, such as "Sign in with Google" on a site that offers it, opens in a dialog, and the dialog closes when sign-in ends.

## Open tab groups and windows

- [ ] Several tab groups open as top tabs. Opening an open one makes it current.
- [ ] With more than twelve pages hidden, the oldest hidden pages unload: their tab icons dim, and they load again where they were when shown.
- [ ] Move to New Window, and dragging a top tab out of the bar, make a window without the sidebar. Its pages keep their state.
- [ ] Move to Main Window brings it back. Closing the window closes its tab groups.
- [ ] After quitting and starting again, the same tab groups are open in the same windows, with the same current tabs. The detached windows show at start.
- [ ] Quitting from the Dock icon's menu, with a detached window open, keeps that window for the next start.
- [ ] Open in Browser on a tab group, in the sidebar or its top tab, opens all its pages. Copy All Addresses copies them.

## Profiles

- [ ] Profiles > Manage Profiles… adds, renames, deletes and sets the default.
- [ ] The group, tab group and Web page item dialogs have a Profile choice, whose first entry names the inherited profile.
- [ ] A login in one profile does not show in a page of another profile.
- [ ] Changing an item's profile loads its page again in the new profile.
- [ ] Clear Data… logs out of every site in that profile. Open pages in it, temporary tabs and Inbox previews included, load again afterwards without errors.
- [ ] Deleting a profile while a temporary tab or an Inbox preview uses it closes them, and the app does not crash.
- [ ] Logins survive a restart.

## Inbox and settings

- [ ] Double-clicking an Inbox entry opens a preview tab in the Inbox. Its close button closes it.
- [ ] With entries selected and the focus in a preview page, `Delete`, `Backspace` and `M` do nothing to the entries.
- [ ] Settings… changes how many pages load at once and the hidden page limit.

## Two instances

- [ ] Starting the app again while it runs brings the running one to the front and exits.
- [ ] Two instances started with different `--settings` and `--web-data` on one workspace see each other's changes (the box left open in M2).

## Sign-in

The pages are set up as Mirante's: the same user agent, persistent profiles and sign-in popups in a dialog. So no list of sites is kept. Use sites whose sign-in works in Mirante, and sign in the same way there. Note for each how you signed in and whether it worked.

- [ ] A site with an email and password sign-in.
- [ ] A site with "Sign in with Google" in the same page, such as gitlab.com or an Atlassian site.
- [ ] A site whose sign-in opens a popup, such as claude.ai with "Continue with Google". The popup opens in a dialog and closes when sign-in ends.
- [ ] Each login above survives a restart, and a page of another profile is not signed in.
- [ ] The same checks pass on Windows, in a release build.
