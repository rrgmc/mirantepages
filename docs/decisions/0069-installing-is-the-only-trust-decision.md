# 0069. Installing a plugin is the only trust decision

- Status: Proposed
- Date: 2026-12-10

## Context

A plugin's manifest asks for network hosts and permissions, such as `fetch` and `secrets`. With plugins installed by hand on each computer ([decision 0068](0068-plugins-installed-on-each-computer.md)), no code arrives without the user's action. Plugins are written by the user, not by others.

## Decision

Installing a plugin is the only trust decision. The install dialog shows the plugin's name, id, version, update address, hosts and permissions, and installing grants everything the manifest asks for. There is no approval step after installing, and no grant is stored.

The app does not check for new versions over the network. The manifest's optional `updateUrl` is only opened in the browser when the user chooses **Get New Version**.

## Alternatives

- **An approval per version on each computer.** Needed only when code can arrive by sync, which decision 0068 rules out.
- **Choosing a part of the hosts and permissions at install.** The app would store grants per plugin and reconcile them on each update, for plugins the user writes.
- **An automatic check for new versions.** The app would fetch `updateUrl` on a schedule, need a format for the latest version, and decide whether to download it, which brings back code arriving without the user's action. The workspace's plugin list already tells a computer when it is behind.

## Consequences

- Installing and updating are one dialog each, with nothing to approve later.
- An update that asks for more is shown before it is installed: the dialog marks the hosts and permissions it adds.
- The sandbox ([decision 0071](0071-a-sandboxed-profile-per-plugin.md)) guards against a plugin's mistakes, not against a plugin written to do harm. Only installing guards against that.
