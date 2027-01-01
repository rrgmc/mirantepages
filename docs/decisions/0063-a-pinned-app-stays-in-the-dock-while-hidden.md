# 0063. An app kept in the Dock stays there while hidden

- Status: Superseded by 0116
- Date: 2026-12-10
- Amends: [0034](0034-tray-global-hotkey-and-start-at-sign-in.md), its sentence "While hidden, the app leaves the Dock"

## Context

On macOS, the app leaves the Dock while it is hidden to the tray ([decision 0034](0034-tray-global-hotkey-and-start-at-sign-in.md)). It does this by becoming an accessory app, which has no Dock icon and no menu bar. A user who keeps the app in the Dock still sees its icon, but the dot that shows a running app goes away, so the Dock says the app is not running. macOS cannot show the dot for an accessory app.

macOS has no API that says whether the Dock keeps an app. Chromium (`chrome/browser/mac/dock.mm`) and Firefox (`isAppInDock` in `nsIMacDockSupport`) read the Dock's preferences for this.

## Decision

- **Kept in the Dock, the app stays a regular app while hidden.** It hides as Command-H hides it, so the Dock keeps its dot. The Dock, Command-Tab and the tray bring the window back.
- **Not kept in the Dock, the app leaves the Dock while hidden,** as before.
- **The app checks each time it hides,** so keeping it in the Dock or removing it while the app runs counts at the next hide. It reads the key `persistent-apps` of the Dock's preferences, `com.apple.dock`. An entry keeps the app only when both its bundle identifier and its bundle path are the app's.

## Alternatives

- **A setting, "Keep in the Dock while hidden".** It works without reading the Dock's preferences, but the user would have to set what the Dock already knows.
- **Always stay in the Dock while hidden.** A user who does not keep the app in the Dock would have an icon there for an app that looks closed.
- **Match on the bundle identifier only.** A development build has the release build's identifier, so it would stay in the Dock when only the release build is kept there.
- **Match on the bundle path only,** as Chromium does. Checking the identifier as well costs nothing and rules out another app installed at that path.

## Consequences

- `persistent-apps` is not documented. If a later macOS changes it, nothing matches and the app leaves the Dock while hidden, as before this decision.
- A moved app no longer matches until the Dock writes its new path, which it does when it next resolves the entry. Until then it leaves the Dock while hidden.
- Hidden in the Dock, the app is in the Command-Tab switcher, and Command-Tab to it brings the window back.
- A user who removes the app from the Dock while it is hidden there sees it as a running app that is not kept, until it is shown and hidden again.
