# M1 checks by hand

These are the checks for [milestone M1](../roadmap.md#m1-app-skeleton) that tests cannot make. Run them on macOS, with Qt 6.10.3:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
task run PRESET=release
```

To check with your own copy of the data, copy `resources/sample` somewhere, rename nothing, and choose its `workspace.mirantepages` with File > Open Workspace…, or start the app with `--workspace <that folder>`. M1 writes nothing to the workspace.

Do the checks once in light mode and once in dark mode (System Settings > Appearance), unless a check says otherwise. Tick each box, or note what is wrong next to it.

## Workspaces and menus

- [ ] The first start opens the sample workspace. The window title is "Sample workspace - Mirante Pages", and the sidebar header shows "Sample workspace".
- [ ] File > Open Workspace… opens a copy of the sample by its `workspace.mirantepages`. The title and the sidebar follow. Open Recent lists it first.
- [ ] Choosing a folder that is not a workspace, for example `tests/data/not-a-workspace`, shows the warning bar and keeps the open workspace.
- [ ] Opening `tests/data/newer` is refused: the warning bar names the newer file, and the open workspace stays.
- [ ] Opening `tests/data/problems` shows the warning bar with the number of files that could not be read. The rest of that workspace shows.
- [ ] A recent workspace whose folder was renamed shows a warning and leaves Open Recent. Clear Recent empties the list, which then says "No Recent Workspaces".
- [ ] File > Open Sample Workspace goes back to the sample.
- [ ] Starting with `task run -- --workspace "$PWD/tests/data/newer"` (a full path, since `open` starts the app in another folder) opens the sample, with the warning bar naming the newer file.
- [ ] Quitting and starting again opens the last workspace, with the window at the same place and size, and the same sidebar width.
- [ ] Help > About Mirante Pages shows the name and version 0.1.0. The dialog is attached to the window: moving the window moves it.

## Sidebar

- [ ] The sidebar has a light grey background, a little darker than the window.
- [ ] The Inbox comes first, with its count, 2.
- [ ] "Work" and "Personal" are headings, bold and a little larger, each with its name in a pill of the group's colour. Personal's pill is green.
- [ ] Project rows have a light tint of their group's colour, in a rounded shape.
- [ ] "Old trip" and its tasks, and "Plan holidays", do not show (they are in the trash).
- [ ] "Upgrade Go" (done) and "Old spike" (archived) are hidden. The filter button, or View > Show Done and Archived Tasks, shows them dimmed, with their tab groups dimmed too. "Upgrade Go" is struck out and "Old spike" is in italics, as in Mirante. The button and the menu item stay in step.
- [ ] Tab group rows show a dot in their colour and their number of items, dimmed, on the right. Long names elide before the number.
- [ ] Expanding a tab group lists its items with their icons: a page icon for web pages, a note icon for Markdown, and a question icon for the `pdf` item in "Redesign".
- [ ] The selected row is a rounded shape in the highlight colour, inset from the sidebar's edges, and stays in full colour when the focus moves to the tabs.
- [ ] Expand All and Collapse All, from the header buttons and the View menu, work. The expanded rows, and the filter, come back after a restart.

## Top tabs and item tabs

- [ ] A click on "Review MR 13500" opens it: a top tab with a blue dot and its name, and below it three item tabs. Its tooltip is "Work / Backend / Release 2.4".
- [ ] Opening "Release notes" adds its top tab after the current one. Clicking "Review MR 13500" in the sidebar again only switches to its tab.
- [ ] `Enter` on a selected tab group opens it too.
- [ ] A click on an item in the sidebar opens its tab group at that item's tab.
- [ ] Tabs are flat rounded fills. The current tab in each bar is filled with the highlight colour, with white text and icons. The tab under the mouse has a light grey fill.
- [ ] On the current top tab, the colour dot keeps its colour, with a thin light edge.
- [ ] Close buttons show on the right, on the current tab and the tab under the mouse only. Closing a top tab, with its button or a middle click, closes it. With no tab open, the page area says "Open a tab group from the sidebar."
- [ ] The item tab strip sits on a light tint of the group's colour: blue-grey for Work in light mode, a darker tint in dark mode.
- [ ] Each item tab shows a placeholder with the title, the kind and the address. The `pdf` item says its kind cannot be shown.
- [ ] A click on the Inbox opens an "Inbox" top tab, listing two entries with title, address, date and the suggested name "Research".

## Look

- [ ] The sidebar's buttons are flat, with a light rounded fill under the mouse.
- [ ] The warning bar has dark text on amber, with no frame.
- [ ] Switching between light and dark mode while the app runs updates the sidebar, the item strip tint and the warning bar without a restart.
- [ ] Line icons are clear in both modes. Note here whether the grey icons are too faint in dark mode.
- [ ] The tab group colours match Chrome's: in Chrome, make a tab group of each colour and compare it with the sample's dots in light and dark modes.

## CI

- [x] After the push you allow, CI passes on macOS, Windows and Linux.
