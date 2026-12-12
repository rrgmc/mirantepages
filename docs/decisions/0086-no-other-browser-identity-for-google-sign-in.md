# 0086. No other browser's identity for Google sign-in

- Status: Proposed
- Date: 2026-12-12

## Context

Google refuses to sign in a personal Google account inside the app. Right after the email, `accounts.google.com` shows "Couldn't sign you in. This browser or app may not be secure.", with only a "Try again" button. This happened on the Google Cloud console and in claude.ai's "Continue with Google" popup, with Qt 6.10.3, whose engine is Chromium 134. A work account in another profile signed in to both kinds of page.

The app already removes `QtWebEngine/<version>` from its user agent ([web views](../web-views.md#profiles)). Reporting a newer Chrome version on the page ([decision 0058](0058-each-page-can-report-a-newer-chrome-version.md)) did not help.

Since January 2021 Google has blocked sign-in from embedded browser frameworks on purpose. Its guidance for developers says to sign in through the system browser, and says a browser must not send another browser's user agent. Qt's documentation also recommends the system browser for sign-in.

## Decision

The app does not pose as another browser, such as Firefox, on Google's sign-in pages. The [known risk](../web-views.md#known-risk-sign-in-in-an-embedded-browser) in the web views document lists what to do instead: Open in Browser for that page.

## Alternatives

- **A Firefox user agent on `accounts.google.com`.** Some open-source apps did this, and it got past the block in the past. Google's guidance forbids it. No report found in 2026 says it still works, and Google can stop it at any time. The page would also still send Chromium's client hints and run Chromium's JavaScript, which do not match Firefox.
- **A newer Qt.** Qt WebEngine 6.11 is based on Chromium 140, still years behind Chrome's stable channel. The block targets embedded frameworks, not only old versions, so a newer engine is not expected to help.
- **Signing in through the system browser.** This is what Google supports. The login would land in the system browser's cookies, not in the page's profile, so the page would stay signed out.
- **Copying Google's session cookies from Chrome.** The extension, given the `cookies` permission and access to Google's hosts, could read the session cookies of a login made in Chrome and send them to the app through the native messaging host, which would write them into the page's profile. Chrome now binds Google's session cookies to a key in the device's secure hardware (Device Bound Session Credentials), on by default on Windows since Chrome 146 and announced for macOS. A copied cookie expires within minutes, and Qt WebEngine cannot renew it. Copying session cookies is also what account-stealing malware does, so Google may sign the account out. And the extension and the host would carry credentials for the whole Google account.
- **Signing in with a passkey.** On Windows, Windows' own passkey window handles a page's passkey request; a phone passkey was accepted there, and Google still refused the personal account. On macOS, Qt WebEngine supports only physical security keys, which a dialog for `QWebEngineWebAuthUxRequest` would need. Since the Windows test failed, that dialog is not added for this.

## Consequences

- Personal Google accounts do not sign in inside the app, on Google's sites or through another site's "Sign in with Google", with a password or a passkey. Pages that need one open in the browser.
- If Google changes its rules, or a supported way to sign in from an embedded browser appears, a new decision can revisit this.
