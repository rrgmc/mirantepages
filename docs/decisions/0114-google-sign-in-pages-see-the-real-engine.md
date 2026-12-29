# 0114. Google's sign-in pages see the real engine

- Status: Accepted
- Date: 2026-12-29
- Amends: [0086](0086-no-other-browser-identity-for-google-sign-in.md), its consequence that personal Google accounts do not sign in inside the app

## Context

Google refused to sign in a personal account inside the app, and [decision 0086](0086-no-other-browser-identity-for-google-sign-in.md) took that as final for an embedded browser. The app removes `QtWebEngine/<version>` from its user agent, so it looks like Chrome to sites.

Two other apps reported that Google refuses a browser that looks like Chrome or Firefox and is not, and accepts one that names its real engine: [Orca](https://github.com/stablyai/orca/pull/36519), with Electron, and [Eclipse](https://github.com/MasonKimball05/Eclipse/issues/69), with Qt WebEngine 6.11, where a full sign-in worked.

A small Qt 6.10.3 program on macOS tried this on 2026-12-29. It opened `accounts.google.com/signin` in a new profile and entered an address that does not exist. Google checks the browser before it looks for the account.

| User agent | Answer |
|---|---|
| Without `QtWebEngine/6.10.3`, as the app sent it | "This browser or app may not be secure" |
| Qt WebEngine's own, everywhere | "Couldn't find this account", so the browser was accepted |
| Qt WebEngine's own, on the sign-in pages only | "Couldn't find this account" |

## Decision

On `https://accounts.google.com` and `https://accounts.youtube.com`, every page of the app's profiles reports Qt WebEngine's own user agent, in its requests and to JavaScript. This includes sign-in windows, temporary tabs, and pages with the [mobile version](0041-mobile-version-of-a-page.md) or a [newer Chrome version](0058-each-page-can-report-a-newer-chrome-version.md), whose reported values do not apply there. Every other site sees the user agent without `QtWebEngine/<version>`, as before.

The app still does not pose as another browser on Google's sign-in pages. It now poses less than before.

## Alternatives

- **Qt WebEngine's own user agent on every site.** Simpler, but other sites may refuse or limit a browser that names itself embedded, and nothing shows that they need it.
- **Adding what Chrome has and Qt WebEngine lacks, such as `window.chrome.app`.** [Omaweb](https://github.com/villekivela/omaweb/issues/711) got past the refusal this way. It makes the app look more like Chrome, which decision 0086 rules out.
- **Signing in through the default browser.** The login would stay in that browser's cookies, as decision 0086 says.

## Consequences

- Google's check of the browser accepts the app. With it, the user signed in to a personal account on macOS, past the passkey step with "Try another way". Google can change the check at any time.
- Passkeys still work only as far as Qt WebEngine supports them. On macOS that is physical security keys, so the user chooses "Try another way" and signs in with a password.
- When Google redirects the user back to a site, that one request still names the engine, because Qt ignores the headers set after a redirect. A site that ties a login to its first user agent could end it.
- [Open Only in Browser](0089-pages-that-open-only-in-the-browser.md) stays, for sites that do not work in the app.
