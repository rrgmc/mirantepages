# Mirante Pages documentation

Mirante Pages is a personal desktop app that keeps web pages organised by work, and opens them as tabs, as Chrome does. It is a sibling of [Mirante](https://github.com/rrgmc/mirante), built the same way, but without dashboards. Start with the [overview](overview.md).

The name "Mirante Pages" is a working name. See [open questions](overview.md#open-questions).

## Documents

| Document | Contents |
|---|---|
| [Overview](overview.md) | Vision, scope, non-goals, stack and open questions |
| [Data model](data-model.md) | Entities, fields, files on disk and sync |
| [User interface](ui.md) | Main window, sidebar, open tab groups, tabs, Inbox |
| [Item kinds](item-kinds.md) | Web page, Markdown, and how to add a kind |
| [Web views](web-views.md) | Login profiles, memory, page behaviour, opening in Chrome |
| [Browser extension](browser-extension.md) | The Chrome extension, the native messaging host and the protocol |
| [Architecture](architecture.md) | Source layout, main classes, what is copied from Mirante, build and tests |
| [Roadmap](roadmap.md) | Milestones with acceptance criteria |
| [Decisions](decisions/README.md) | Records of design decisions and their reasons |

## Glossary

**Workspace.** A folder with a `workspace.mirantepages` file at its top. It holds all the user's data as JSON files, and an external tool, such as Dropbox, iCloud Drive or Syncthing, can sync it between computers.

**Group.** The top level, such as "Personal" or "Work". A group holds projects, has a colour and chooses a default profile.

**Project.** A unit of work inside a group, such as one repository or one client.

**Task.** A piece of work inside a project. A task holds tab groups and has a state: active, done or archived.

**Tab group.** A named, coloured, ordered list of items inside a task, such as "Review MR 13500". Opening a tab group shows each of its items as a tab. It is the same idea as a Chrome tab group, but stored in the workspace.

**Item.** One entry of a tab group, shown as one tab. Each item has a kind.

**Item kind.** What an item is and how its tab shows it. The first kinds are [Web page](item-kinds.md#web-page) and [Markdown](item-kinds.md#markdown).

**Saved address.** The address a Web page item keeps. Browsing inside the tab does not change it. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).

**Temporary tab.** A tab that a page opened, such as a link with `target="_blank"`. It is not an item until the user keeps it.

**Inbox.** A list of items not yet filed into a tab group. The browser extension can send pages there.

**Open tab group.** A tab group shown in the main window, as one tab of the top tab bar. Several can be open at once.

**Profile.** A named set of web logins (cookies and site data), such as "Work" or "Personal". Each group chooses one; a tab group or an item may choose its own. Logins stay on each computer and are never synced.

**Browser extension.** The Chrome extension that sends the current tab, the selected tabs or a Chrome tab group to the app, and opens pages in Chrome for the app.

**Native messaging host.** A small program, `mirantepages-host`, that Chrome starts for the extension. It relays messages between the extension and the running app.
