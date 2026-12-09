# Update check: manual checks

The checks by hand of [decision 0052](../decisions/0052-check-for-updates-with-personal-ai-shared.md) and [updates](../ui.md#updates). Tests cover the rules with manifests in a temporary folder; these check the real window, GitHub and a release.

Use a scratch settings file, so the real last check and skipped version stay as they are: start the app with `--settings <scratch folder>/settings.ini`, and for the manifest of your own set `MIRANTEPAGES_UPDATE_MANIFEST` to a `file://` address of an `update.json` with a higher `version`, as the release attaches it.

## In the app

- [ ] With a manifest of your own for a higher version, the update bar shows about ten seconds after start, on a light tint, not amber, in light and dark appearance.
- [ ] Download opens the package for this system in the browser: the `.exe` on Windows, the `.dmg` on macOS, the `.deb` on Linux. What's New opens the release page.
- [ ] Without an asset for this system in the manifest, Download opens the release page and What's New is not shown.
- [ ] Skip This Version hides the bar; after the 24 hours (remove `updates/lastCheck` from the settings file) the next start says nothing. Help > Check for Updates… shows it again.
- [ ] The close button hides the bar; a restart within 24 hours does not show it again.
- [ ] With "Check for a newer version once a day" off in Settings, no bar shows at start, and Help > Check for Updates… still checks.
- [ ] Help > Check for Updates… with the manifest of the running version says it is the newest version; with `MIRANTEPAGES_UPDATE_MANIFEST` naming a missing file it says it could not find out.
- [ ] On macOS, Check for Updates… is in the Mirante Pages menu, after About.
- [ ] Without `MIRANTEPAGES_UPDATE_MANIFEST`, after a new start with an empty settings file, the app reads the latest release's `update.json` from GitHub (the log shows no `shared.update_check` warning; `updates/lastCheck` is set).

## In a release

- [ ] The draft release of the next tag carries `update.json` with the three packages: `windows-x86_64`, `macos-universal` and `linux-x86_64`, whose `sha256` and `size` match the files (`gh release download <tag> -p update.json -O -`).
- [ ] Once that release is published, an older installed version shows the update bar for it, and Download fetches the right package.
