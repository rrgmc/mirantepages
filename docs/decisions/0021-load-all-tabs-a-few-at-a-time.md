# 0021. An opened tab group loads all its tabs, a few at a time

- Status: Accepted
- Date: 2026-12-07

## Context

A tab group can hold twenty pages or more. Loading all at once is slow; loading each only when shown makes every first switch wait.

## Decision

When a tab group opens, its current tab loads at once. The other tabs then load three at a time, in tab order. The number is a device setting.

## Alternatives

- **Load each tab only when it is first shown.** Lighter on memory, but switching tabs waits for the page.
- **A setting to choose between the two.** More to explain and test for little gain.

## Consequences

- Every tab is ready soon after opening, as in Chrome.
- Large tab groups use more memory. The hidden page limit of the [memory policy](../web-views.md#memory-policy) unloads the oldest hidden pages, so staged loading stops before it would pass that limit, and the remaining tabs load when shown.
