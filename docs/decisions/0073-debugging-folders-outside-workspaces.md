# 0073. Debugging folders, outside every workspace, are the only unpacked plugins

- Status: Proposed
- Date: 2026-12-10

## Context

Packing and installing after each change is slow while writing a plugin. Chrome's "Load unpacked" lets an extension run from a folder for this. A folder inside a workspace, though, could be changed by sync, which [decision 0068](0068-plugins-installed-on-each-computer.md) rules out for code.

## Decision

A device setting lists debugging folders, each with a `manifest.json` at its top. A plugin from such a folder is read again at each page load and Reload, with the same rules and limits as an archive, and is the only kind of plugin with Inspect and with its console messages in the app's log. It replaces an installed plugin of the same id on that computer, and the Plugins dialog marks it **Debugging**. Two debugging folders with one id are a duplicate, and neither runs.

A debugging folder must be outside every workspace the app knows: the open one and those in the recent list. The app compares canonical paths, which resolve symbolic links and `..`, when the folder is added, when a workspace opens, and before each page load. A folder that fails does not run.

**Pack…** writes a debugging folder into a `.mpplugin` file the user chooses, with entries sorted, deflated and stamped with a fixed time, so packing the same files twice gives the same bytes.

## Alternatives

- **No unpacked plugins.** Every change would need Pack and Install.
- **Installed plugins as folders.** Decision 0068 rejects it: the source could change behind the app's back.
- **Warning about a folder inside a workspace instead of refusing it.** The warning could be dismissed, and the folder would then run code that sync can change.

## Consequences

- Writing a plugin is edit and reload.
- A debugging folder inside a synced folder that is not a workspace cannot be detected. The guide for plugin authors says so.
