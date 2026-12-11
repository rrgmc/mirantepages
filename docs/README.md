# Mirante Pages documentation

Mirante Pages is a personal desktop app that keeps web pages organised by work, and opens them as tabs, as Chrome does. It is a sibling of [Mirante](https://github.com/rrgmc/mirante), built the same way, but without dashboards. Start with the [overview](overview.md).

## Documents

| Document | Contents |
|---|---|
| [Overview](overview.md) | Vision, scope, non-goals, stack and answered questions |
| [Data model](data-model.md) | Entities, fields, files on disk and sync |
| [User interface](ui.md) | Main window, sidebar, open tab groups, tabs, Inbox |
| [Item kinds](item-kinds.md) | Web page, Markdown, Plugin, and how to add a kind |
| [Web views](web-views.md) | Login profiles, memory, page behaviour, plugin pages and their sandbox, opening in the browser |
| [Writing plugins](plugins.md) | For plugin authors: the package, the manifest, versions, the API, debugging folders and packing |
| [Browser extension](browser-extension.md) | The Chrome extension, the native messaging host and the protocol |
| [Architecture](architecture.md) | Source layout, main classes, what is copied from Mirante, build and tests |
| [Roadmap](roadmap.md) | Milestones with acceptance criteria |
| [Bugs in external libraries](external-bugs.md) | Bugs found in Qt and other libraries, their workarounds and when to remove them |
| [Decisions](decisions/README.md) | Records of design decisions and their reasons |
| [Research: plugin system](research/plugin-system.md) | The plugin system's design: plugins as web pages in zip files, installed on each computer, with only a list of the plugins each workspace uses synced. Phases 1 and 2 are built, and off by default. Accepted in decisions 0067 to 0076 and 0078 to 0081; 0080 adds the style kit. |
| [Research: plugin sign-in](research/plugin-sign-in.md) | How a plugin could sign the user in to a service with OAuth: the app runs the sign-in in the system browser, with a loopback redirect and PKCE or the device flow, and keeps the tokens out of the page. Not decided. |

## Glossary

**Workspace.** A folder with a `workspace.mirantepages` file at its top. It holds all the user's data as JSON files, and an external tool, such as Dropbox, iCloud Drive or Syncthing, can sync it between computers.

**Group.** The top level, such as "Personal" or "Work". A group holds projects, has a colour and chooses a default profile.

**Project.** A unit of work inside a group, such as one repository or one client.

**Task.** A piece of work inside a project. A task holds tab groups and has a state: active, done or archived.

**Tab group.** A named, coloured, ordered list of items inside a task, such as "Review MR 13500". Opening a tab group shows each of its items as a tab. It is the same idea as a Chrome tab group, but stored in the workspace.

**Focus tab group.** A tab group outside the hierarchy, filled by hand with items from any tab group. It holds references, so closing one of its tabs removes nothing from the workspace, and its pages stay loaded. See [decision 0056](decisions/0056-focus-tab-groups-of-item-references.md).

**Item.** One entry of a tab group, shown as one tab. Each item has a kind.

**Item kind.** What an item is and how its tab shows it. The kinds are [Web page](item-kinds.md#web-page), [Markdown](item-kinds.md#markdown) and [Plugin](item-kinds.md#plugin).

**Plugin.** A web page in a `.mpplugin` zip file, installed on each computer, that a [plugin item](item-kinds.md#plugin) shows in its tab. Sync carries no plugin code, only the list of the plugins a workspace uses and each item's data. Off by default. See [writing plugins](plugins.md).

**Debugging folder.** A local folder that holds a plugin's files unpacked, used in place of an installed plugin while the plugin is written. It must be outside every workspace folder. See [debugging folders](plugins.md#debugging-folders).

**Style kit.** Two stylesheets the app serves to plugin pages, `/_mirante/theme-1.css` with the app's colours and font and `/_mirante/ui-1.css` with components drawn as the app draws its own, so a plugin can look like the app. See [the style kit](plugins.md#the-style-kit).

**Saved address.** The address a Web page item keeps. Browsing inside the tab does not change it. See [decision 0007](decisions/0007-saved-address-changes-only-on-request.md).

**Temporary tab.** A tab that a page opened, such as a link with `target="_blank"`. It is not an item until the user keeps it.

**Inbox.** A list of items not yet filed into a tab group. The browser extension can send pages there.

**Open tab group.** A tab group whose pages are loaded in the main window. One shows at a time, with a breadcrumb above its tabs; the ones shown before stay open out of sight.

**Profile.** A named set of web logins (cookies and site data), such as "Work" or "Personal". Each group chooses one; a tab group or an item may choose its own. Logins stay on each computer and are never synced.

**Browser extension.** The Chrome extension that sends the current tab, the selected tabs or a Chrome tab group to the app, and opens pages in Chrome for the app, as Chrome tab groups when asked.

**Native messaging host.** A small program, `mirantepages-host`, that Chrome starts for the extension. It relays messages between the extension and the running app.
