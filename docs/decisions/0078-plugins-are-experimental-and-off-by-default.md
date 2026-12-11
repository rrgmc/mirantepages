# 0078. Plugins are experimental, and off by default

- Status: Superseded in part by 0081
- Date: 2026-12-10

## Context

The plugin system of decisions [0067](0067-plugins-are-pages-in-one-item-kind.md) to [0076](0076-miniz-and-qtkeychain.md) is new: its API, its manifest and its sandbox may change once real plugins use them. A user who never asked for plugins should not get their code paths, their profiles or their notices.

## Decision

Plugins are off by default on each computer. A device setting, "Turn on plugins", in a **Plugins** group of Settings marked "Experimental", turns them on. A line under it says that plugins may change, or be removed, in a later version. The setting is not synced, as installs are not.

While plugins are off, the app reads no plugin, makes no plugin profile and serves nothing under the plugin scheme. The `+` menu offers no plugins, the Plugins dialog cannot be opened, and the workspace's plugin list is neither shown in a notice nor written. Items of the `plugin` kind are kept unchanged, and their tabs show "Plugins are turned off in Settings." with **Settings…**.

Turning the setting on or off takes effect at once, without a restart. Removing the "Experimental" mark, or the setting, takes a later decision.

## Alternatives

- **On by default.** Every user would get the plugin system's code paths and notices while its design may still change.
- **Hiding plugin items while plugins are off.** The sidebar and tab groups would differ between computers that share a workspace, and a user would not know why an item is missing.
- **A build option instead of a setting.** Releases would need two builds, and trying plugins would need a different download.
- **A setting that needs a restart.** Simpler to build, but the library already reacts to plugins being installed and uninstalled, and the views already show placeholders, so turning plugins on or off reuses both.

## Consequences

- A user who does not turn plugins on sees no change, except the Settings group.
- Workspaces shared between a computer with plugins on and one with them off work: the second shows placeholders and keeps the items' data.
- The plugin scheme is still registered at start, before `QApplication`, since Qt requires it then.
