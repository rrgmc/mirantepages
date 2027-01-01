# User interface

## Main window

```
┌──────────────────────────────────────────────────────────────────────────┐
│ ▤ ← → + New ▾ ⌂ Inbox 3  [ Search tasks, tab groups and pages (Ctrl+K) ] ⚙ │  toolbar
├───────────────┬──────────────────────────────────────────────────────────┤
│ Workspace     │ Work › backend › SW-1234 › ● Review                      │  breadcrumb
│ ▸ Inbox (3)   ├──────────────────────────────────────────────────────────┤
│ ▾ Work        │ [MR !13500 ×] [Jira SW-1234 ×] [Notes ×] [+]             │  items as tabs
│   ▾ backend   ├──────────────────────────────────────────────────────────┤
│     ▾ SW-1234 │ ← → ⟳  gitlab.com/…/merge_requests/13500   ★  ⧉ Browser  │  page toolbar
│       ● Review│                                                          │
│       ● Logs  │                    (the page)                            │
│     ▸ SW-1250 │                                                          │
│ ▸ Personal    │                                                          │
└───────────────┴──────────────────────────────────────────────────────────┘
```

- **Toolbar**, across the top: Sidebar, Back, Forward, New, Inbox, the [group filter](#group-filter), a search field for [Go To…](#switcher) and Settings. See [the toolbar](#toolbar).
- **Sidebar**, on the left: a row of buttons, the Inbox, [Favorites](#favorites), [Recent](#recent), the [Trash](#trash) while it holds something, the [Focus](#focus) section, then groups, projects, tasks and tab groups as a tree. A tab group shows its colour dot and its number of items. The workspace's name is in the window title.
- **Breadcrumb**: where the shown tab group lives, its group, project and task, then its name with a dot in its colour. See [the breadcrumb](#breadcrumb). It shows "Inbox", "Favorites", "Recent" or "Trash" while one of them is shown, and "Focus › Name" for a [focus tab group](#focus).
- **Item tab strip**: the items of the shown tab group, as tabs, in their order. See [tabs](#tabs).
- **Page area**: the current tab's view. A web page shows a toolbar above it. See [the page toolbar](#the-page-toolbar).

How these are drawn is in [look](#look).

### Workspaces

The File menu opens and makes workspaces.

- **New Workspace…** (`Ctrl+N`) asks for a folder. A folder that is already a workspace opens. For any other folder, the app asks for a name, with the folder's name filled in. It then writes the folder's `workspace.mirantepages` and opens it. Other files in the folder stay as they are. A new workspace starts with one group, "Default", so the first project has somewhere to go.
- When a folder cannot be made a workspace, the warning bar says why, and the open workspace stays.
- **Open Workspace…** (`Ctrl+O`) opens a folder's `workspace.mirantepages`.
- **Open Recent** lists the workspaces opened on this computer, the most recent first.
- **Find Duplicate Pages…** opens the [Duplicate Pages](#duplicate-pages) window.
- **Show Workspace Folder** opens the open workspace's folder in Explorer, Finder or the desktop's file manager. It is disabled for the sample workspace, which is built into the app and has no folder.
- Until a workspace is made or opened, the app shows the sample workspace that is built into it. The sample is read-only: changes to it are not saved.

## Toolbar

The toolbar runs across the top of the window, above the sidebar and the page area. See [decision 0055](decisions/0055-a-toolbar-across-the-top-of-the-window.md).

- **Sidebar** shows or hides the sidebar, as View > Sidebar (`F4`) does. It is checked while the sidebar shows.
- **Back** and **Forward** move through what the page area showed, as History > Back and Forward do. See [back and forward](#back-and-forward). Each is disabled while there is nowhere to go.
- **New ▾** opens a menu: New Web Page, New Markdown Note, and, while [plugins](#plugins) are on, one entry per plugin that runs on this computer, with its name and icon. They add to the shown tab group, and are disabled when none shows; while a focus tab group shows, only New Web Page and New Markdown Note are listed. Then New Group…, New Project…, New Task… and New Tab Group…, as in the sidebar's `+` menu. They are placed by the shown tab group, else by the sidebar's current row.
- **Inbox** opens the Inbox, as View > Go to Inbox (`Ctrl+Shift+1`) does. While it holds entries, their number follows its name, such as "Inbox 3". Its tooltip shows the shortcut.
- **The group box** chooses the [group filter](#group-filter): All Groups, the default, or one group, with a dot in its colour. Its tooltip shows the shortcut of View > Choose Group….
- **The search field**, in the middle, opens the [switcher](#switcher) when clicked, as `Ctrl+K` does. Typing happens in the switcher. The field takes no keyboard focus.
- **Downloads** opens the [Downloads window](#downloads). It shows only once a download started in this run. While downloads run, a ring around its icon fills with their progress, and its tooltip says how many run.
- **Settings** opens [Settings](#settings).

New and Inbox show their names beside their icons. Sidebar, Back, Forward, Downloads and Settings show only an icon, with the name and its shortcut in a tooltip. The toolbar cannot be moved or hidden.

## The View menu

The View menu's commands work from anywhere in the main window, also while a page has the focus. They come in groups, divided by separators:

| Group | Commands |
|---|---|
| What shows | Sidebar (`F4`), Show Done and Archived Tasks (`Ctrl+Shift+H`), Choose Group… (`Ctrl+Shift+G`), Show All Groups (`Ctrl+Shift+0`) |
| Where to go | Go To… (`Ctrl+K`), Go to Inbox (`Ctrl+Shift+1`), Go to Favorites (`Ctrl+Shift+2`), Go to Recent (`Ctrl+Shift+4`), Go to Trash (`Ctrl+Shift+3`), Downloads (`Ctrl+J`) |
| Where the focus goes | Show Selected in Sidebar (`F5`), Focus Sidebar (`Ctrl+Shift+E`), Focus Page (`Ctrl+Shift+B`) |
| The whole tree | Expand All (`F7`), Collapse All (`F8`), Collapse All but Selected (`F6`) |
| The selected row | Expand Selected Row (`Shift+F7`), Collapse Selected Row (`Shift+F8`) |

- **Go to Inbox**, **Go to Favorites**, **Go to Recent** and **Go to Trash** open the Inbox, [Favorites](#favorites), [Recent](#recent) and the [Trash](#trash), as their sidebar rows do. If one is open already, its tab is shown. On macOS their keys are `Command+Shift+1`, `Command+Shift+2`, `Control+Shift+4` and `Control+Shift+3`, since `Command+Shift+3` and `Command+Shift+4` take screenshots there.
- **Downloads** opens the [Downloads window](#downloads). On macOS its key is `Command+Option+L`, as in Chrome.
- **Focus Page** moves the keyboard focus into the body of what the page area shows: the current tab's web page, not its address field, or a note's editor or preview, whichever shows. While the Inbox, Favorites, Recent or the Trash shows, the focus goes to its list, or to the page of the Inbox preview that shows.
- The sidebar's commands are described in [the sidebar](#sidebar).

## The History menu

The History menu, after View, goes back to what was shown, and to the items of [Recent](#recent). See [decision 0097](decisions/0097-a-history-menu-and-back-and-forward.md).

- **Back** and **Forward** move through what the page area showed. See [back and forward](#back-and-forward).
- **Switch to Last Tab** goes to what showed before the current tab, and back again. See [switch to last tab](#switch-to-last-tab).
- **Changed** and **Opened** are submenus with the first 20 items of the same tabs of Recent, following the [group filter](#group-filter). Each row shows the item's icon and title, with where it lives and its address in a tooltip. Choosing one shows its tab group at its tab and selects its row in the sidebar, as Recent's rows do. Each submenu ends with **Show All**, which opens Recent at that tab.

### Back and forward

- Each step is a view and its current tab: a tab group or a focus tab group at one of its items, the Inbox, Favorites, Recent or the Trash. Showing another view, or another tab of the shown tab group, adds a step after the current one and drops the steps after it.
- **Back** (`Ctrl+Alt+-`, `Control+-` on macOS) shows the step before; **Forward** (`Ctrl+Shift+-`, `Control+Shift+-` on macOS) the step after. The keys work anywhere in the main window, also while a page has the focus. A page's own Back and Forward stay on its toolbar.
- A step whose tab group or focus tab group was deleted, or whose task or project is in the trash, is skipped and dropped. A tab group whose item was removed shows another of its items. A step hidden by the group filter shows all groups again, as opening it from elsewhere does.
- The steps live only while the app runs, at most 100, and start again with each workspace, from what it showed at its start.

### Switch to last tab

- **Switch to Last Tab** (`` Ctrl+` ``, `` Control+` `` on macOS, the key left of `1`) shows what showed before the current tab: another tab of the same tab group, another tab group, or the Inbox, Favorites, Recent or the Trash. Pressing it again comes back, so it goes between those two only, as `Alt+Tab` does between two windows. On macOS, `` Command+` `` stays the system's key for the app's next window.
- Showing anything else by another way makes it one of the two, with the one shown before it.
- The key works anywhere in the main window, also while a page has the focus. It does nothing when what showed before is gone, and is disabled until a second thing shows after a workspace opens.

## Sidebar

- **Hide and show** the sidebar with View > Sidebar (`F4`), the toolbar's Sidebar button, or the `«` button at the right of its header. The sidebar comes back with the width it had. Whether it shows is kept on this computer.
- Each level can be collapsed. The state is kept on this computer. A change of the workspace, here or from another computer, does not reopen a closed row, even when the selected row is under it.
- **Expand and collapse from the keyboard**, with [View menu](#the-view-menu) commands that work from anywhere in the main window:
  - **Expand All** (`F7`) and **Collapse All** (`F8`) do what the header's buttons do, in two steps each. Expanding opens the projects, then the tasks. Collapsing closes the tasks with their tab groups, then the projects. A task opened again shows its tab groups closed. Focus tab groups stay as they are.
  - **Collapse All but Selected** (`F6`) collapses in the same two steps, but keeps the selected row and its parents open. The first press closes the other tasks and the other tab groups of the selected row's task. The second press closes the other projects. With no selected row, it keeps the row of what the page area shows.
  - **Show Selected in Sidebar** (`F5`) shows the sidebar if it is hidden, expands the parents of a row, selects it and scrolls to it. With the focus in the sidebar, that row is the selected row. Outside the sidebar, it is the row of what the page area shows, the [open row](#sidebar): the current tab's item, the focus tab group's current item, or the row of the Inbox, Favorites, Recent or the Trash. On Favorites and Recent, their first selected row comes first. On a temporary tab whose page is saved as an item, such as a link opened from another page, it is that item's row: one of the shown tab group's first, else the first in the sidebar's order that has a row. Two addresses are the same page as for the extension's [pages already saved](browser-extension.md#pages-already-saved). A temporary tab whose page is saved nowhere reveals its tab group. The sidebar's selected row is often left elsewhere after other views open, so it is not what the user looks at. With no such row, it reveals the selected row. In both cases an item's row under a focus tab group gives way to the item's home row in its tab group, as the row's **Show in Sidebar** does. An item that is an Inbox entry has no home row, so its row under the focus tab group is revealed.
  - **Expand Selected Row** (`Shift+F7`) opens the selected row, its parents and every row under it. **Collapse Selected Row** (`Shift+F8`) closes the rows under the selected row; when none of them is open, it closes the row itself. With no selected row, both use the row of what the page area shows.
  - **Focus Sidebar** (`Ctrl+Shift+E`, `Command+Shift+E` on macOS) shows the sidebar if it is hidden and moves the keyboard focus to it. With no selected row, it selects the row of what the page area shows, else the first row. `Escape` in the sidebar moves the focus back to the shown page, to the widget that last had it. **Focus Page** (`Ctrl+Shift+B`) moves it into the page's body instead.
  - **Show Done and Archived Tasks** has the key `Ctrl+Shift+H` (`Command+Shift+H` on macOS).
- **Keys on the selected rows**, while the sidebar has the focus:
  - `Alt+Up` and `Alt+Down` (`Option+Up` and `Option+Down` on macOS) move the selected rows, or the current row, before the row of their kind above them or after the row below them. The rows must share a parent. Moving across parents is done by dragging or by the Move commands.
  - `Ctrl+D` (`Command+D` on macOS) marks the tasks of the selected rows done. When they are all done or archived, it marks them active. When done tasks are hidden, the selection moves to the next task, else the one before, else the project.
- Done and archived tasks are hidden. A filter button shows them, dimmed.
- **Open a tab group**: click it, or select it and press `Enter`. It shows in the main window, in place of what was shown.
- **Select several rows of one kind**: `Ctrl+click` (`Command+click` on macOS) adds a row to the selection or takes it out, `Shift+click` adds the rows from the last one clicked to the one clicked now. Selecting a row of another kind starts a new selection with it, and a range keeps only the rows of the clicked row's kind. The Inbox, Favorites, Recent and the Trash are selected alone. A click with `Ctrl` or `Shift` opens nothing. Collapsing a row takes the rows under it out of the selection. See [decision 0040](decisions/0040-select-several-sidebar-rows-of-one-kind.md).
- A **`+` button** in the sidebar header offers New Group…, New Project…, New Task… and New Tab Group…. Each new entity goes in the selected row's group, project or task; an entry is disabled when the selection has none.
- **Context menus** create, rename, recolour, move and delete each entity:

  | Row | Commands |
  |---|---|
  | Inbox | Open |
  | Favorites | Open |
  | Recent | Open |
  | Trash | Open, Empty Trash… |
  | Focus | New Focus Tab Group…, Expand All Children, Collapse All Children |
  | Focus tab group | Open, Open in Browser, Copy All Addresses, Edit Focus Tab Group…, Delete Focus Tab Group… |
  | Item of a focus tab group | Open, Reload, Back to Saved, Copy Address, Open in Browser, Show in Sidebar, Add to Favorites, Edit Item…, Move to Focus ▸, Remove from Focus |
  | Group | New Project…, Expand All Children, Collapse All Children, Edit Group…, Delete Group… |
  | Project | New Task…, Expand All Children, Collapse All Children, Edit Project…, Move to Group ▸, Delete Project… |
  | Task | New Tab Group…, Collapse Other Tasks, Expand Tab Groups, Collapse Tab Groups, Edit Task…, State ▸ (Active, Done, Archived), Delete Task… |
  | Tab group | Open, Open in Browser, Copy All Addresses, New Web Page…, New Markdown Note, Edit Tab Group…, Move to Task…, Remove Tab Group… |
  | Item | Open, Reload, Back to Saved, Rename to Page Title, Copy Address, Open in Browser, Add to Focus ▸ or Move to Focus ▸ and Remove from Focus, Add to Favorites, Edit Item…, Move to…, Remove Item… |

  The Edit dialogs rename, recolour, and move a project to another group or a task to another project. A group, a task and a tab group each choose a colour from a row of swatches, or any colour with "Other…", which opens the system's colour picker. A task's colour is optional: None is first. A tab group's swatches are Chrome's nine colours. "New Markdown Note" adds a note named "Notes" without a dialog. "Expand All Children" opens the row and every row under it, at all levels; "Collapse All Children" closes every row under it, at all levels, and leaves the row itself as it is. Both are disabled for a row without children. "Collapse Other Tasks" collapses every other task in the task's group, in all its projects; the task itself, the projects and the other groups stay as they are. "Expand Tab Groups" opens the task and every one of its tab groups, to show their items; "Collapse Tab Groups" closes its tab groups and leaves the task open. Both are disabled for a task without tab groups. An item's Reload, Back to Saved and Rename to Page Title show while its tab group is open with a web page for it, and act on that tab as the tab's menu does.

- **The menu of a selected row acts on all the selected rows**; the menu of a row outside the selection acts on that row alone. With several rows, it holds the commands they share:

  | Rows | Commands |
  |---|---|
  | Groups | Delete N Groups… |
  | Projects | Move to Group ▸, Delete N Projects… |
  | Tasks | State ▸, Delete N Tasks… |
  | Tab groups | Open in Browser, Copy All Addresses, Move to Task…, Remove N Tab Groups… |
  | Items | Reload, Back to Saved, Rename to Page Titles, Copy Addresses, Open in Browser, Add to Focus ▸ or Move to Focus ▸, Remove from Focus, Add to Favorites, Move to…, Remove N Items… |
  | Items of focus tab groups | Reload, Back to Saved, Copy Addresses, Open in Browser, Add to Favorites, Move to Focus ▸, Remove N from Focus |

  Add to Favorites reads Remove from Favorites when every row is a favorite already. See [Favorites](#favorites).

  One picker serves all the rows of Move to Task… and Move to…; they go to the end of the destination, in their order.

"Open in Browser" and "Copy All Addresses" use the tab group's web pages' saved addresses. "Open in Browser" uses the system's default browser. While the extension is connected, "Open in Chrome" follows it in every menu that has "Open in Browser"; see [Opening pages in the browser](web-views.md#opening-pages-in-the-browser).
- The **Menu key**, or `Shift+F10`, opens the menu of the current row, on every system. Mac keyboards have no Menu key; a PC keyboard's works.
- `F2` on a row opens its Edit dialog. So does a double-click on an item, as on its tab; a double-click on another row expands or collapses it. `Delete`, and `Backspace` on macOS, does what the delete command of the selected rows does.
- **Deleting.** "Delete Project…" and "Delete Task…" move the project or task to the [trash](#trash), without a question, since it can be undone. Holding `Shift` while choosing them deletes for good, after a confirmation. "Delete Group…" asks first and names what goes with the group, such as "Delete group Work, its 2 projects and 5 tasks?". "Remove Tab Group…" and "Remove Item…" ask first, unless `Shift` is held, then show the Undo bar for ten seconds. Several selected rows get one question, naming the counts, such as "Remove 3 tab groups and their 12 items?", and one Undo. The open tabs save their last edits before the removal, so Undo brings a note back with its last typing. See [decision 0016](decisions/0016-closing-a-tab-removes-the-item-after-confirmation.md).
- **Drag and drop** reorders siblings and moves projects, tasks, tab groups and items to new parents: a project onto a group, a task onto a project, a tab group onto a task, an item onto a tab group, at the end, or between the rows of another parent at that place. Dragging a selected row takes all the selected rows, which go there together in their order. The drop line shows only where the drop would be taken. Groups only reorder. A drop on the dragged row or its own children is refused. Dropping Inbox entries on a tab group files them. Dropping an item from a tab strip on a tab group in the sidebar moves the item there.
- **Expanding a tab group** in the sidebar lists its items. Clicking an item opens its tab group and selects that tab.
- **The open row.** The row of what the page area shows gets a soft tint of the highlight colour, so it can be found after another row was selected: the current tab's item, else its tab group when a temporary tab is current, or the Inbox, Favorites, Recent or the Trash. If a collapsed row hides it, the nearest row that can be seen takes the tint instead, such as the task of a tab group whose task is closed. The tint follows as rows open and close, and the selection's full colour covers it. Mirante tints the row of the dashboard cell under the mouse the same way.

## Open tab groups

One tab group shows at a time, or the Inbox, Favorites, Recent or the Trash. There is no row of open tab groups. See [decision 0038](decisions/0038-one-shown-tab-group-with-a-breadcrumb.md).

- Opening a tab group shows it. The tab groups shown before stay open out of sight, so showing one again, from the sidebar, the switcher or the extension, keeps its pages where they were.
- **Loading.** The current tab of a tab group that opens loads at once. The others load a few at a time after it (three by default), so a group of twenty pages does not start twenty loads at once. Loading stops when the [hidden page limit](web-views.md#memory-policy) is reached; the remaining tabs load when shown. The pages of tab groups shown before count as hidden pages, so the limit unloads them first. See [decision 0021](decisions/0021-load-all-tabs-a-few-at-a-time.md).
- **Close**, in the breadcrumb's menu, closes the shown tab group: its pages are dropped, and the empty state shows. Nothing in the workspace changes. Opening another workspace closes them all.
- What is shown, and its current tab, is restored at the next start. The tab groups shown before it are not.
- When a tab group is changed elsewhere, for example by another computer or by the extension, its tab strip updates in place. Open pages keep their state.

### Breadcrumb

The breadcrumb above the item tabs shows where the shown tab group lives: "Work › backend › SW-1234 › Review". The tab group's name is last, in bold, after a dot in its colour, on a pill of that colour. A task with a colour has a small square in it before its title. Its text is a little larger than the window's. The group, project and task are in a medium weight and a muted colour, so the tab group's name stands out, as breadcrumbs on the web and in Fluent show the current page. The breadcrumb sits on a band of the group's colour, so it reads as the top of the tab group's header and not as a second toolbar. It follows renames, moves and colour changes at once. See [decision 0057](decisions/0057-the-breadcrumb-on-a-band-with-a-chip.md).

- A click on the group, project or task selects its row in the sidebar, and shows the sidebar if it is hidden.
- A click on the tab group's name selects its row in the sidebar, as Show in Sidebar does. A right click anywhere on the breadcrumb opens its menu: Show in Sidebar, Open in Browser, Copy All Addresses, Edit Tab Group… and Close.
- While the Inbox, Favorites or the Trash shows, the breadcrumb shows its name, with no band and no pill, and its menu holds Close.

## Tabs

Each item of the open tab group is one tab, in the tab group's order.

- The tab shows the item's [icon](#item-icons) and title.
- **Select several tabs** as in Chrome: `Ctrl+click` adds a tab to the selection or takes it out, `Shift+click` selects the tabs from the last one clicked, and `Ctrl+Shift+click` adds that range. The selected tabs other than the current one have a light fill of the highlight colour. Any other change of the current tab selects it alone. See [decision 0037](decisions/0037-select-several-tabs-as-in-chrome.md).
- **Reorder** by dragging. The new order is saved. Dragging a selected tab takes the other selected tabs with it: when it is let go, they go next to it, in their order.
- **Move** a tab to another tab group by dragging it onto the sidebar, or with "Move to…". Selected tabs move together.
- **Add** with the `+` button or `Ctrl+T`: a new web page item, "New Page", with its address field focused. The first address loaded in it becomes its saved address ([decision 0026](decisions/0026-a-new-tab-is-a-page-without-an-address.md)). The `+` button's menu, and the menu of the empty tab strip, hold New Web Page, New Markdown Note and, while [plugins](#plugins) are on, one entry per plugin that runs on this computer, with its name and icon; the `+` button's menu is filled as it opens, so a plugin installed since is listed. The new item becomes the current tab. A focus tab group's menus list only New Web Page and New Markdown Note.
- **Paste** an address onto the tab strip, or drop a link from another program, to add a web page item.
- **No close button.** In a [focus tab group](#focus), tabs close; elsewhere, an item's tab does not close: a middle click, `Ctrl+W` and the tab's menu leave it. An item is removed only in the sidebar, with "Remove Item…", so a slip of the mouse on the tab strip removes nothing. A middle click, `Ctrl+W` or the menu's Close Tab closes a [temporary tab](#temporary-tabs), without asking. `Ctrl+W` closes the selected temporary tabs. See [decision 0039](decisions/0039-tabs-do-not-remove-items.md).
- **Double-click** a tab to edit its item, as Rename… does. A double-click on a temporary tab does nothing.
- **Duplicate**, **Rename…**, **Reload**, **Back to Saved**, **Rename to Page Title**, **Reset Zoom**, **Mobile Version**, **Report Newer Chrome Version**, **Open Only in Browser**, **Copy Address**, **Open in Browser**, **Move to…**, **Add to Focus ▸** or **Move to Focus ▸** and **Remove from Focus**, and **Add to Favorites** are in the tab's context menu. Reload and Back to Saved are for web pages; Back to Saved is enabled while the page is away from its saved address, and on a page not loaded yet it only makes the page load its saved address when shown. Rename to Page Title gives the item the title of the page its tab shows now, or showed when it was last unloaded, once; it is enabled while that title differs from the item's, and leaves `titleFromPage` as it was, so an item renamed by hand keeps the new title on later loads. Reset Zoom is for web page items, loaded or not, and is enabled while one keeps a zoom; it returns them to 100 %. Mobile Version is for web page items, loaded or not, and shows a check mark when every selected one shows its site's [mobile version](web-views.md#mobile-version); choosing it switches all of them. Report Newer Chrome Version works the same way for a [newer Chrome version](web-views.md#reported-chrome-version). A temporary tab's menu has Keep instead of Duplicate, Rename, Rename to Page Title and Move, and ends with Close Tab. A tab's view can add its own entries: a [plugin](#plugins) tab from a debugging folder adds **Inspect**.
- **The menu of a selected tab** acts on all the selected tabs: Reload, Back to Saved, Rename to Page Titles, Reset Zoom, Mobile Version, Report Newer Chrome Version, Open Only in Browser, Copy Addresses (one per line), Open in Browser, Move to… (one destination for all the items), Add to Focus ▸ or Move to Focus ▸, Remove from Focus, Add to Favorites and, when temporary tabs are selected, Close N Temporary Tabs. The menu of a tab outside the selection acts on that tab alone.
- `Ctrl+Tab` and `Ctrl+Shift+Tab` move between tabs, as do `Ctrl+PageDown` and `Ctrl+PageUp`; on macOS, Control+Tab and Control+Shift+Tab, or Command+Option+Right and Command+Option+Left. `Ctrl+1` to `Ctrl+8` select a tab, and `Ctrl+9` the last one.
- **Scroll** the tabs that do not fit with the mouse wheel: each notch, down or up, moves the strip by a tab to the right or the left, as its arrow buttons do. A sideways wheel or a sideways swipe on a touchpad scrolls too. The wheel never changes the current tab.
- On macOS, `Ctrl` in this document means Command.

### Temporary tabs

A page can open a new tab, for example with a link that has `target="_blank"`, or when the user middle-clicks a link.

- The new page opens as a **temporary tab**, at the end of the tab strip. Its title is in italics, and while it is not the current or a selected tab it has an amber fill, so temporary tabs stand out from the items' tabs.
- A middle click on a link, or `Ctrl+click`, opens the temporary tab and shows it. With Shift added, the tab opens behind the current one. This is the other way round from Chrome. See [decision 0090](decisions/0090-a-middle-click-shows-the-new-tab.md).
- Temporary tabs always come after the items' tabs, behind a thin vertical separator. They can be dragged among themselves; one let go among the items goes back after them. See [decision 0048](decisions/0048-temporary-tabs-after-the-items-with-a-separator.md).
- A temporary tab is not an item, and is not saved. Closing it, or closing its tab group, drops it. Closing the current one selects the next temporary tab, else the one before it, else the item whose page opened it.
- **Keep** (the pin button on the tab, or `Ctrl+S`) makes it an item right of the item whose page opened it, directly or through other temporary tabs. If that item was removed, it goes right of the item that was left of it, or at the end.
- **Add Link to Tab Group**, in the page's menu on a link, makes the item at once, without a temporary tab. See [the page's menu](web-views.md#page-behaviour).
- A window that a page opens with a size, such as an OAuth sign-in window, opens in a dialog instead, as in Mirante.

## The page toolbar

A web page tab has a toolbar:

- **Back**, **Forward**, **Reload**. While the page loads, the Reload icon turns, and a click on it stops the load.
- **Address**: the page's current address. Typing a new address and pressing `Enter` loads it, but does not change the saved address. A double-click selects a whole word, and dragging on from it adds whole words; a third click selects the whole address.
- **Copy Address**: the button beside the address copies the page's current address to the clipboard, and a short tooltip says so. An address typed but not entered is not copied. The toolbar of a page that [opens only in the browser](web-views.md#pages-that-open-only-in-the-browser) has this button too.
- **Saved address marker.** When the current address differs from the item's [saved address](item-kinds.md#saved-address), the toolbar shows two buttons: **Save this page**, which asks for confirmation and then makes the current address the saved one, and **Back to saved**, which loads the saved address. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).
- **Open in Browser** (`Ctrl+Shift+O`): opens the current address in the browser. See [opening pages in the browser](web-views.md#opening-pages-in-the-browser).
- **Find in page** (`Ctrl+F`) and **zoom** (`Ctrl++`, `Ctrl+-`, `Ctrl+0`) work as in Chrome.

While the page loads, a thin line along the top of the page shows a moving stripe in the highlight colour, as Mirante shows in a cell that refreshes. The line keeps its height when idle, so the page does not move.

A Markdown tab has an Edit and Preview switch instead. See [Markdown](item-kinds.md#markdown).

## Opening a tab group in the browser

"Open in Browser" on a tab group, in the sidebar or in the breadcrumb's menu, opens all its web page items in the browser. When the extension is connected, they open in a new Chrome tab group with the same name and colour. See [opening pages in the browser](web-views.md#opening-pages-in-the-browser).

## Inbox

- The sidebar's Inbox entry shows the number of entries. Opening it shows a list, not tabs: title, address, the date it arrived, and the Chrome tab group it came from.
- Several entries can be selected. A small toolbar and the context menu hold "Move to…", "New Tab Group from Selection…" and "Delete".
- Double-clicking an entry opens it in a temporary preview tab in the Inbox's view. The Inbox's view has its own small tab bar: the list is its first tab, and each preview a closable tab after it. Previews are never saved.
- Previews unload while their profile's data is cleared, and close when their profile is deleted.
- **File** entries by dragging them onto a tab group in the sidebar, or with "Move to…" (`M`), which opens the [destination picker](#destination-picker). They are added in the list's order, and leave the Inbox.
- Selecting several entries and choosing "New tab group from selection…" asks for a task and a name. When the entries came from one Chrome tab group, its name is suggested.
- Deleting entries, with "Delete" or the `Delete` key (and `Backspace` on macOS), asks no question and shows an Undo bar.
- The `M` and `Delete` keys act only while the focus is in the list, not in a preview.

## Destination picker

"Move to…" opens a dialog to choose a tab group. The extension's popup offers the same choices; see [the popup](browser-extension.md#the-popup).

- A search field at the top filters by group, project, task and tab group names.
- Recent destinations come first, each as its project, task and tab group, such as "backend › SW-1234 › Review".
- The tree below lists active tasks only.
- "New tab group in this task…" is offered on a task.
- Moving a tab group with "Move to Task…" opens the same dialog to choose a task. It lists no tab groups and no recent destinations.

## Links from other apps

Mirante Pages is offered as a browser: on macOS in apps such as Choosy, on Windows in Default apps, and on Linux as a web browser. See [decision 0042](decisions/0042-open-links-as-a-browser.md).

- A link opened in Mirante Pages brings the window to the front and opens the [destination picker](#destination-picker), titled "Add to".
- The picker offers **Inbox** as its first row, and starts there, so `Enter` adds the link to the Inbox. Each link becomes an Inbox entry, titled by its host until its page loads. The Inbox then shows, with the new entries selected. The Inbox is not a recent destination. See [decision 0065](decisions/0065-links-from-other-apps-start-at-the-inbox.md).
- **Links saved already.** The picker says where the links are saved already, as the extension's popup does for [pages already saved](browser-extension.md#pages-already-saved), and still lets them be added. A note above the search field names the first place and counts the others: "Already in Logs (Work › backend › SW-1234) and 1 other place.", or for several links "2 of 6 pages are already saved, in Logs and the Inbox." The note is dark text on amber, as the warning bar is, so it is noticed. A click on it, or on its Show button, closes the picker and adds nothing: the first place it names opens, with the page selected and shown in the sidebar, or the Inbox opens with its entry selected. A tab group's row, or the Inbox row, says "Already here" when it holds every link, or "2 of 6 here" when it holds some. Places are tab groups, of active and closed tasks, and the Inbox; the trash and what the [group filter](#group-filter) hides are left out. Two addresses are the same page by the popup's rule. See [decision 0099](decisions/0099-add-to-says-where-links-are-saved.md).
- Any tab group can be chosen instead. The tab group chosen gets a web page item for each link, at its end, and shows the first one. The sidebar selects that item's row, with its parents expanded. "New tab group in this task…" asks for a name first.
- Cancelling adds nothing.
- Only `http` and `https` links are taken.
- Links that come while a dialog is open wait until it closes. Links that come together share one picker.
- On Windows and Linux, `mirantepages <address>…` does the same from the command line.

## Favorites

Favorites are items the user marked, to go to them from one list. See [decision 0059](decisions/0059-favorites-as-a-flag-on-items.md) and [data model](data-model.md#item).

- **Marking.** "Add to Favorites", in the menu of a tab, an item row or an item of a focus tab group, marks the item. When every selected item is a favorite already, the command reads "Remove from Favorites". Items in the Inbox cannot be favorites until they are filed. A duplicated item is not a favorite.
- A **Favorites** row after the Inbox in the sidebar shows the number of favorites. It shows always. Opening it shows a list in the page area, like the Inbox.
- **The list** holds every favorite item in the sidebar's order, with its icon and title, where it lives, such as "Work › backend › SW-1234 › Review", and its address. Items of done and archived tasks are dimmed. Items whose task or project is in the trash are left out, and come back when it is restored. The list follows renames, moves and changes made on other computers at once.
- **Opening.** A double-click or `Enter` on a row shows the item's tab group at its tab, and selects the item's row in the sidebar, with its parents expanded, as the [switcher](#switcher) does.
- **The right-click menu** holds Open and Show in Sidebar for one row, then Reload, Back to Saved and Rename to Page Title while the item's page is open, Copy Address, Open in Browser, Edit Item… for one row, and Remove from Favorites. Several rows can be selected; the menu acts on all of them.
- `Delete`, and `Backspace` on macOS, takes the selected rows out of Favorites, without a question. The items stay where they are.
- **Tabs.** The view has two tabs, **Favorites**, the list above, and **Shortcuts**, the [item shortcuts](#item-shortcuts). It opens at Favorites, and keeps the tab shown while it stays open.

## Item shortcuts

An item of a tab group can have one key combination that opens it, from any window of the app, also while a page has the focus. See [decision 0104](decisions/0104-shortcut-keys-that-open-items.md) and [data model](data-model.md#item).

- **Setting.** The **Shortcut** row of the [item dialog](#item-dialog) records the keys pressed in its field; its clear button takes them away. The keys need Ctrl, Alt or Meta (Command, Option or Control on macOS), unless they are a function key. OK is refused, with a line saying why, for keys the app uses, the global hotkey, a standard key of the system such as copy or find, and keys another item has, which the line names. Items in the Inbox have no Shortcut row.
- **Pressing** the keys opens the item as [Favorites](#favorites) does: its tab group shows at its tab, its row is selected in the sidebar, and the main window comes to the front. Items whose task or project is in the trash do not open. When two items have the same keys, which edits on two computers can make, the first in the sidebar's order opens.
- **The Shortcuts tab** of Favorites lists every item with a shortcut, sorted by its keys, with the keys, the item's icon and title, and where it lives. It lists the items of every group, whatever the [group filter](#group-filter) shows, since the keys open them all. Items of done and archived tasks are dimmed, and keys that two items share are marked. A double-click or `Enter` opens the row's item. The right-click menu holds Open and Show in Sidebar for one row, Edit Item… for one row, and Remove Shortcut. `Delete`, and `Backspace` on macOS, takes the shortcuts of the selected rows away.
- A duplicated item has no shortcut.

## Group filter

The group box in the toolbar shows one group at a time, to work in it without the others in the way. See [decision 0085](decisions/0085-a-group-filter-in-the-toolbar.md).

- **The choices** are All Groups, first and the default, then each group in the sidebar's order, with a dot in its colour. Each workspace keeps its choice on this computer; it is not synced.
- **From the keyboard.** View > Choose Group… (`Ctrl+Shift+G`) opens the group box's list, where Up, Down and `Return` choose. View > Show All Groups (`Ctrl+Shift+0`) chooses All Groups. Both work also while a page has the focus.
- **What belongs to a group.** A project, task, tab group or item belongs to the group of its project. An Inbox entry and a focus tab group belong to the group that was chosen when they were made, kept in their `group` field. Those made with All Groups belong to no group, and show only with All Groups. Edit Focus Tab Group… changes a focus tab group's group; see [Focus](#focus). See [data model](data-model.md#inbox).
- **With one group chosen**, everything shows only what belongs to it: the sidebar's tree and its Focus section, the Inbox and its numbers in the sidebar and the toolbar, [Favorites](#favorites), [Recent](#recent), the [Trash](#trash) and its number, [Duplicate Pages](#duplicate-pages), the [switcher](#switcher), the [destination picker](#destination-picker), and Add to Focus. Empty Trash… deletes only the projects and tasks of the group.
- **New entries.** Pages added to the Inbox, by `+` in a focus tab group, by [links from other apps](#links-from-other-apps) or by the [browser extension](browser-extension.md#protocol), and new focus tab groups, belong to the chosen group, though the focus tab group's dialog can choose another; an Inbox entry made by `+` in a focus tab group belongs to that focus tab group's group. A group made while one group is chosen becomes the chosen one, so its row shows.
- **The browser extension** lists only the chosen group's tab groups, and says only where the group's tab groups and Inbox entries hold a page.
- **Changing the choice** hides a tab group or focus tab group of another group that shows: the empty state shows, and its pages stay loaded out of sight. The same happens when the one that shows moves out of the chosen group, as when its project moves to another group or a focus tab group is given another group, here or on another computer. Opening one of another group, as from the extension's Open in App, chooses All Groups first.
- **What still lists every group**: Move to Group, and the group choice of the project and task dialogs, so a project or task can move out of the chosen group.
- When the chosen group is deleted, or is not in the workspace, All Groups is chosen.

## Recent

Recent lists the items changed last and the items opened last, to get back to them. See [decision 0084](decisions/0084-recent-changed-and-opened-items.md).

- A **Recent** row with a clock, after Favorites in the sidebar, shows always, with no number. Opening it shows a view in the page area, like Favorites, with two tabs: **Changed** first, then **Opened**. It opens at Changed.
- **Changed** lists the 50 items of tab groups changed last, newest first, from every computer that edits the workspace. An item counts as changed when its title, icon, profile or kind changes, or anything its kind keeps, such as its address, its mobile version setting, a note's text or a plugin's data; when it moves to another tab group; or when it is filed from the Inbox. Its zoom, its favorite flag, its place within its tab group, and its title while it follows the page do not count. An item never changed counts from when it was added. See [data model](data-model.md#item).
- **Opened** lists the items whose tab was shown on this computer, most recent first, from the last 50 shown; items removed since then are left out. Each computer keeps its own list, which is not synced. Showing what was shown at the last start does not count.
- **The lists** show each item's icon and title, where it lives, such as "Work › backend › SW-1234 › Review", its address, and when it was changed or opened. Items of done and archived tasks are dimmed. Items whose task or project is in the trash, and items of the Inbox, are left out. The lists follow changes at once.
- **Opening a row**, by double-click or `Enter`, shows its tab group at its tab, and selects the item's row in the sidebar, as in Favorites.
- **The right-click menu** holds Open and Show in Sidebar for one row, then Reload, Back to Saved and Rename to Page Title while the item's page is open, Copy Address, Open in Browser, Edit Item… for one row, and Add to Favorites or Remove from Favorites. On Opened it ends with Remove from Recent.
- `Delete`, and `Backspace` on macOS, takes the selected rows out of Opened, without a question. The items stay where they are. Changed has no such key.

## Duplicate pages

File > Find Duplicate Pages… opens the Duplicate Pages window, which lists pages saved more than once, to remove the extra copies. See [decision 0100](decisions/0100-a-window-lists-duplicate-pages.md).

- **The window** does not block the main window, so copies can be shown while it stays open. Choosing the command again brings it to the front. It closes when another workspace opens.
- **What counts.** Web page items of tab groups, of active and closed tasks, and of the Inbox. Two items are copies when their saved addresses are the same page, as for the extension's [pages already saved](browser-extension.md#pages-already-saved). Items whose task or project is in the trash are left out. Focus tab groups hold references, not copies, and add none. With one group chosen in the [group filter](#group-filter), only its tab groups and Inbox entries count.
- **The list** has a row per set of copies, with the first copy's title and their number, such as "Grafana (3 copies)", and under it a row per copy with its icon, title, where it is, such as "Work › backend › SW-1234 › Logs" or "Inbox", and its address. Sets come in the order of their first copy; copies in the sidebar's order, then the Inbox's. Copies in done and archived tasks are dimmed. The list follows changes at once. With no copies, it says "No duplicate pages."
- **Go To**, a double-click or `Enter` on a copy shows it: its tab group at its tab, with its row selected in the sidebar, or the Inbox with the entry selected.
- **Remove**, `Delete`, and `Backspace` on macOS, removes the selected copies. **Keep Only This** removes the other copies of the selected copy's set. Both ask first, naming the page or the count, unless `Shift` is held, then show the Undo bar in the main window. Undo brings back the items and Inbox entries removed together.

## Trash

Projects and tasks deleted from the sidebar go to the trash first. See [decision 0025](decisions/0025-trash-as-a-list-in-a-top-tab.md) and [data model](data-model.md#trash).

- A **Trash** row after Favorites in the sidebar shows the number of projects and tasks in the trash. It shows only while the trash holds something. Opening it shows the trash in the page area, like the Inbox. Its right-click menu holds Open and [Empty Trash…](#trash).
- The list holds the projects in the trash, each with its tasks, then the tasks in the trash whose project is not, with where each was, such as "Work › backend", and when it was deleted.
- **Several rows** can be selected, with `Ctrl+click` (`Command+click` on macOS) and `Shift+click`. Restore and Delete Permanently… act on all of them. A task whose project is selected too goes with its project.
- **Restore** puts the selected projects and tasks back in their place. Restoring a task whose project is in the trash restores the project too, with all its tasks.
- **Delete Permanently…** deletes the selected projects and tasks for good, after a confirmation. One project or task is named, such as "Delete project backend and its 2 tasks?"; several get one question with the counts, such as "Permanently delete 1 project and 4 tasks?".
- **Details…**, a double-click or `Enter` on a row opens a window with what it held, as text that can be selected and copied: its name, where it was and when it was deleted, then its tasks, tab groups and pages. Each page shows its title and address, and a note its first line. No page is loaded.
- **The right-click menu** holds Details… for one row, Restore and Delete Permanently… for the selected rows, and Empty Trash…. A right click on a row outside the selection selects that row alone; one on the empty space under the rows offers Empty Trash… alone.
- **Empty Trash…** deletes everything in the trash for good, after one confirmation that names the counts, such as "Permanently delete 1 project and 6 tasks in the trash?". It is disabled when the trash is empty.
- No page opens from the trash. Projects and tasks in the trash are left out of the sidebar tree, the destination picker and the project and task lists of dialogs. Tab groups of a task in the trash close.

## Focus

Focus tab groups gather items from anywhere in the workspace, to work on them together. Their pages stay loaded. See [decision 0056](decisions/0056-focus-tab-groups-of-item-references.md), [decision 0083](decisions/0083-an-item-in-focus-keeps-its-home-page.md) and [data model](data-model.md#focus-tab-group).

- **The Focus section** is at the top of the sidebar tree, after the Inbox, Favorites, Recent and the Trash. Its heading row is shown always, so a first focus tab group can be made from its menu or the sidebar's `+` button (New Focus Tab Group…). Its rows are the focus tab groups, in the user's order, with a dot in their colour and their number of tabs. They reorder by dragging.
- **A focus tab group** opens, expands and shows as a tab group does, with "Focus › Name" in the breadcrumb, on a band and a pill of its own colour. Its tab strip sits on a light tint of its own colour. Its tabs reorder by dragging, and select several as other tabs do.
- **It holds references.** Each tab is an item that stays in its own tab group, its home. Changes to the item, such as a rename or a new saved address, show in both places. An item is in at most one focus tab group.
- **Adding.** "Add to Focus ▸", in the menu of a tab or an item row, lists the focus tab groups and "New Focus Tab Group…". It adds every selected tab or item at the end. One already in another focus tab group moves there; one already in this one stays where it is. The menu of an item already in a focus tab group has **Move to Focus ▸** instead, the same list, which moves it to another focus tab group; the one that holds it is disabled. It also has **Remove from Focus**, which takes it out. The tabs of a focus tab group and its rows in the sidebar have Move to Focus ▸ too. When the selection mixes items in focus and items not in focus, the menu has both: Add to Focus takes them all, and Remove from Focus takes out those in focus. Dropping tabs or item rows on a focus tab group in the sidebar adds them at that place; dropping them between its tabs reorders.
- **Closing.** Its tabs have close buttons. A click on one, a middle click, `Ctrl+W` or Close Tab in the menu takes the tab out of the focus tab group, without a question. If another focus tab group also names the item, as after changes on two computers, it leaves that one too, so the tab does not reappear. The item stays in its home. The menu of several selected tabs has Close N Tabs.
- **The marker.** An item's row in its home shows, at its right where a tab group shows its count, a dot in the colour of the focus tab group that holds it. Its tooltip adds "In Focus › Name". The rows under the focus tab group itself have no marker.
- **Two pages.** An item in a focus tab group has a page there and another in its home tab group. Adding it to focus leaves its home page as it is, and the focus tab group loads a page of its own. The two pages have their own history and scroll position, and share the item's profile and its logins. Once the tab leaves the focus tab group, its focus page closes; the home page stays. Moving the tab to another focus tab group takes its focus page along, without a reload.
- **Always loaded.** Focus pages are not unloaded by the [hidden page limit](web-views.md#memory-policy). They unload only when the app stays hidden, as every page does, and load again in stages when it shows. At start, each focus tab group loads its pages a few at a time, in order. After Clear Data on a profile, its focus pages load again the same way.
- **New pages.** `+` and `Ctrl+T` make a web page item in the Inbox and add it at the end. Addresses pasted or dropped on its tab strip make web page items in the Inbox too, added where they were dropped, or after the current tab. Keep on a temporary tab and "Add Link to Tab Group" put the new item in the home tab group of the item whose page opened it, right of that item, and add it to the focus tab group right of that tab. When that item is in the Inbox, or no item opened the page, the new item goes in the Inbox. A page in the Inbox saves its address, zoom and title there, as one in a tab group does.
- **Removed items.** When an item is removed, or its task goes to the trash, its tabs leave every focus tab group. Undo, or restoring the task, brings them back. Done and archived tasks keep theirs.
- **Close**, in the breadcrumb's menu, hides the focus tab group and shows the empty state. Its pages stay loaded.
- **Delete Focus Tab Group…** asks first, then shows the Undo bar. No item is removed.
- **Edit Focus Tab Group…** renames and recolours it, with the tab group's swatches, and chooses its group for the [group filter](#group-filter): "No group (All Groups only)" or one of the groups. See [decision 0095](decisions/0095-a-focus-tab-group-chooses-its-group.md).
- **Show in Sidebar**, in the breadcrumb's menu and the tab's menu, selects the item's row in its home. It is disabled for an item in the Inbox, which has no row.
- **Move to…**, in the tab's menu, moves the item to another tab group. An item in the Inbox is filed there, as the Inbox's Move to… files it; it keeps its id, so its tab stays. On several selected tabs, one destination takes them all, Inbox items and others.
- The switcher finds focus tab groups by name. Its item rows open the item in its home tab group.
- The browser extension does not list focus tab groups yet.

## Item dialog

Edit Item… and the dialog of a new item edit an item's title, its title prefix, its address, its [icon](#item-icons), its profile and its [shortcut](#item-shortcuts). A kind with advanced settings splits the dialog into two tabs, so the first tab keeps what most items change. See [decision 0088](decisions/0088-advanced-settings-on-their-own-tab.md).

- **General** holds the title, the title prefix, the address, the Icon row, the profile and the shortcut.
- **Title prefix** is text shown before the title, with a space, such as "REVIEW", wherever the item's title shows. Changing it does not rename the item, so a title that follows its page goes on following it. See [decision 0103](decisions/0103-a-title-prefix-on-items.md).
- **Advanced** holds the settings that few pages need: the [mobile version](web-views.md#mobile-version), the [newer Chrome version](web-views.md#reported-chrome-version), [Open only in the browser](web-views.md#pages-that-open-only-in-the-browser) and the [Reload](item-kinds.md#automatic-reload) row. A new setting of this kind goes here too.
- The dialog opens on General. A kind without advanced settings, such as a Markdown note, has no tabs.

## Item icons

Each item shows one icon, in the sidebar, on its tab, in the switcher and in the Inbox list: its own icon, else its host's, else its page's icon (favicon), else its kind's line icon. A Markdown note's line icon is a note; a web page's is a page. See [icons](data-model.md#icons) and [decision 0049](decisions/0049-custom-item-icons.md).

The item dialog has an **Icon** row: a button that shows the chosen icon and its name, with a menu:

- **Default Icon**: no icon of its own, so the item shows its host's icon, its page's icon or its kind's line icon.
- **Logo…** opens a picker of brand logos, such as Jira and GitLab: a search field over a list of logos with their names. Typing filters by name; Up and Down move the selection; Return or a double click chooses.
- **Image File…** opens a file dialog for an image. The image is copied into the workspace, so it syncs. A file that cannot be read, or is larger than 1 MB, is refused with a message. The sample workspace disables it.

For a web page with an address, a check box under it reads **Use for every page of** and the address's host, such as "Use for every page of jira.mycompany.com". Its text follows the address as it is typed.

- The dialog opens with the item's own icon and the box off. An item without one, whose host has an icon, opens with the host's icon and the box on.
- Until the Icon row is changed, it follows the typed address the same way: correcting the address to another host shows that host's icon, if it has one, and never gives one host's icon to another.
- With Default Icon, the button shows what the item will show: its host's icon, else its page's or its kind's icon.
- On OK with the box on, the chosen icon becomes the host's, and the item keeps no icon of its own. Choosing Default Icon with the box on removes the host's icon.
- On OK with the box off, the chosen icon becomes the item's own. If the dialog opened with the box on, the host's icon is removed.

## Switcher

`Ctrl+K`, or View > Go To…, opens a switcher over the main window. It finds tasks, tab groups and focus tab groups by name, and items by title or address, across the workspace. Choosing a tab group or a focus tab group opens it. Choosing an item opens its tab group at that tab. The window comes to the front. The chosen tab group, focus tab group or item is selected in the sidebar, with its parents expanded, so it can be seen. One of a done or archived task turns on Show Done and Archived Tasks first.

- Choosing a task opens nothing. The sidebar shows, if it was hidden, with the task selected and its parents expanded, and the tree takes the keyboard focus. A done or archived task turns on Show Done and Archived Tasks, so its row can be seen.
- The list holds the focus tab groups first, then every task, tab group and item except those in the trash, each task just before its tab groups. Done and archived tasks, with their tab groups and items, are dimmed and come after the others.
- Each row shows its kind, the name or title, with the matched letters in bold, and where it is, such as "Work › backend › SW-1234", or "Focus" for a focus tab group. A task shows its colour square or the task marker, as in the sidebar.
- Equal matches list tasks first, then tab groups and focus tab groups, then items.
- Up and Down move the selection, `Enter` or a click chooses, and `Escape` closes the switcher.
- The selected row is filled with the highlight colour, with its text in the highlighted text colour, as the sidebar's selected row, on every system.

## Profiles

Profiles > Manage Profiles… lists the profiles, as in Mirante: add, rename, delete, set the default, and "Clear Data…", which removes a profile's logins on this computer. The group dialog, the tab group dialog and the item dialog of a web page each have a profile choice.

## Look

Mirante Pages looks like Mirante. Standard controls, such as buttons, menus, lists and dialogs, keep the platform's own look. A few controls are drawn by the app itself, the same way on every platform, so the app looks calm on macOS as well as on Windows and Linux. The code is Mirante's `AppStyle`, a `QProxyStyle` around the platform style, copied with its rules. No style sheets are used for these controls. See [decision 0022](decisions/0022-mirante-look.md).

- **The toolbar** keeps the platform's look for its buttons, as tool buttons in a `QToolBar` do in `AppStyle`. Its icons are 16 by 16, as elsewhere.
- **Tool buttons** outside a toolbar, such as the sidebar buttons and the page toolbar, are flat. A light rounded fill shows when the mouse is over one, and a stronger one while it is pressed or on.
- **Tabs**, in the item tab strip and the Inbox's view, are rounded fills. The current tab is filled with the highlight colour, the same colour as the sidebar's selected row. Its text and close button take the highlighted text colour, and so does its icon when the icon has one colour, as line icons do; an icon in colour, such as a page's own icon, keeps its colours. The tab under the mouse has a light grey fill.
- **The breadcrumb** is a row of flat buttons separated by a muted `›`, in text 15% larger than the window's. The group, project and task are in a medium weight and a muted colour. The tab group's name is bold, in the full text colour, after a dot in its colour, as Chrome's tab groups show it. It sits on a pill of the tab group's colour, drawn as the sidebar's group pills are. The row has a band of the group's colour, 20% mixed into the window colour, a little stronger than the item tab strip's 12%, so the toolbar, the breadcrumb and the tab strip read as three rows.
- **Tabs start at the left** of every tab bar, on every platform, as in a browser.
- **Close buttons on tabs**, in the Inbox's view, are on the right. The item tab strip has none. They show on the current tab and on the tab under the mouse only.
- **The item tab strip** and the page toolbar sit on a light tint of the tab group's group colour, 12% mixed into the window colour, as Mirante's item cell headers do. The tab group's place in the hierarchy shows without reading.
- **The sidebar** has a light grey background, a little darker than the window, with rounded row shapes, as in macOS sidebars:
  - The selected row is a rounded shape in the highlight colour, inset from the sidebar's edges. It keeps its full colour when the sidebar loses the focus.
  - It is compact: each level is indented 16 pixels, where Qt 6.10's Windows 11 style would indent 30. Mirante indents 20, but its tree stops at tasks, and this one has two levels more, tab groups and their pages.
  - Groups are headings: bold, a little larger, with the name in a pill of the group's colour, a light tint with a thin edge in a stronger tint.
  - Project rows have a light tint of their group's colour, in the same rounded shape.
  - The [open row](#sidebar) has the same shape, filled with 22 % of the highlight colour over the row's own background.
  - Projects and tasks have Mirante's markers in place of an icon: a small rounded square for a project and a small dot for a task, in Mirante's faint blue of a Normal priority. A task with a colour shows a rounded square in its colour instead of its dot.
  - Task names are in a medium weight, so a task stands out from the tab groups under it.
  - Tab group rows have a dot in their colour and their number of items, dimmed, on the right. The name is in the full text colour; a muted name looked disabled.
  - An expanded tab group has a rail: a 2 pixel line in its colour, from under its dot down the indentation of its items to its last item, as Chrome underlines the tabs of a group. It binds the tab group and its items into one block without another background.
  - Item rows show the item's [icon](#item-icons), and its whole title in a tooltip, since the sidebar may cut it short. The tooltip's second line is the item's full saved address, if it has one that is not already its title. An address over 100 characters continues on more lines.
  - Done and archived tasks, when shown, are dimmed.
- **Icons** are single-colour line drawings, 16 by 16, with a 1.2 pixel stroke in grey (`#4b5563`), as Mirante's. The style redraws them, and any other icon of one colour, in the highlighted text colour on the current tab. Mirante's icons are copied where they fit, such as back, reload, open in browser, filter, expand and collapse. New ones, such as tab group, Inbox, favorites, Markdown, keep and save page, are drawn in the same way. A page's own icon (favicon), a brand logo and an image file are shown in their colours.
- **The warning bar** and the Undo bar have dark text on amber, with no frame.
- **Push buttons** show no focus ring. The default button still shows by its colour.
- **Forms** in dialogs fill the dialog's width and start at its top left on every platform.
- **Dialogs on macOS** are attached to the window they belong to, as child windows, so they stay directly above it. A dialog that shows a native panel instead, such as the save panel of a download, is left alone: its own Qt window is off screen, and attaching it would show it. The code is Mirante's `AttachedDialogs`, in `src/platform/`. The system's colour picker, which "Other…" opens, is one panel that macOS keeps for the whole app; it opens on the current desktop (`platform::showColourPanelOnActiveSpace`), not on the desktop where it was last shown.
- **Light and dark.** Every colour is taken from the palette or mixed into it, so the look works in light and dark modes. The app follows the system's mode unless Appearance in [Settings](#settings) chooses one. See [decision 0043](decisions/0043-appearance-setting.md).

### Window colour

Window colour in [Settings](#settings) paints the main window's frame, so the window is easy to tell from others. The choices are None, eight soft colours, three muted dark ones, and "Other…" for any colour. The group colours are not offered: they are made for dots and pills, and are too strong on so large a part of the window. Each choice is a circle with a darker edge, or a lighter one in the dark appearance, so the pale and the dark ones stand out in the dialog.

- **The frame** is the title bar, the menu bar on Windows and Linux, the toolbar and the sidebar. The breadcrumb, the tabs, the pages and the dialogs keep the system's colours.
- The sidebar is a little darker than the colour, as it is a little darker than the window without one.
- Text on the frame is black or white, whichever reads better. A line icon, or another icon of one colour, takes the text colour when its own does not stand out, and the tree's arrows always do. Where the highlight colour does not stand out, the selected row and the text colour swap colours.
- "Colour the sidebar's tree too", on by default and enabled while a colour is chosen, includes the sidebar's tree. Off, only the sidebar's header has the colour, and the tree keeps the system's.
- The toolbar's group box is a flat rounded shape on the colour, and its list has the colour too. The search field has a shade of the colour: darker on a light colour, lighter on a dark one.
- The title bar takes the colour on macOS and on Windows 11. On Windows 10 and Linux it stays as the system draws it.

It is a setting of this computer, and applies on OK. See [decision 0109](decisions/0109-a-colour-for-the-window-frame.md).

## Downloads

Downloads go straight to the download folder, the system's unless [Settings](#settings) chose another, as in Chrome; a file name that is taken gets a number, such as "report (1).pdf". "Ask where to save each file" in [Settings](#settings) asks instead. See [decision 0093](decisions/0093-downloads-save-straight-to-the-folder.md).

One Downloads window lists every download of the app, from every window and profile, as Chrome's downloads page does. View > Downloads (`Ctrl+J`, `Command+Option+L` on macOS) and the toolbar's Downloads button open it; it is a window of its own and stays open beside the main window. `Escape` closes it. See [decision 0092](decisions/0092-one-downloads-window-for-the-app.md) and [downloads](web-views.md#downloads).

- **The list** shows the newest download first, under a heading per day: Today, Yesterday, then the date. Each row is a card with the file's icon, its name, the address it came from, cut in the middle when too long, and a line that says its state.
- **A download in progress** shows a progress bar, its speed, how much arrived of its size and the time left, such as "1.2 MB/s, 3.4 MB of 10 MB, 6 seconds left", with **Pause** and **Cancel**. A paused one says "Paused, 3.4 MB of 10 MB", with **Resume** and **Cancel**.
- **A finished download** has a link for its name, which opens the file with the system's app for it, and **Show in Folder**, which shows the file selected in Finder, File Explorer or the Linux file manager. A file deleted since shows its name struck through and "Deleted".
- **A cancelled or failed download** shows its name struck through and "Cancelled", or "Failed:" and the reason. A failed download of this run has **Retry**, which goes on where it stopped, when Qt WebEngine can resume it.
- **The headings and "Deleted"** are brought up to date each time the window shows.
- **The `×`** at the end of a row removes it from the list. It cancels a download that runs, and never deletes the file.
- **The search field** at the top filters by file name and address. **Open Downloads Folder** opens the folder downloads go to. **Clear All** removes every download that does not run from the list, without asking, as in Chrome; the files stay.
- **Quitting** while downloads run asks first: "A download is in progress. Quitting cancels it. Quit anyway?"

## Settings

Settings… (Mirante Pages > Settings… on macOS) holds this computer's options, on tabs. It opens on General. OK writes the options of every tab, and Cancel drops them, except for Register and Unregister, which act at once. A new option goes on the tab it belongs to. See [decision 0111](decisions/0111-settings-on-tabs.md).

**General**

- the global hotkey, with Clear;
- "Closing the window keeps Mirante Pages running in the tray";
- on macOS with a tray, "Clicking the Dock icon hides Mirante Pages when it is in front";
- "Start Mirante Pages when I sign in". For these four, see [tray and global hotkey](#tray-and-global-hotkey);
- "Check for a newer version once a day", on by default. See [updates](#updates).

**Appearance**

- Appearance, which is "Same as the system", "Light" or "Dark";
- the [window color](#window-colour), "None" by default, with "Color the sidebar's tree too";
- "Show the pages' own icons", on by default. Off, web pages show the line icon of their kind unless they have an [icon](#item-icons) of their own or of their host;
- **Markdown text size**: the size of the text of [Markdown notes](item-kinds.md#markdown), in Edit and in Preview, from 9 to 32 points, or "Default" for the system's sizes. Open notes change on OK.

**Pages**

- how many pages load at once when a tab group opens;
- the hidden page limit;
- "Unload pages when hidden after", 5 minutes by default, or Never. See the [memory policy](web-views.md#memory-policy).

**Downloads**

- **Download folder**: the folder downloads go to, the system's by default, with **Change…**, which asks for a folder, and **Use Default**, which goes back to the system's. See [decision 0094](decisions/0094-a-setting-for-the-download-folder.md);
- "Ask where to save each file", off by default, as in Chrome. Off, downloads go straight to the download folder. See [downloads](#downloads).

**Extension** holds the browser extension: whether the native messaging host is registered, with Register and Unregister buttons, whether the extension is connected, and **Install the Extension…**, which shows the steps. See [browser extension](browser-extension.md#installing-the-extension).

**Plugins**. **Settings…** in the tab of a plugin item opens on this tab.

- "Turn on plugins", off by default, whose tooltip says "Plugins are web pages in zip files, installed on each computer. Install only plugins you trust.". The box takes effect on OK, as the other options do, without a restart; Cancel leaves plugins as they were.
- "Plugin developer mode", off by default and enabled only while "Turn on plugins" is checked, whose tooltip says "For writing plugins: runs plugins from debugging folders, and offers Pack and Inspect. Leave it off to use plugins."; it also takes effect on OK.

File > Plugins… opens the [Plugins dialog](#plugins). See decisions [0078](decisions/0078-plugins-are-experimental-and-off-by-default.md), [0079](decisions/0079-plugin-developer-mode.md) and [0081](decisions/0081-plugins-are-no-longer-experimental.md).

## Plugins

A plugin is a web page in a zip file that the user installs on each computer, shown in the tab of a [plugin item](item-kinds.md#plugin). Plugins are off until "Turn on plugins" is checked in [Settings](#settings). How to write one is in [writing plugins](plugins.md).

While plugins are off: the `+` menus have no plugin entries, the Plugins dialog cannot be opened, the notice bar does not show, and the workspace's plugin list is not written. Plugin items stay in the sidebar and their tab groups, unchanged, and their tabs show "Plugins are turned off in Settings." with **Settings…**. Turning plugins off closes the Plugins dialog and unloads every plugin page.

### The Plugins dialog

It lists the plugins of this computer. It opens from File > Plugins…, the notice bar and a plugin tab's placeholder, as a window of its own that stays open beside the main window. File > Plugins… is shown when the app has plugin support and enabled only while plugins are on.

- **The list** has one row per plugin, and one per folder when two debugging folders have the same id, so each can be removed: its icon, name, id, version, where it comes from (installed, or "Debugging" and the folder), and its state with the reason when it does not run. Buttons act on the selected row: **Get New Version** when it has an `updateUrl`, which opens it in the browser; **Uninstall…** for an installed plugin, after confirmation, with the check box "Also forget its secrets on this computer", off, when the plugin keeps secrets; **Forget Secrets…**, enabled while the plugin keeps secrets in any workspace, which removes them all after confirmation; **Show in Folder**; and **Pack…** for a debugging folder, which writes it into a `.mpplugin` file the user chooses, shown only in plugin developer mode.
- **Kept secrets.** A plugin that is not installed but still keeps secrets on this computer has a row too, named by its id, with the state "Not installed; secrets kept"; only **Forget Secrets…** acts on it.
- **Accounts…** opens the [accounts](#accounts) of the open workspace.
- **Install Plugin…**, above the list, asks for a `.mpplugin` file and opens the [install dialog](#the-install-dialog).
- **Add Debugging Folder…** and **Remove Debugging Folder**, below it, manage the [debugging folders](plugins.md#debugging-folders). A folder inside a workspace folder is refused with the reason. Without plugin developer mode, both buttons are hidden and the list shows no debugging folder ([decision 0079](decisions/0079-plugin-developer-mode.md)).
- **Used by this workspace**, a second list, has one row per entry of the [workspace's plugin list](data-model.md#plugins-in-the-workspace): name, id, the workspace's version, and the state on this computer: Installed, Not installed or Older. A plugin replaced by a debugging folder counts as installed. **Get New Version** opens the entry's `updateUrl` after asking "Open <host> in the browser?", and only when it is `https`. **Remove from Workspace…** drops the entry, after a confirmation that says how many items still use the plugin.
- Every name, version and reason from a plugin or from the workspace is shown as plain text.

### Accounts

Tokens that plugins share, for the open workspace on this computer ([decision 0106](decisions/0106-plugins-share-accounts-that-the-app-keeps.md)). **Accounts…** in the Plugins dialog lists them: name, host, owners (or "Default"), and the plugins of this computer that may use each. **Add…**, **Edit…** (or a double-click) and **Remove…**, after confirmation, act at once.

- **The account dialog** has the name, the host, the owners with commas between them, how the token is sent ("Authorization: Bearer" or another header), and the token. A saved token is never shown: the field is empty, and leaving it empty keeps the token. A new host needs the token again. The dialog stays open and says why when an account cannot be saved, such as a second one without owners for the host.
- **When a plugin asks** for an account, the same dialog opens over the main window. It names the plugin, shows the plugin's help text as plain text, and keeps the host fixed. When the host has accounts, a list chooses between them and a new one; it starts at the account that serves the request now, or at a new one. It adds the owner asked for to the owners, except for the host's default account, which serves every owner without an account of their own. Only one such dialog opens at a time, and only for a page that is shown.
- **Forget Secrets…** and uninstalling a plugin do not remove accounts.

### The install dialog

It shows the plugin's name, id and version, its `updateUrl`, and the hosts and permissions it asks for, as a list without check boxes: installing grants them all. Each permission has its meaning beside it: `fetch`, "requests to the hosts above, made by the app"; `secrets`, "values kept in this computer's key store"; `tabs`, "the titles and addresses of the tabs in its tab group"; `accounts`, "your accounts for the hosts above, without seeing their tokens". A plugin that asks for `fetch` without hosts gets the line "It asks for fetch but names no host, so it cannot reach any." The confirm button names what installing does: **Install**, **Update from 1.2.0 to 1.3.0**, **Reinstall 1.3.0** for the same version, or **Downgrade from 1.3.0 to 1.2.0**, which asks once more. A file that breaks a rule shows only the reason and Close. Installing copies the file into this computer's `plugins.d`; open tabs of the plugin then load the new version.

### The notice bar

When a workspace opens, and once its plugins are read, a bar under the [update bar](#updates) names the plugins of its list that are missing or older on this computer: "This workspace uses plugins that are missing or out of date on this computer: Notes board." It has **Plugins…** and a close button. It shows once per opening of the workspace, only while plugins are on, and looks like the update bar. While it shows, it follows this computer's plugins: installing or updating what it names takes the name off, and the bar goes when none is left. Turning plugins on with a workspace open shows it then, once they are read.

### Plugin tabs

- **Placeholders.** When the plugin does not run, its tab shows the plugin's name or id, a line that says why, and at most one button: **Settings…** while plugins are off, nothing while they are being read at start ("Loading plugins…"), **Get New Version** for a plugin that is not installed but listed with an `https` `updateUrl` in the workspace's list, which asks before opening it, and **Plugins…** otherwise. The reasons are in [the plugin kind](item-kinds.md#plugin). When the plugin starts to run, the tab shows the page, at once if it is shown.
- **The version bar.** When the workspace uses a newer version of the plugin than this computer has, a bar above the page says "This workspace uses version 1.3.0. This computer has 1.2.0.", with **Get New Version** when the plugin has an `updateUrl`, and a close button that hides it until the tab loads again. The page still runs.
- **Inspect**, in the tab's menu of a plugin from a debugging folder, opens the page's developer tools in a window of their own.
- A plugin item's title follows the page's `setTitle` until the user renames it, as a web page's title follows its page. Its icon is its own, else the plugin's icon, else a puzzle piece.

Each option's explanation is in its tooltip, not in a line under it, so the dialog stays short. Only the lines that say what to do in the present state, such as reloading an outdated extension, show under a field.

## Updates

Mirante Pages tells its users when a newer version is out, and downloads nothing itself. See [decision 0052](decisions/0052-check-for-updates-with-personal-ai-shared.md).

- **The check** reads the `update.json` of the latest release on GitHub, through `shared::update_check` of personal-ai-shared. It runs ten seconds after start and every hour, and reads the manifest at most once in 24 hours, unless "Check for a newer version once a day" is off in [Settings](#settings). An app that was offline tries again at the next hourly check. A failed check says nothing; the reason is logged.
- **The update bar**, above the tabs, says "Mirante Pages 0.14.0 is out." on a light tint of the highlight colour, so it does not look like a warning. **Download** opens the release's package for this system in the browser: the setup on Windows, the disk image on macOS, the `.deb` on Linux, or the release page if it has none. **What's New** opens the release page. **Skip This Version** hides the bar, and automatic checks no longer tell of that version or an older one. The close button hides it until the next check that finds it.
- **Help > Check for Updates…**, in the application menu on macOS, checks at once, also while the daily check is off, the 24 hours have not passed or the version was skipped. A newer version shows on the bar. Otherwise a message says that this is the newest version, or that the app could not find out.
- `MIRANTEPAGES_UPDATE_MANIFEST`, an environment variable, names another manifest, such as a `file://` address, to try the check by hand.

## Tray and global hotkey
Adapted from Mirante. See [decision 0034](decisions/0034-tray-global-hotkey-and-start-at-sign-in.md).

- **Tray icon.** The app shows an icon in the Windows notification area, the macOS menu bar or the Linux system tray. A click shows or hides the app; on Windows it hides the app when the window shows on the current virtual desktop, even behind other windows. On macOS a right click or a Control-click opens the menu instead. The icon's tooltip names the app; on macOS it does not show while the app is hidden with Command-H, because macOS would unhide the app to show it ([external bugs](external-bugs.md#appkit-showing-a-tooltip-unhides-a-hidden-app)). The menu has Show Mirante Pages, Settings… and Quit. Under an open modal dialog, Quit brings the dialog to the front instead.
- **Closing the main window** quits, unless "Closing the window keeps Mirante Pages running in the tray" is on in Settings…. Then it hides the app to the tray. File > Quit always quits. Without a tray, the option is off and cannot be changed.
- **Hidden to the tray**, the main window and its other open windows, such as a dialog that is not modal, are hidden together and come back together. The pages are frozen, as for a minimised window, and unload once the app has stayed hidden for the delay set in Settings…. On macOS the app leaves the Dock and Command-Tab while hidden. An icon the user keeps in the Dock stays, without the dot of a running app, and a click on it brings the app back ([decision 0116](decisions/0116-a-hidden-app-leaves-command-tab.md)). Before hiding, the app saves the edits, the window's place and what is shown. They come back where they were hidden, on the same monitor if it is there. A monitor switched off or taken by a KVM switch leaves Windows, which moves a window that no longer overlaps any screen onto the ones left, against their edge. When the monitor returns, Windows moves back the shown windows but not the hidden ones, so without this a hidden window would come back on another monitor.
- **The window's place for each monitor setup.** The app keeps the main window's place and whether it is maximised for each set of monitors it has run on, named by their sizes and positions. At start, and when it comes back from the tray after the monitors changed, the window goes to the place kept for the monitors there are, else to the one saved last: on the monitor that holds its centre, made smaller if it does not fit, or centred on the primary monitor if its own is gone. Hidden after the monitors changed, its place is not saved, as the system may have moved it. Not Qt's `restoreGeometry()`, which finds the monitor by its place in a list that changes when a monitor leaves and returns. See [decision 0101](decisions/0101-the-window-keeps-a-place-per-monitor-setup.md).
- **The global hotkey** shows or hides the app from any application: Control+Shift+S on macOS, Alt+Shift+S elsewhere, until changed or cleared in Settings…. If a window of the app is in front, it hides the app; otherwise it brings the app to the front, with an open modal dialog. If another application holds the keys, Settings… says so. Wayland has no global hotkeys; there, bind a desktop shortcut to the app.
- **A Dock click hides the app,** on macOS, when "Clicking the Dock icon hides Mirante Pages when it is in front" is on in Settings…. It is off by default. The click hides the app to the tray only when the app was already active and its window is shown, not minimised, with no modal dialog open; a click that makes the app active, or shows it again after it was hidden, only brings it to the front. So do more clicks while the app is still busy showing its window. Opening the app from the Finder while it is in front hides it too ([decision 0082](decisions/0082-a-dock-click-can-hide-the-app.md), [decision 0112](decisions/0112-dock-clicks-are-told-apart-by-idle-time.md)).
- **Start at sign-in.** "Start Mirante Pages when I sign in" in Settings… adds the app to the system's sign-in items. The system keeps this choice, so a change in System Settings or the autostart folder shows there. Started at sign-in, the app stays hidden in the tray until the tray, the hotkey, a second start or the extension calls it. On macOS, the system may ask the user to allow it in System Settings > General > Login Items; the app offers to open that page.
- **A second start**, the extension's open in app, and on macOS opening the app from the Finder or a click on its Dock icon, bring a hidden or minimised app back.
- **A log of the window's places**, `window-places.log` in the web data folder, records hiding to the tray, bringing to the front, the window's moves while hidden or just after it came back, and the screens that come, go or change. Each line has the window's place as Qt and as the system have it, and every screen. Past 256 KB it becomes `window-places.log.1` and a new file starts. It is there to find out why a window shows on another monitor.
- **The window comes to the current desktop** when the app is brought to the front by the tray, the global hotkey, a second start or the extension. macOS would otherwise switch to the Space the window was left on, and Windows would leave it on its virtual desktop. On macOS, Command-Tab and the Dock switch to the window's Space, as for other apps. On Windows a dialog also opens on the desktop of its window. See [decision 0044](decisions/0044-main-window-comes-to-the-current-desktop.md).

## Command line

- `--workspace <folder>` opens that workspace instead of the last one.
- `--settings <file>` keeps this computer's settings in that INI file instead, as Mirante does. With it, two instances on one computer keep separate settings.
- `--hidden` starts the app hidden in the tray, as at sign-in.
- `--web-data <folder>` keeps the web logins in that folder instead. Only one instance runs per web data folder: a second start hands its `--workspace` to the running one and exits. With both options, two instances on one computer can open the same workspace to check sync, or a build can be tried beside the installed app. Such an instance names its folder in the window title and the tray, "Mirante Pages (<folder>)", and Settings… does not offer to start it at sign-in: the system keeps one sign-in item for the app, which starts the usual instance. Without `--settings` it shares this computer's settings with the usual instance, and so the names of plugin secrets and the secrets in the key store. See [decision 0102](decisions/0102-a-copy-with-its-own-web-data-says-so.md).
