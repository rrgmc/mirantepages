# 0022. Mirante's look, through its `AppStyle`

- Status: Accepted
- Date: 2026-12-07

## Context

The user likes how Mirante looks, which differs from a usual Qt 6 app. Mirante gets that look from `AppStyle`, a `QProxyStyle` around the platform style (Mirante decisions [0041](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0041-own-look-for-tabs-and-tool-buttons.md) and [0065](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0065-current-tab-in-the-highlight-colour.md)), from its sidebar delegate, from light tints of group colours, from line icons, and on macOS from dialogs attached to their window.

## Decision

Copy these from Mirante and use them as they are: `AppStyle`, the sidebar's drawing, the tint and colour rules, the icon style and `AttachedDialogs`. Tabs and tool buttons are flat rounded fills, the current tab takes the highlight colour, and other controls keep the platform look. The rules are in [the user interface](../ui.md#look).

## Alternatives

- **The platform style alone.** On macOS it frames tool buttons and fills the current tab with the accent colour, which looks out of place.
- **Style sheets.** They replace the platform drawing of a control completely and need colours written out for light and dark modes. Mirante tried and rejected them for the same reasons.
- **A theme of its own.** More work, and the two apps would look unrelated.

## Consequences

- Mirante Pages and Mirante look like one family, and look the same on every platform.
- Fixes to Mirante's look must be copied by hand.
- The look comes in M1, so every later screen is built on it.
