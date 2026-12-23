# Mirante Pages

A desktop app that keeps web pages organised by group, project, task and tab group, and opens them as tabs, with a Chrome extension to send pages to it and to open them in the browser.

If you keep dozens of Chrome tabs and tab groups open because each belongs to something you are still working on, Mirante Pages gives those pages a home. File them under the task they belong to, close them in Chrome, and open the whole set again, in the app or in Chrome, when you come back to the task.

See what it does at [rrgmc.github.io/mirantepages](https://rrgmc.github.io/mirantepages/).

It runs on macOS, Windows and Linux. Your pages are kept as JSON files in a folder of your choice, so a sync tool such as Dropbox, iCloud Drive or Syncthing can share them between computers.

![Mirante Pages with the sidebar of groups, projects, tasks and tab groups on the left, and a tab group's pages open as tabs on the right](docs/images/main-window.png)

<details>
<summary>In dark mode</summary>

![Mirante Pages in dark mode](docs/images/main-window-dark.png)

</details>

## Installation

Download the package for your system from the [releases](https://github.com/rrgmc/mirantepages/releases).

| System | Package | Installing |
|---|---|---|
| macOS 13 or newer | `mirantepages-<version>-macos.dmg` | Open it and drag Mirante Pages to Applications. |
| Windows 10 or 11, 64-bit | `mirantepages-<version>-win64.exe` | Run the setup. The setup is not signed, so Windows SmartScreen warns about it: choose More info, then Run anyway. |
| Ubuntu 24.04 | `mirantepages_<version>_amd64.deb` | Run `sudo apt install ./mirantepages_<version>_amd64.deb`. The app is installed in `/opt/mirantepages`. |

## Installing the Chrome extension

The extension sends pages from Chrome to the app, and opens the app's pages in Chrome. It is not in the Chrome Web Store: the app carries it, and you load it once.

1. In Mirante Pages, open Settings, then **Install the Extension…**. It shows the extension's folder.
2. In Chrome, open `chrome://extensions` and turn on **Developer mode**.
3. Choose **Load unpacked** and pick that folder.

Chrome loads the extension from the app's folder each time it starts, so updating the app updates the extension. On macOS, move the app to Applications before you load the extension. If you move the app later, load the extension again.

The app registers the helper that Chrome uses to reach it when it starts. Settings shows whether the helper is registered and the extension is connected.

## First steps

1. **Make a workspace.** Choose File > New Workspace…, pick an empty folder, for example one inside your Dropbox or iCloud Drive, and give it a name. The app starts with the read-only sample workspace until you do.
2. **Organise.** The sidebar holds groups, such as "Work", projects inside them, tasks inside projects, and tab groups inside tasks. Use the `+` button above the sidebar, or the context menus, to make them.
3. **Add pages.** Open a tab group by clicking it. Each of its pages is a tab. Press `Ctrl+T` (`Cmd+T` on macOS) for a new page, or paste or drop an address on the tab strip. A tab group can also hold Markdown notes.
4. **Send pages from Chrome.** Click the extension's button to send the current tab, the selected tabs or a whole Chrome tab group to a tab group, or to the Inbox to file later.
5. **Find anything.** Press `Ctrl+K` (`Cmd+K`) and type part of a tab group's name or a page's title or address.
6. **Open in Chrome.** Open in Browser opens a page, or a whole tab group as a Chrome tab group.

Browsing inside a tab does not change the page's saved address. When you browse away, Save this page keeps the new address, and Back to saved returns to it.

## Syncing between computers

Point each computer to the same synced folder. Changes made on one computer appear on the others when the sync tool copies the files. If two computers change the same file at once, the app shows the conflict copy and lets you choose.

Web logins are not synced. They stay on each computer, in login profiles that you manage under Profiles > Manage Profiles….

## Documentation

- [Building from source](BUILDING.md)
- [Design documents](docs/README.md)
- [Changes in each version](CHANGELOG.md)

Found a problem, or miss something? [Open an issue](https://github.com/rrgmc/mirantepages/issues). For a vulnerability, follow the [security policy](SECURITY.md) instead.

## License

MIT. See [LICENSE](LICENSE).

## Author

Rangel Reale <realerangel@gmail.com>
