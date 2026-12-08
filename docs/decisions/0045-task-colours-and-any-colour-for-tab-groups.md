# 0045. Tasks have an optional colour, and tab groups may have any colour

- Status: Proposed
- Date: 2026-12-08

## Context

Groups had a colour, and tab groups one of Chrome's nine tab group colours. Tasks had none, so a task could not be told apart from the others in its project at a glance, in the sidebar or in the breadcrumb. The group colour chooser already offered "Other…" with a colour picker; the tab group chooser offered only Chrome's nine.

Chrome's extension API takes only those nine names for a tab group's colour.

## Decision

**Tasks.** A task has an optional `colour`, `"#rrggbb"`, written only when set. The task dialog chooses it with the group's colour chooser, which offers None first, then the palette, a swatch for a colour outside it, and "Other…".

- A task with a colour shows a small rounded square in it, in the sidebar in place of the task's dot, and in the breadcrumb before the task's title. A tab group's colour is a dot, so the two read differently side by side.
- A task without a colour keeps Mirante's faint blue dot in the sidebar, and no icon in the breadcrumb.

**Tab groups.** A tab group's `colour` is one of Chrome's names, as before, or any `"#rrggbb"` colour. Its chooser adds a swatch for such a colour and "Other…", as the group's has.

- The app shows a `"#rrggbb"` colour as it is, in light and dark modes.
- When the app opens a tab group in Chrome, it sends the Chrome colour of the nearest hue. A colour with little saturation, or a very dark one, becomes grey.
- The extension's picker shows a `"#rrggbb"` colour as it is, as it already did for groups.

## Alternatives

- **A Chrome colour name for tasks.** Tasks never go to Chrome, so the limit would serve nothing.
- **Only Chrome's colours for tab groups.** Kept them in step with Chrome, but the request was a colour picker everywhere a colour is chosen.
- **A square for tasks always**, in the faint blue when the task has no colour. Projects already have that square, so the two levels would look the same.

## Consequences

- An older app keeps a task's `colour` as an unknown field, and shows a tab group's `"#rrggbb"` colour as grey; both are kept when it writes the file.
- A tab group opened in Chrome may show a slightly different colour than in the app.
