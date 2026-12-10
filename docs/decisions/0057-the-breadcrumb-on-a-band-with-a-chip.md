# 0057. The breadcrumb on a band, with a chip on the shown tab group

- Status: Proposed
- Date: 2026-12-10

## Context

The breadcrumb of [decision 0038](0038-one-shown-tab-group-with-a-breadcrumb.md) already set the shown tab group apart by weight and colour: larger text, muted places above it, and a bold name. Since [decision 0055](0055-a-toolbar-across-the-top-of-the-window.md) added a toolbar, the breadcrumb sits right under it. Both were rows of flat buttons on the window colour, so the breadcrumb read as a second toolbar row. The tint of the tab group's group colour started only at the item tab strip below it.

## Decision

- The breadcrumb's row sits on a band of the group's colour, 20% mixed into the window colour, as the item tab strip's tint is at 12%. The breadcrumb becomes the top of the tab group's header, and the edge of the band divides it from the toolbar.
- The tab group's name sits on a pill of its own colour: a light fill and a thin edge in a stronger tint, as the sidebar draws its group headings. The strengths are shared in `tints::pillFillStrength` and `tints::pillEdgeStrength`.
- A focus tab group's band and pill are both in its own colour, as its item tab strip's tint is.
- The Inbox and the Trash have no band and no pill.

## Alternatives

- **A bar of the tab group's colour at the left edge of the row.** The quietest choice, but it marks the row more than it separates it from the toolbar.
- **An icon before each level.** It helps to tell the levels apart, but does not separate the row from the toolbar.
- **The band alone, or the pill alone.** The band separates the row; the pill makes the shown place stand out in it. Each does one of the two.
- **The same 12% tint as the item tab strip.** The breadcrumb and the tab strip would read as one row, and the strip's current tab less clearly.

## Consequences

- The toolbar, the breadcrumb and the item tab strip read as separate rows, and the group's colour shows from the top of the page area.
- The shown tab group's colour now shows in a pill as well as in its dot.
- The pill is painted by `Breadcrumb` behind the button of the shown place. The button's own fill, when the mouse is over it, is drawn on top of the pill.
