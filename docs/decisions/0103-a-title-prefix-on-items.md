# 0103. An item's title can have a prefix of its own

- Status: Proposed
- Date: 2026-12-21

## Context

The user marks the state of pages by putting a word in front of their titles, such as "REVIEW" or "TESTING". Typing it into the title renames the item, which clears `titleFromPage`, so the title stops following the page: a merge request that changes its name, or a ticket whose number shows in its title, keeps the old text until the user renames it again.

## Decision

An item has an optional `titlePrefix` field, written only when set, in its task's file. The item dialog has a **Title prefix** row under the title. The app shows the prefix, a space and the title wherever it shows an item's title: the tab, the sidebar, the switcher, the Inbox, Favorites, Recent, the Trash and the duplicates window. The switcher finds items by their prefix too.

Changing the prefix leaves the title and `titleFromPage` alone, so a title that follows the page goes on following it. The prefix is text as typed, trimmed; the app adds no punctuation, so "REVIEW:" or "[REVIEW]" show as typed. Changing it counts as a change of the item for [Recent](0084-recent-changed-and-opened-items.md). Duplicate copies it, as it copies the title.

## Alternatives

- **Tags or labels drawn as chips.** They would need a place in every view that draws titles, and a list of tags to choose from. A prefix is text, so every view, the switcher's search and a tab's tooltip show it as they show the title.
- **Keep `titleFromPage` when a rename keeps the page's title as its end.** It guesses what the user meant, and breaks when the page's title changes in the middle.
- **A fixed separator, such as "REVIEW · title".** The user already writes prefixes in a style of their own; a separator they did not choose would be in the way.

## Consequences

- No migration: older versions of the app keep the field as an unknown field, and show the title without the prefix.
- Opening a tab group in Chrome does not carry the prefix; Chrome shows the page's own title.
