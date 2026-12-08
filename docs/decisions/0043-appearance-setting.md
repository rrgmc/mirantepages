# 0043. Settings can choose a light or dark appearance

- Status: Proposed
- Date: 2026-12-08

## Context

Mirante Pages followed the system's light or dark mode, with no way to choose. Every colour is taken from the palette or mixed into it ([decision 0022](0022-mirante-look.md)), so the look already works in both. Qt 6.8 added `QStyleHints::setColorScheme()`, which asks the platform for a light or dark palette for this app only.

## Decision

Settings, in its Window section, has **Appearance**: "Same as the system" (the default), "Light" or "Dark". It is a setting of this computer, kept in `DeviceSettings` under `window/appearance` as `light` or `dark`, with no key for the system's.

- The app applies it at start, before any window shows, and again when Settings closes with OK.
- It calls `QGuiApplication::styleHints()->setColorScheme()`. `Qt::ColorScheme::Unknown` follows the system again.
- Where a platform cannot override its colour scheme, the choice has no effect, and the app follows the system.

## Alternatives

- **A theme of its own**, with colours written out for light and dark. Rejected in decision 0022: more work, and the app would no longer match the platform.
- **No choice.** The system's mode applies to every app at once; some people want one app dark in a light system, or the reverse.

## Consequences

- People can choose light or dark for Mirante Pages alone.
- Every colour must keep coming from the palette, as it does now, so a change of appearance shows everywhere at once.
- Web pages pick their own light or dark style from what Qt WebEngine reports, which may not follow the choice.
