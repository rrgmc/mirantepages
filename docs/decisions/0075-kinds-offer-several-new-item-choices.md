# 0075. An item kind can offer several entries for new items

- Status: Proposed
- Date: 2026-12-10

## Context

The `+` menu and the new-item dialogs offer one entry per item kind, made from the kind's name and `newConfig()`. The one `plugin` kind ([decision 0067](0067-plugins-are-pages-in-one-item-kind.md)) needs one entry per installed plugin, each with the plugin's name, icon and config.

## Decision

`ItemKind` gains `newItemChoices()`, which returns the entries the kind adds for new items, each with a name, an icon, a config and a title. The default returns one entry from `name()`, the line icon, `newConfig()` and `defaultTitle()`, so Web page and Markdown keep their single entry. A kind that returns none is not offered.

The three `+` menus that name New Web Page and New Markdown Note today, in the toolbar, on the tab group's `+` button and on the empty tab strip, are built from every kind's choices by one shared filler. Focus tab groups' `+` keeps offering only web pages and notes, which are the kinds a new focus item can be.

An overload `registerKinds(registry, plugins)` registers the `plugin` kind after Markdown. `registerKinds(registry)` stays, and calls it with empty services, so its callers in tests need no change.

## Alternatives

- **A separate menu section for plugins**, built by the window from the plugin library. The menus would know about plugins, which the kind registry exists to avoid.
- **A kind per plugin, registered at run time.** Plugins come and go as they are installed, and the registry would change while items of a kind are open.

## Consequences

- A kind decides how it appears in the `+` menu, which other general kinds can use later.
- The `plugin` kind's entries follow the plugins that run on this computer.
