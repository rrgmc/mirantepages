# 0052. Check for updates with personal-ai-shared's update-check

- Status: Proposed
- Date: 2026-12-08

## Context

Mirante Pages is installed from the packages of its GitHub releases, and nothing tells its users when a newer one is out. The user's rules (personal-rules, feature `update-check`) say how an app learns of a new version: each release attaches an `update.json` manifest, and the app reads `https://github.com/<owner>/<repo>/releases/latest/download/update.json` at most once a day, compares versions as semver, can be turned off, and fails silently. [personal-ai-shared](https://github.com/RangelReale/personal-ai-shared) holds the client, `shared::update_check`, for Qt apps.

## Decision

- **The client** is `shared::update_check` of personal-ai-shared, fetched at configure time from its tag `v0.2.0` (`cmake/MpDependencies.cmake`), with only that module built. Its contract is personal-ai-shared's `spec/update-check/README.md`. It needs C++20 and CMake 3.25 ([decision 0051](0051-cpp20-and-cmake-3-25.md)).
- **Notify only.** The app never downloads or installs anything. A bar above the tabs says "Mirante Pages X.Y.Z is out." with Download, which opens the package for this system in the browser, What's New, which opens the release page, Skip This Version, and a close button.
- **When.** An automatic check runs ten seconds after start and every hour, and reads the manifest at most once in 24 hours. "Check for a newer version once a day" in Settings, on by default, turns it off. Help > Check for Updates… (in the application menu on macOS) checks at once, ignores that setting, the 24 hours and a skipped version, and says when the app is the newest version.
- **Failures** of an automatic check are only logged. A manual check that fails says that the app could not find out, without the reason, which is logged; saying nothing would leave the menu item looking broken. The contract says to show no failure; this is the one place the app departs from it.
- **The device settings** keep whether checks are on, the time of the last check that read a manifest, and the skipped version (`updates/` in QSettings).
- **The release** attaches `update.json` with the packages to its draft: the version, the notes from `CHANGELOG.md`, and one package per system, `windows-x86_64`, `macos-universal` and `linux-x86_64`. The workflow writes it itself, since it makes a draft that the user publishes instead of calling personal-ai-rules' `release-publish.yml`. GitHub never makes a draft or a prerelease the latest release, so the app sees only published releases.
- `.github/personal-rules.yml` lists the feature `update-check`.

## Alternatives

- **Qt's own code against the GitHub API**: the API's rate limit for unauthenticated clients, and a second copy of what personal-ai-shared already has with tests shared across languages.
- **A self-updater**, such as Sparkle or WinSparkle: downloads and installs, which needs signed feeds and differs per system. The packages already install over the old version.
- **A dialog** instead of a bar: interrupts the work for something that can wait.

## Consequences

- The app makes one request to GitHub a day, which names its version in the `User-Agent` and nothing else.
- A release whose packages are renamed must change the patterns of the workflow's update manifest step, or the release fails.
- Fixes to the client come with a new tag of personal-ai-shared, which `cmake/MpDependencies.cmake` names with its hash.
