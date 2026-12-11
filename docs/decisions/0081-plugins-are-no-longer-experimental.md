# 0081. Plugins are no longer experimental, and stay off by default

- Status: Accepted
- Date: 2026-12-11

## Context

[Decision 0078](0078-plugins-are-experimental-and-off-by-default.md) marked plugins "Experimental" in Settings, with a line saying that they may change, or be removed, in a later version, and left removing that mark to a later decision. Phases 1 and 2 are built and released: pages, data, `fetch`, secrets, debugging folders, packing and plugin developer mode ([decision 0079](0079-plugin-developer-mode.md)). The user decided that plugins are ready to be used without the warning.

## Decision

Plugins are a supported part of the app. The **Plugins** group of Settings has no "Experimental" mark, and its tooltip no longer says that plugins may change or be removed. [Writing plugins](../plugins.md) no longer calls the API experimental. A change that would break existing plugins comes with a new `apiVersion` or `manifestVersion`.

Everything else of decision 0078 holds. Plugins stay off by default on each computer, behind "Turn on plugins". While they are off, the app reads no plugin, makes no plugin profile and shows no plugin notice, and plugin items show "Plugins are turned off in Settings."

## Alternatives

- **On by default.** Plugins would work without a visit to Settings, but every user would get the plugin system's code paths and notices, though most never install a plugin.
- **No setting at all.** Simpler code, but the same cost as on by default, with no way to turn plugins off.
- **Keeping the mark.** It tells authors and users that the API may break, which is no longer meant.

## Consequences

- People who use plugins see no warning that they may be removed.
- A change that would break existing plugins needs a new `apiVersion` or `manifestVersion`, not only a release note.
- Decision 0078's status becomes "Superseded in part by 0081".
