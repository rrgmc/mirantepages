# 0110. The window colour has presets of its own

- Status: Accepted
- Date: 2026-12-25

## Context

[Decision 0109](0109-a-colour-for-the-window-frame.md) gave the window's frame a colour, and Settings offered the group colours for it. Those are medium, saturated colours, made for dots and pills. Over the whole sidebar and toolbar they are too bright.

## Decision

- Settings offers `framecolour::presets()`: eight soft colours, and three muted dark ones that suit the dark appearance. "Other…" still takes any colour, and a colour chosen earlier stays.
- The toolbar's search field takes a shade of the window colour, a step towards its text colour, instead of the system's look.

## Alternatives

- **Soften whatever colour is chosen.** The window would not show the colour the user picked with "Other…".
- **Change the group colours.** They are Mirante's, so both apps give a group the same colour.

## Consequences

- `ColourChooser` takes its palette as an argument, the group colours by default.
- `AppStyle` draws a line edit that is part of the frame.
