# 0111. The settings window has tabs

- Status: Accepted
- Date: 2026-12-25

## Context

Settings showed every option in one column: eight rows without a heading, then the sections Window, Browser extension and Plugins. Each new option made the window taller, and related options were apart: the size of Markdown text was far from the appearance, for example. The user found it confusing.

## Decision

Settings has six tabs: **General** (the hotkey, the tray, starting at sign-in, updates), **Appearance**, **Pages** (loading and unloading), **Downloads**, **Extension** and **Plugins**. As before, the last two show only when the window has what they need.

The dialog opens on General, except from **Settings…** in the tab of a plugin item, which opens on Plugins, since that button is there to turn plugins on. OK and Cancel are under the tabs and apply to all of them.

The focus starts on the tab bar. The first field is the global hotkey, which would take the next key pressed as the new hotkey.

## Alternatives

- **One column with more headings.** Related options would be together, but the window would be taller still.
- **A list of sections at the side.** It suits many sections, but six fit in a row of tabs, which the [item dialog](0088-advanced-settings-on-their-own-tab.md) already uses.
- **Opening on the tab last used.** Which options show first would then change from one time to the next.

## Consequences

- The window is shorter, and a new option makes only its tab longer.
- An option on another tab takes one more click.
- The window is as tall as its longest tab, so it does not change size between tabs.
