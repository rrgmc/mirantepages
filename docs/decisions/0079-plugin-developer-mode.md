# 0079. Debugging folders need plugin developer mode

- Status: Proposed
- Date: 2026-12-11

## Context

A [debugging folder](../plugins.md#debugging-folders) runs a plugin from a local folder, read again at each load, in place of an installed plugin of its id, and its tab offers **Inspect**, the page's developer tools. Developer tools on a plugin page can call the plugin's whole API, `secrets` included, and run any code there. Until now any user with plugins turned on could add a debugging folder from the Plugins dialog, with nothing saying it is for writing plugins. When the Windows checks of milestone M7 ran, the user asked for these tools to be off by default, behind a setting for development, as Chrome keeps "Load unpacked" behind its Developer mode.

## Decision

A device setting, "Plugin developer mode", under "Turn on plugins" in the **Plugins** group of Settings, is off by default. It is kept on each computer, as the list of debugging folders is, and takes effect at once, on OK.

While it is off:

- The Plugins dialog hides **Add Debugging Folder…**, **Remove Debugging Folder** and **Pack…**, and lists no debugging folder.
- The library reads no debugging folder. A plugin that is installed runs as installed, also when a debugging folder of its id is in the list; a plugin only in a debugging folder is not installed, and its tabs say so.
- So no tab offers **Inspect**, and no console message of a plugin page goes to the log.
- The list of debugging folders is kept, so turning developer mode on again brings them back.

The box is enabled only while "Turn on plugins" is checked.

## Alternatives

- **A setting for Inspect only.** Debugging folders would still run unpacked code chosen in a file dialog, without the user saying they write plugins.
- **Hiding the buttons but running the folders already added.** The folders would keep winning over installed plugins with nothing in the dialog to show or remove them.
- **A command-line option or an environment variable.** Plugin authors would have to start the app in a special way, and the release builds would hide the tools from them.

## Consequences

- A user who only installs plugins sees no debugging tools.
- Plugin authors turn the box on once per computer.
- A computer that had debugging folders before this change runs its installed plugins until developer mode is turned on.
