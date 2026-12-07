# 0018. The extension is loaded unpacked from the app's folder

- Status: Accepted
- Date: 2026-12-07

## Decision

The app's packages carry the built extension. The user loads it once with **Load unpacked** at `chrome://extensions`. The extension's manifest has a fixed `key`, so its id is the same everywhere and the host manifest can name it.

## Alternatives

- **The Chrome Web Store.** Automatic updates and no developer mode, but a developer account, store review, and a second extension id.

## Consequences

- The extension updates with the app, since Chrome loads it from the app's folder.
- Developer mode must stay on, and Chrome may remind the user about it.
- Moving the app means loading the extension again.
