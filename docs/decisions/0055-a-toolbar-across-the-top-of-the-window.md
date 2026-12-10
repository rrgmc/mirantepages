# 0055. A toolbar across the top of the window

- Status: Proposed
- Date: 2026-12-10

## Context

The commands used most often outside a page were spread out. Go To… had only `Ctrl+K` and a menu item. New Group…, New Project…, New Task… and New Tab Group… were in the sidebar's `+` menu, which is gone while the sidebar is hidden. The Inbox was a sidebar row. Settings… was in a menu. A hidden sidebar came back through a `»` button before the breadcrumb. Mirante has no toolbar to copy.

## Decision

The main window has a `QToolBar` across its top, above the sidebar and the page area. From left to right it holds:

- **Sidebar**, a checkable button that shows or hides the sidebar, as View > Sidebar does. It replaces the `»` button before the breadcrumb.
- **New ▾**, a menu with New Web Page and New Markdown Note for the shown tab group, then the entries of the sidebar's `+` menu, placed by the shown tab group, else by the sidebar's current row.
- **Inbox**, which opens the Inbox and shows its number of entries after its name.
- **A search field** in the middle, which opens the switcher when clicked. It only looks like a field: typing happens in the switcher.
- **Settings**, at the right.

New and Inbox show their names beside their icons. Sidebar and Settings show only an icon, with a tooltip. The toolbar cannot be moved or hidden. Its buttons keep the platform's look, as `AppStyle` keeps it for tool buttons in a toolbar.

## Alternatives

- **No toolbar, more shortcuts.** Shortcuts are quick for those who know them, but nothing on screen tells a new user about `Ctrl+K`.
- **Page commands in the toolbar**, such as Back, Forward and Reload. Each web page tab already has its own toolbar with them, and Markdown tabs do not use them.
- **Text on every button.** Clear, but wider. Sidebar and Settings have icons that are understood without text.
- **Icons only.** The narrowest, but "New" and "Inbox" are found faster with their names.
- **A real search field that filters in place.** The switcher already searches, ranks and shows where each match lives. A second search would repeat it.
- **More buttons**, such as Open in Browser for the tab group, Manage Profiles… or the done and archived filter. They are used less often, and each has a place next to what it acts on.

## Consequences

- The search, New and Inbox stay within reach while the sidebar is hidden.
- The window loses about 30 pixels of height to the toolbar.
- The `»` button is gone. View > Sidebar, `F4`, the toolbar button and the sidebar's `«` button show and hide the sidebar.
- The sidebar's `+` menu and the toolbar's New menu share their entries through `EntityActions::fillAddMenu`.
