# Overview

## Vision

Mirante Pages keeps the web pages of each piece of work together, and opens them all at once as tabs.

Chrome's tab groups do this for a handful of groups, but they have no structure above the group, and saved groups are hard to find again. Mirante Pages puts tab groups into the same hierarchy as [Mirante](https://github.com/rrgmc/mirante):

1. **Groups**, such as "Personal" and "Work".
2. **Projects** inside a group.
3. **Tasks** inside a project.
4. **Tab groups** inside a task.
5. **Items** inside a tab group. Most items are web pages. An item can also be a Markdown note, and other kinds can be added later.

The usual way to use it:

1. Select a tab group in the sidebar.
2. Its items open as tabs in the app's own browser view, as in Chrome. A web page tab shows its page. A Markdown tab shows an editable note.
3. Browse, read and edit. Open any page in Chrome when needed.
4. In Chrome, press the extension's button to send the current page, the selected tabs or a whole Chrome tab group to a tab group in the app, or to its Inbox.

See [the glossary](README.md#glossary) for exact definitions.

## Relation to Mirante

Mirante is a dashboard app: tasks hold typed items arranged in layouts of splits and tabs, and modules read GitLab, GitHub and Jira. Mirante Pages is a narrower app with the same base:

| | Mirante | Mirante Pages |
|---|---|---|
| Hierarchy | Group, project, task, item | Group, project, task, tab group, item |
| Display | Dashboards of splits, tabs and cells | Tabs only, one row per open tab group |
| Item types | Many, in compiled-in modules from several repositories | A few kinds, registered inside this repository |
| API integrations | GitLab, GitHub, Jira, Claude | None |
| Tokens | Kept in the system keychain | None in the first version |
| Browser extension | None | Yes |

Mirante Pages is a separate repository and a separate app. It copies and simplifies the parts of Mirante that apply, such as the file storage, the web profiles and the Markdown view. It does not link `mirante-core`. See [decision 0001](decisions/0001-qt6-in-its-own-repository.md) and [architecture](architecture.md#what-is-copied-from-mirante).

## Platforms and stack

- macOS, Windows and Linux, as Mirante. See [decision 0009](decisions/0009-three-platforms.md).
- Qt 6.8 LTS with Qt Widgets and Qt WebEngine, in C++17, built with CMake.
- The browser extension is a Chrome Manifest V3 extension in TypeScript.
- English only in the first version. Every text the user sees goes through `tr()`, so translations can be added later. See [decision 0011](decisions/0011-english-only-first.md).

## Scope of the first version

- The full hierarchy, with task states and a trash, as in Mirante.
- Storage as JSON files in a workspace folder that an external tool can sync. See [decision 0002](decisions/0002-files-in-a-synced-folder.md).
- Two item kinds: Web page and Markdown.
- Several tab groups open at once, each as a tab of the main window, with its items as a second row of tabs. A tab group can be detached into its own window.
- Login profiles, as in Mirante.
- Open the current page, or a whole tab group, in Chrome.
- An Inbox for pages not yet filed.
- The Chrome extension: send the current tab, the selected tabs or a Chrome tab group, to a tab group chosen in a picker or to the Inbox.
- A `Ctrl+K` switcher to find any tab group or item by name or address.

The order of work is in the [roadmap](roadmap.md).

## Non-goals

- **No dashboards.** Items show only as tabs. There are no splits, cells or root dashboards.
- **No central server.** Sync uses a folder that another tool keeps in step.
- **No API integrations or tokens** in the first version.
- **No two-way sync with Chrome tab groups.** The extension sends a Chrome tab group to the app once. Later changes in Chrome do not follow, and the app does not change Chrome's groups, except when it is asked to open pages there.
- **No full browser.** There are no bookmarks bar, history page, extensions inside the app, or saved passwords. Chrome stays the main browser.
- **No team features.** The app is for one person.

## Open questions

These are not decided yet. Each one is answered before the milestone that needs it.

1. **Name.** "Mirante Pages" and the workspace file `workspace.mirantepages` are working names.
2. **Closing a tab.** This plan says that closing an item's tab removes the item from its tab group, with an Undo bar, as Chrome does with a saved group. The alternative is that closing only unloads the page and keeps the item. Needed by M3.
3. **Priority and Focus.** Mirante gives projects and tasks a priority and has a Focus view. This plan leaves both out. Needed by M2.
4. **Loading.** This plan loads the active tab first and the others a few at a time after it. The alternative is to load each tab only when it is first shown. Needed by M3.
5. **Other browsers.** The extension could also work in Edge, Brave and other Chromium browsers, which need their own host registration. "Open in Chrome" would then be "Open in browser" with a choice. Needed by M4.
6. **Extension delivery.** Publish in the Chrome Web Store, or load it unpacked from the app's folder. Needed by M5.
7. **Import.** Import web page items from a Mirante workspace, or Chrome's saved tab groups or bookmarks. Not needed by any milestone yet.
