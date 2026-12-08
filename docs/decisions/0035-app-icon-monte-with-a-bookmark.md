# 0035. The app icon is Mirante's "Monte" with a bookmark, in teal

- Status: Proposed
- Date: 2026-12-08

## Context

The app icon was a white bookmark on a blue rounded square, drawn by `tools/make-icons.mjs`. The user wants an icon close to Mirante's, which is "Monte" (Mirante decision [0097](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0097-app-icon-monte.md)): the letter M drawn as two white peaks, an amber sun above the valley between them, and a light ground across the bottom, on a blue rounded square.

## Decision

The icon is Monte with two changes. An amber bookmark hangs from the top edge where Mirante has its sun, and the colours are teal instead of blue.

- Rounded square with a teal gradient from `#14b8a6` to `#0f766e`. The M is white, the bookmark `#fbbf24`, the ground `#5eead4`.
- `resources/app/mirantepages.svg` is the source. `tools/make-icons.mjs` renders it with `rsvg-convert` into the extension's icons, the window icon's PNG files, the `.ico` and the `.icns`, the last on the macOS icon grid as Mirante does.
- The macOS menu bar icon, `resources/app/icons/mirantepages-tray.svg`, is a template image of the M, the bookmark and the edge of the ground, drawn as Mirante's. It replaces the bookmark of [decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md).
- The extension uses the same icon as the app.

## Alternatives

- **Monte in Mirante's blue, with the bookmark.** The two apps would look alike in the Dock and the taskbar.
- **Monte in indigo.** Close to blue at small sizes.
- **Monte drawn on a white page with a folded corner.** It says "pages", but at 16 pixels the M is too thin to read.
- **Keep drawing the icon in Node without other tools.** Curves and round strokes would need a small rasteriser in the tool. An SVG source is easier to change and matches Mirante.

## Consequences

- The thick white M stays readable from 16 pixels up, and the bookmark keeps the old icon's idea.
- Teal tells Mirante Pages apart from Mirante, which is blue.
- Running `tools/make-icons.mjs` needs `rsvg-convert`. The build does not run it.
