# 0086. No other browser's identity for Google sign-in

- Status: Proposed
- Date: 2026-12-12

## Context

Google refuses to sign in a personal Google account inside the app. Right after the email, `accounts.google.com` shows "Couldn't sign you in. This browser or app may not be secure.", with only a "Try again" button. This happened on the Google Cloud console, with Qt 6.10.3, whose engine is Chromium 134. A work account in another profile signed in to other Google sites.

The app already removes `QtWebEngine/<version>` from its user agent ([web views](../web-views.md#profiles)). Reporting a newer Chrome version on the page ([decision 0058](0058-each-page-can-report-a-newer-chrome-version.md)) did not help.

Since January 2021 Google has blocked sign-in from embedded browser frameworks on purpose. Its guidance for developers says to sign in through the system browser, and says a browser must not send another browser's user agent. Qt's documentation also recommends the system browser for sign-in.

## Decision

The app does not pose as another browser, such as Firefox, on Google's sign-in pages. The [known risk](../web-views.md#known-risk-sign-in-in-an-embedded-browser) in the web views document lists what to do instead: Open in Browser for that page.

## Alternatives

- **A Firefox user agent on `accounts.google.com`.** Some open-source apps did this, and it got past the block in the past. Google's guidance forbids it. No report found in 2026 says it still works, and Google can stop it at any time. The page would also still send Chromium's client hints and run Chromium's JavaScript, which do not match Firefox.
- **A newer Qt.** Qt WebEngine 6.11 is based on Chromium 140, still years behind Chrome's stable channel. The block targets embedded frameworks, not only old versions, so a newer engine is not expected to help.
- **Signing in through the system browser.** This is what Google supports. The login would land in the system browser's cookies, not in the page's profile, so the page would stay signed out.

## Consequences

- Personal Google accounts may not sign in inside the app. Pages that need one open in the browser.
- If Google changes its rules, or a supported way to sign in from an embedded browser appears, a new decision can revisit this.
