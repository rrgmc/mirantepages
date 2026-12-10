# 0056. Each page can report a newer Chrome version

- Status: Proposed
- Date: 2026-12-10
- Supersedes: [0054](0054-profile-setting-to-report-a-newer-chrome-version.md)

## Context

[Decision 0054](0054-profile-setting-to-report-a-newer-chrome-version.md) let a profile report a newer Chrome version than the engine's Chromium 134, for sites such as Slack that refuse older browsers. It applied to every page of the profile. Some sites then broke: GitLab stopped working once it saw a newer version, probably because it used features that Chromium 134 lacks. A profile also holds logins, so moving those sites to another profile to avoid the setting would mean logging in twice.

The user asked for the setting on each tab instead. The [mobile version](0041-mobile-version-of-a-page.md) already changes the user agent of one page, through a request interceptor and a script set on that page only.

## Decision

A web page item has a **Report Newer Chrome Version** setting, off by default, switched from the tab's context menu or the item dialog. It is kept in the item's configuration as `newerChrome`, so it follows the item to other computers, as `mobile` does.

A page with the setting reports the version that `estimatedStableChromeMajor()` gives for today: about the version of Chrome's stable channel, counted from its four-week releases. Chrome sometimes waits longer between releases, so it can be one version ahead for a few weeks; sites that ask for a minimum version accept that. The version moves on by itself, so the setting does not go stale as sites raise their minimum. If the engine is ever newer, the page reports the engine's.

The page sets the version itself, with the mobile version's means:

- A request interceptor sets the user agent, with `Chrome/<major>.0.0.0`, and rewrites the Chromium and Google Chrome brands of the client hints that the request carries: `Sec-CH-UA`, `Sec-CH-UA-Full-Version-List` and `Sec-CH-UA-Full-Version`.
- A script that runs before the page's own shows the same values to JavaScript: `navigator.userAgent`, `appVersion`, `navigator.userAgentData.brands` and the brands, full version list and full version of `getHighEntropyValues()`. It changes `NavigatorUAData`'s prototype, so `navigator.userAgentData` stays the browser's own object.
- One interceptor and one script do both the mobile version and the newer Chrome version, so the two can be on together.

Switching the setting reloads the page at its current address, bypassing the cache.

The profile setting and the profile settings dialog are removed. A profile's `chromeVersion` from version 1.1.0 is dropped when the workspace is read, so it goes at the next write.

## Alternatives

- **Keep the profile setting, and make another profile for the sites that need it.** It works without new code, but the user logs in again in that profile, and every other site of it gets the newer version too.
- **A version number per item**, as the profile setting had, with the estimate as the suggestion. It gives control when the estimate is wrong, but a number saved today is too old for some sites a year later, and the tab's menu could only switch it on and off.
- **A list of sites in the profile that get a newer version.** A page loads frames and requests of many sites, and the list would be a second place, beside the items, to choose how a site is shown.
- **The profile's `QWebEngineClientHints`.** It sets the client hints for every page of the profile, which is what failed.

## Consequences

- Slack opens in a tab with the setting, and GitLab, in the same profile, keeps the engine's version.
- A site that believes the reported version may use a feature that Chromium 134 lacks, and parts of it can fail. Turning the setting off for that tab undoes it.
- The request that follows a redirect gets its client hints after the interceptor, so its `Sec-CH-UA` header names the engine's version, while its user agent names the newer one. A site that checks that header on a redirected page still sees Chromium 134. Only the profile's `QWebEngineClientHints` could change it, for every page of the profile.
- Web workers and service workers keep the engine's values, as for the mobile version. A site that checks the version only in a worker still sees Chromium 134.
- Temporary tabs, sign-in windows and Open in Browser report the engine's version or the browser's own.
- Users of 1.1.0 who turned the profile setting on turn on the new setting for the tabs that need it.
- The item file gets an optional `newerChrome`. Older apps keep it as an unknown key and report the engine's version.
