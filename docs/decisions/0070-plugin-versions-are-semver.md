# 0070. Plugin versions are SemVer, and are compared

- Status: Accepted
- Date: 2026-12-10

## Context

Each computer installs its own copy of a plugin ([decision 0068](0068-plugins-installed-on-each-computer.md)), so two computers can run different versions on one workspace. The install dialog should say whether a file updates, reinstalls or downgrades the installed plugin; a computer should learn that another one uses a newer version; and a plugin should be able to say which app version it needs.

## Decision

The manifest's `version` is a [SemVer 2.0.0](https://semver.org) version, compared by SemVer's precedence, with build metadata ignored. A version that is not SemVer refuses the plugin. The app parses and compares versions with its own code, without a library.

Versions are compared in three places:

- **Installing.** The dialog says **Install**, **Update from X to Y**, **Reinstall Y** or **Downgrade from X to Y**. A downgrade asks for confirmation; a reinstall of an equal version is allowed, since a plugin under development is often packed again without a new version.
- **`minAppVersion`**, an optional manifest field, against the app's own version. An app that is too old refuses the plugin with "needs Mirante Pages X or later".
- **The workspace's plugin list**, whose version only rises. A computer whose installed version is older sees a bar when the workspace opens and a version bar on the plugin's tabs. The page still runs.

Each item also keeps `pluginVersion`, the version that last saved its data, which the page reads as `app.info.savedByVersion` to handle data that a newer version wrote.

## Alternatives

- **Free-form version text, shown only.** Nothing could be compared: no update or downgrade wording, and no notice when a computer is behind.
- **The version of the plugin that last saved an item, as the only record.** A computer would learn it is behind only from an item it opens. The workspace's list tells it when the workspace opens.
- **A SemVer library.** The grammar and the precedence rules take about 60 lines.

## Consequences

- Plugin authors must keep SemVer versions, and raise them to have the app tell other computers about a new version.
- Obsidian's manifest has `minAppVersion` for the same reason; service wrappers such as Ferdium, whose recipes had no such field, saw recipes break on older apps.
