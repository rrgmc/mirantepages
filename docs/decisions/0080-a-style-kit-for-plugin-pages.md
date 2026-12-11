# 0080. The app serves an optional style kit to plugin pages

- Status: Proposed
- Date: 2026-12-11

## Context

A plugin is a web page ([decision 0067](0067-plugins-are-pages-in-one-item-kind.md)), so its author draws all of it in HTML and CSS. Each author picks colours, fonts and spacing of their own. Many will copy a framework's defaults or draw something quick, so plugin tabs will look unlike each other and unlike the rest of the app, which takes its look from Mirante ([decision 0022](0022-mirante-look.md)).

A page also cannot match the app's light or dark appearance on its own. Every colour of the app comes from its palette, and the Appearance setting can make the app dark in a light system ([decision 0043](0043-appearance-setting.md)), but a web page only sees what Qt WebEngine reports, which may not follow that setting.

Most plugins will show the same few things: a list of entries from a service, a toolbar with a few actions, and the states around them, such as loading, empty, failed, or "connect your account" before a token is kept in [secrets](../plugins.md#secrets).

## Decision

The app serves two stylesheets under `/_mirante/`, which archives cannot use, next to `api.js`. A plugin page may load either, both or none.

- **`/_mirante/theme-1.css`: tokens.** CSS custom properties, generated from the app's palette and font each time the page asks for the file: the window, base, text, secondary text, button, highlight and link colours; mixed colours the app's own controls use, such as the hover fill, the sidebar grey, separators and the warning bar's amber; the font family and size; the corner radius and spacing steps. It also sets `color-scheme`, so the page's scroll bars and form controls follow the app. When the app's palette changes, the page is told with a `themeChanged` event, and `api.js` loads the file again, so a page that has called `mirante.connect()` follows a change of appearance without reloading.
- **`/_mirante/ui-1.css`: components.** Classes, all starting with `mp-`, that draw what the app's own widgets draw, built only on the tokens: the page body, a toolbar and its flat tool buttons, push buttons, fields, list rows as the sidebar draws them, a selected row in the highlight colour, chips in a colour, tinted bands, a warning bar, and centred states for loading, empty and failed views. Classes, rather than styles on bare elements, so the kit never fights a framework's own styles.

The number in each name is the kit's version. A change that would break pages written for it gets a new name, such as `ui-2.css`, and the app keeps serving the old one.

The example plugin, `hello`, uses the kit, and [writing plugins](../plugins.md#the-style-kit) describes it, so a new plugin starts from it.

An SVG sprite of the app's line icons, at `/_mirante/icons.svg`, may come later, when a plugin needs one.

## Alternatives

- **No kit.** Every plugin looks different, and none follows the Appearance setting.
- **A kit authors copy into their archive.** No code in the app, but copies never get fixes, cannot read the app's palette, and are not told of a change of appearance.
- **Styles on bare elements**, such as `button` and `ul`, as classless CSS libraries do. Less markup, but they change every page that loads them, including the parts drawn by a framework.
- **Web components in JavaScript**, such as `<mp-list>`. More can be built in, but each component is code to keep working in every framework, and the page needs JavaScript to draw anything.
- **Pixel-exact copies of the Qt controls.** HTML cannot draw the platform's own controls. The kit aims for the same colours, font, corner radius and spacing, as decision 0022 does for Mirante.

## Consequences

- A plugin that uses the kit looks like the app, in light and dark, with no colours of its own.
- A plugin that uses neither file looks as it did before.
- The token names and the classes are part of the plugin API: they change only under a new file name.
- A page that does not call `mirante.connect()` follows a change of appearance only when it loads again.
- The kit is small on purpose. Each new component is something to keep working on three platforms.
