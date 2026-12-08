# 0006. Several open tab groups, as top tabs

- Status: Superseded by 0038
- Date: 2026-12-07

## Context

Work often moves between two or three tab groups. Reloading every page on each switch would be slow.

## Decision

Each open tab group is a tab in the main window's top tab bar, with its items as a second row of tabs. A top tab can be moved to its own window.

## Alternatives

- **One tab group at a time.** Simplest, but switching reloads pages.
- **One window per tab group.** Like Chrome windows, but many windows are harder to manage than tabs.

## Consequences

- Memory grows with open pages, so the hidden page limit matters.
- Open tab groups are device settings, restored at start.
