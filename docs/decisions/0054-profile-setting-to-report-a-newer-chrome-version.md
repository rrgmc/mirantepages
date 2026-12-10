# 0054. A profile setting reports a newer Chrome version

- Status: Superseded by [0056](0056-each-page-can-report-a-newer-chrome-version.md)
- Date: 2026-12-09

## Context

Qt WebEngine runs several versions behind Chrome. Qt 6.10.3 is built on Chromium 134. Some sites refuse a browser older than the ones they support: Slack asks for Chrome 143 or later, and shows only a message. The app already removes the `QtWebEngine/<version>` part of the user agent ([web views](../web-views.md#profiles)), but sites still see version 134 in the user agent and in the client hints, the `Sec-CH-UA` headers and `navigator.userAgentData`.

## Decision

Each profile has settings, kept in the workspace with the profile, so they are the same on every computer. Profiles > Manage Profiles… > Settings… opens them. The first setting is "Report a newer Chrome version", with the major version to report. The dialog suggests the version that Chrome's stable channel has about now, counted from its four-week releases.

A profile with this setting reports that version in its user agent, as `Chrome/<major>.0.0.0`, and in its client hints, through `QWebEngineClientHints`: the brand list, the full version list and the full version. A page in mobile version reports it too. A version that is not newer than the engine's changes nothing. Pages take the change on their next load.

The setting is per profile, not per site. To use it for some sites only, the user makes another profile for them.

## Alternatives

- **Always report a newer version.** No setting to find, but every site would see it, and a site may then use features that the engine lacks.
- **A list of sites that get a newer version.** Finer, but a page of one profile can load frames and requests of many sites, and the list would be a second way to group sites next to profiles.
- **A setting of this computer.** Simpler to store, but the same profile would behave differently on each computer.
- **Wait for a newer Qt.** Qt WebEngine stays several versions behind, so this would come back.

## Consequences

- Slack, and sites like it, open in a profile with the setting.
- A site that believes the reported version may use a feature that Chromium 134 lacks, and parts of it can fail. Turning the setting off undoes it.
- The workspace file gets an optional `chromeVersion` in each profile. Older apps keep it as an unknown field.
- The profile settings dialog is where later per-profile settings go.
