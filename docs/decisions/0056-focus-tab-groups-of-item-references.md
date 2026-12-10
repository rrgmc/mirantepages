# 0056. Focus tab groups hold references to items

- Status: Proposed
- Date: 2026-12-10

## Context

The user works on pages from several tasks at once, such as a merge request in one task, a ticket in another and a dashboard in a third. Each sits in its own tab group, so working on them means switching tab groups, and the hidden page limit unloads the pages left behind. The user asked for a "focus mode": tab groups of their own, filled by hand with tabs from anywhere, whose pages stay loaded, and whose tabs can be closed at any time.

This is not Mirante's Focus view, which lists active tasks by priority. [Decision 0020](0020-no-priority-or-focus.md) still rules that out.

## Decision

The workspace has **focus tab groups**, outside the hierarchy. Each has a name, a colour and an ordered list of item ids. It holds **references**: an item stays in its own tab group, its home, and the focus tab group points to it.

- **Sidebar.** A Focus section at the top of the tree, after the Inbox and the Trash, lists the focus tab groups. Each one opens and expands as a tab group does. The breadcrumb shows "Focus › Name".
- **Adding.** "Add to Focus ▸", in the menu of a tab and of an item row, lists the focus tab groups and "New Focus Tab Group…". It takes every selected tab or row. An item is in at most one focus tab group: adding it to another moves it. A tab or an item row dropped on a focus tab group in the sidebar is added there too.
- **Closing.** A focus tab group's tabs have close buttons. Closing a tab, with its button, a middle click, `Ctrl+W` or its menu, removes the reference at once, without a question. The item stays in its home. This keeps [decision 0039](0039-tabs-do-not-remove-items.md) for tab groups and makes an exception for focus tab groups, where a close removes nothing from the workspace.
- **One page per item.** An item shown in a focus tab group keeps its one page there. Its tab in its home tab group shows a placeholder, "Open in Focus › Name", with a button that shows it there.
- **Always loaded.** Focus pages are never unloaded by the hidden page limit, and do not count towards it. At start, every focus tab group loads its pages, a few at a time, as an opened tab group does ([decision 0021](0021-load-all-tabs-a-few-at-a-time.md)). Freezing still applies to a minimised window or a hidden app. Close, in the breadcrumb's menu, only hides a focus tab group; its pages stay loaded.
- **New pages.** `+` in a focus tab group makes a web page item in the Inbox and adds it to the focus tab group. Keep and "Add Link to Tab Group" put the new item in the home tab group of the item whose page opened it, and add it to the focus tab group right of that item. When the opener is an Inbox item, or there is none, the new item goes to the Inbox, as `+` does.
- **Removed items.** Removing an item drops its references, and Undo brings them back. A reference to an item of a task in the trash shows no tab but stays in the file, so restoring the task brings the tab back. Done and archived tasks keep theirs.
- **Files.** Each focus tab group is one file, `focus/<uuid>.json`, synced like every other entity.
- **The extension** does not list focus tab groups at first.

## Alternatives

- **A mode switch** that replaces the sidebar tree with the focus tab groups. It hides the tree the tabs come from, and needs a way back.
- **Copies of the items.** Closing a tab could then delete nothing of value, but edits to the copy, such as a new saved address or a renamed title, would not reach the original.
- **Two pages for an item in both places.** Simple, but it doubles the memory of the pages the user cares about, and the two pages drift apart.
- **Focus tab groups kept on each computer**, in the device settings. Each computer would need its own, and they would not follow the user.
- **An item in several focus tab groups.** The first would hold the page and the others a placeholder: more rules for little use.
- **Load a focus tab group only when first shown.** Lighter at start, but the first switch waits, which is what focus mode sets out to avoid.

## Consequences

- Pages from several tasks can be worked on together, and stay loaded.
- Focus pages are outside the memory policy, so many of them use much memory. The user controls this by closing tabs.
- The model, the store and the sidebar gain a new entity and a new file folder. Older apps ignore the `focus/` folder.
- A tab group view must handle an item whose page is in another view.
- "Focus" names a feature again; decision 0020 remains about priorities.
