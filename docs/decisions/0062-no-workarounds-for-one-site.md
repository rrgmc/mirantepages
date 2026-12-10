# 0062. No workarounds for one site

- Status: Proposed
- Date: 2026-12-10

## Context

GitLab's merge request file list sometimes stops at 300 pixels in the app. The cause is a bug in GitLab: its `IntersectionObserver` callback reads only the first entry, and Chromium can deliver a stale entry first while the page loads. The engine's version makes this more frequent than in Chrome. [Web views](../web-views.md#gitlab-the-merge-request-file-list-is-short) describes it.

A script that runs before the page's own could hide the bug, for example by passing on only the last entry of each element. Such a script changes how the web platform behaves, for GitLab or for every site.

## Decision

The app does not work around a bug of one site. It does not inject scripts, styles or settings that target one site, or that change standard behaviour for every site to suit one.

A problem of this kind is written in the known site problems of [web views](../web-views.md#known-site-problems), with its cause and what the user can do, so that it is not taken for a bug of the app.

The settings that a user switches on for a page, such as the [mobile version](0041-mobile-version-of-a-page.md) and the [newer Chrome version](0058-each-page-can-report-a-newer-chrome-version.md), are not workarounds of this kind: they apply to any site, and the user chooses them.

## Alternatives

- **A script for GitLab's addresses** that passes on only the last observer entry of each element. It fixes the file list, but it must follow GitLab's code, and it is a second set of rules, beside the items, for how a site behaves.
- **The same script for every site.** It needs no list of sites, but a site that counts each change of visibility, such as one that counts ad views, could miss a short one.

## Consequences

- Sites behave as the engine makes them behave, and the app has no code to keep in step with a site's changes.
- A site's bug stays until the site fixes it or the engine changes. The user reloads, or opens the page in the browser.
- The known site problems in the web views document grow with each one found.
