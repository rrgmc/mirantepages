# 0068. Plugins are zip files installed on each computer, and the workspace lists them

- Status: Proposed
- Date: 2026-12-10

## Context

The rest of the workspace reaches other computers through the sync tool ([decision 0002](0002-files-in-a-synced-folder.md)). Plugins could travel the same way, but then anyone who can write to the workspace folder, such as a person with access to the sync account, malware on one computer, or a person the folder is shared with, could add or change code that runs on every computer. Elastic Security Labs [describes such an attack on Obsidian](https://www.elastic.co/security-labs/phantom-in-the-vault), whose plugins and their settings sync with a vault.

A computer that lacks a plugin, or has an older one, should still learn so as soon as it opens the workspace.

## Decision

A plugin is one zip file with the extension `.mpplugin`, holding a `manifest.json` and the page's files. The user installs it on each computer. Installing copies the file to `plugins.d` in the [web data folder](../web-views.md), outside every workspace, so a second instance started with `--web-data` has plugins of its own. Installed plugins belong to the computer and serve every workspace.

Sync carries no code. The workspace carries only:

- in each item, the plugin's id, the version of the plugin that last saved it, and its data;
- in `workspace.mirantepages`, a `plugins` list with each plugin's id, name, the newest version used with the workspace, and an optional update address. The app adds an entry when an item of a plugin is first made, raises its version when a newer version runs, never lowers it, and removes an entry only when the user asks.

When a workspace opens, a bar names the plugins in its list that are missing or older on this computer. The list is untrusted data: it holds no code, installs and grants nothing, its names are shown as plain text, and its addresses open only over `https` after their host is shown.

## Alternatives

- **Plugins in the workspace, approved on each computer by a hash of their content.** Plugins would reach every computer by sync, but each computer would need an approval per version, a content hash, states for new, changed and duplicate plugins, and a dialog showing what changed. For plugins one person writes, installing on each computer gives the same safety with far less code.
- **Signed plugins in the workspace.** One trust step per computer for a key instead of one per version, but plugins would still be in the workspace, with a key to keep out of the synced folder and to recover when lost.
- **Installed plugins as folders.** The source folder could change behind the app's back, and a folder is not one thing to carry between computers.
- **No list in the workspace**, learning which plugins are used from the items. A computer would learn of a plugin only when a tab of it opens, and would have no name or update address for a plugin it lacks.

## Consequences

- Nothing written into the workspace folder can make code run.
- Each new version of a plugin is installed by hand on each computer. The workspace's list tells each computer when it is behind.
- `WorkspaceInfo` gains the `plugins` list, kept the way `profiles` is.
