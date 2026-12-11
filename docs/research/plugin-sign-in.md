# Plugin sign-in

- Status: Research. Nothing here is decided or built. The decisions it would need are listed in [decisions to record](#decisions-to-record).
- Date: 2026-12-11

This document asks how a plugin could sign the user in to a web service, such as Slack or GitHub, without asking them to paste a token, and without weakening the [plugin sandbox](plugin-system.md#the-sandbox). It builds on phase 2 of the [plugin system](plugin-system.md): [`fetch`](../plugins.md#fetch) and [`secrets`](../plugins.md#secrets).

## Why

A plugin that reads a web service today needs a token. The page cannot get one itself:

- **It cannot open windows or follow navigation.** A sign-in page that redirects back with a code has nowhere to land.
- **Its storage does not last.** Cookies and local storage are gone when the app quits.

So the plugin asks the user to create a token on the service's website and paste it into the page, which keeps it with `app.secrets.set`. That works, as the `net-check` test plugin shows, but:

- Creating a token is a chore, and many people would not know how.
- Some services hand out tokens only through OAuth, the standard sign-in protocol where the user approves an app on the service's own page.
- A pasted token usually never expires, and often has more rights than the plugin needs.

## Goals

- A plugin can ask the app to sign the user in to a service that its manifest names.
- The user signs in on the service's own page, in their own browser, where they can see the address and use the session they already have.
- The page never opens a window, navigates, or receives the redirect. The sandbox stays as it is.
- The token is kept like other secrets: in the system's key store, per workspace and plugin, never synced.
- The app refreshes expiring tokens, so each plugin does not have to.

## Non-goals

- Signing in to the app itself, or to the web pages that items show. Login profiles cover those.
- Sign-in methods other than OAuth 2.0, such as SAML, or a service's own protocol.
- Services that require a confidential client secret (a password of the app) on every token request. A plugin anyone can download cannot keep one. See [client secrets](#client-secrets).
- Signing in on one computer for all of them. Sign-in is per computer, as secrets are.

## Terms

- **OAuth 2.0.** The protocol in which an app sends the user to a service's **authorize page**, the user approves, and the service sends the app a short-lived **code**. The app swaps the code for an **access token**, and often a **refresh token**, at the service's **token endpoint**.
- **Redirect address.** Where the service sends the user's browser with the code. For a desktop app this is either a **loopback address**, `http://127.0.0.1:<port>/…` on a port the app listens on, or a **custom scheme**, such as `mirantepages://…`, that the system passes to the app.
- **PKCE** (Proof Key for Code Exchange, RFC 7636). The app makes a random **verifier**, sends a hash of it with the authorize request, and the verifier itself with the code. A program that steals the code cannot use it without the verifier.
- **Device flow** (RFC 8628). The app asks the service for a short **user code**, shows it, and asks the user to type it on the service's page. The app then asks the token endpoint, every few seconds, whether the user approved. No redirect is needed.
- **Public client.** An app that cannot keep a secret, such as a desktop app or a plugin. RFC 8252, "OAuth 2.0 for Native Apps", describes how public clients should sign in.

## Options

| Option | How | Verdict |
|---|---|---|
| A. Paste a token | What plugins do now. | Keep. It works for every service and needs nothing new. |
| B. System browser, loopback redirect, PKCE | The app opens the authorize page in the default browser, listens on `127.0.0.1` for the redirect, and swaps the code. RFC 8252 section 7.3. | **Proposed.** The safest flow, and the one RFC 8252 recommends. |
| C. Device flow | The app shows a user code and opens the service's device page. RFC 8628. | **Proposed** as the second flow, for services that offer it. It needs no listener and no client secret where B would. |
| D. System browser, custom scheme redirect | As B, but the redirect is `mirantepages://oauth/…`, which the system hands to the app. RFC 8252 section 7.1. | Not now. Any other app can register the same scheme on Windows and Linux, and the app would have to register a scheme on each system. Slack treats custom schemes as desktop redirects, so it may be needed later; see [Slack](#slack). |
| E. A sign-in window owned by the app | The app opens its own browser window, in a separate profile, and catches the redirect itself. | No. The user cannot tell the app's window from a fake one, and cannot use the session in their own browser. RFC 8252 says native apps must not use embedded browsers for this, and Google refuses sign-in in them ([web views](../web-views.md#known-risk-sign-in-in-an-embedded-browser)). |
| F. Let the page open the sign-in window | Lift the sandbox for one navigation. | No. It breaks the rule that the page reaches nothing outside, and the page would see the code. |

## Proposed design

### The manifest

A new optional field, `signIn`, names the services the plugin may sign in to. Each entry is fixed at install, shown in the install dialog, and cannot come from `data` or from the page.

```json
{
  "hosts": ["slack.com"],
  "permissions": ["fetch", "secrets", "signIn"],
  "signIn": {
    "slack": {
      "flow": "browser",
      "authorizeUrl": "https://slack.com/oauth/v2/authorize",
      "tokenUrl": "https://slack.com/api/oauth.v2.access",
      "clientId": "1234.5678",
      "scopes": ["channels:read", "users:read"],
      "userScope": true,
      "redirectPorts": [53682, 53683],
      "apiHosts": ["slack.com"]
    }
  }
}
```

| Field | Rule |
|---|---|
| key | The sign-in's name, matching `^[a-z0-9-]{1,32}$`. At most 4 per plugin. |
| `flow` | `browser` (option B) or `device` (option C). |
| `authorizeUrl` | `browser` only. An `https` address. |
| `deviceUrl` | `device` only. The device authorization endpoint, `https`. |
| `tokenUrl` | An `https` address whose host is in `hosts`. |
| `clientId` | The service's id for the plugin, at most 256 characters. It is public. |
| `scopes` | What the plugin asks for, shown in the install dialog. |
| `userScope` | Slack only: send the scopes as `user_scope`, since desktop redirects cannot ask for bot scopes. |
| `redirectPorts` | `browser` only, optional. Fixed ports to try, in order, for services that match the redirect address with its port. Without it the app takes any free port. |
| `apiHosts` | Hosts of `hosts` to which `fetch` may add this sign-in's token. See [using the token](#using-the-token). |

A new permission, `signIn`, allows the calls below. The install dialog shows, for each entry, the service's host, the scopes, and "Signs you in to slack.com in your browser."

### The API

```js
const status = await app.signIn.status("slack");
// { signedIn: true, scopes: ["channels:read", "users:read"], expiresAt: "2026-12-11T20:00:00Z" }

await app.signIn.start("slack");    // resolves when signed in; rejects with cancelled, timeout or denied
await app.signIn.signOut("slack");  // forgets the tokens on this computer

const res = await app.fetch("https://slack.com/api/conversations.list", { signIn: "slack" });
```

New error codes: `cancelled` (the user closed the app's dialog), `denied` (the service answered `access_denied`) and `signInFailed` (any other failure, with the service's error text in `message`).

### What the app does: browser flow

1. **It asks first.** The app shows a dialog: "Slack Plugin wants to sign you in to slack.com. Your browser will open." with **Continue** and **Cancel**. A plugin cannot open browser tabs without the user's click, and at most one sign-in per plugin runs at a time.
2. **It listens.** It opens a `QTcpServer` on `127.0.0.1` only, on a free port or the first free one of `redirectPorts`. The redirect address is `http://127.0.0.1:<port>/oauth/<random path>`. RFC 8252 recommends `127.0.0.1` over `localhost`, which a system may resolve elsewhere.
3. **It opens the browser** with the authorize address, as `openInBrowser` does. The address carries `client_id`, `redirect_uri`, the scopes, a random `state`, and the PKCE `code_challenge` with method `S256`.
4. **It takes one answer.** The listener accepts one request to the random path. It checks `state`, answers with a short page, "You can close this tab and return to Mirante Pages.", and closes. Any other path gets 404. It gives up after 5 minutes, or when the user cancels from the app's dialog, which stays open while it waits.
5. **It swaps the code** at `tokenUrl`, with `code_verifier` and no client secret, over `QNetworkAccessManager` with the [fetch rules](plugin-system.md#fetch): `https`, a host in `hosts`, no cookies.
6. **It keeps the tokens** in the key store, through `PluginSecrets`, under reserved names `signIn.<name>.access`, `signIn.<name>.refresh` and `signIn.<name>.meta`. The page cannot read or write names that start with `signIn.`: `secrets.get` and `secrets.set` reject them with `badRequest`.

### What the app does: device flow

1. As in the browser flow, it asks first.
2. It posts to `deviceUrl` with `client_id` and the scopes, and gets a user code, a verification address and an interval.
3. Its dialog shows the user code, with **Copy** and **Open Browser**, and waits.
4. It asks `tokenUrl` every interval seconds, slowing down when told to, until it gets tokens, `access_denied`, or the code expires.
5. It keeps the tokens as above.

### Using the token

`fetch` gains an option, `signIn: "<name>"`. The app then adds `Authorization: Bearer <access token>` itself, and only when the request's host is in that entry's `apiHosts`. A request that sets its own `Authorization` header together with `signIn` rejects with `badRequest`.

This way the page never holds the token. A bug in the plugin, or a crafted `data`, cannot leak it to a host outside `apiHosts`, and the token does not appear in the developer tools.

Before sending, the app refreshes an access token that expires within a minute, if it has a refresh token. On a 401 answer it refreshes once and sends again. When refreshing fails, the sign-in is gone: the tokens are deleted and `fetch` rejects with `signInFailed`, so the plugin can call `start` again.

### Per workspace and per computer

Tokens are kept per workspace and plugin, as other secrets are, so two workspaces can be signed in to two accounts. The Plugins dialog's **Forget Secrets…** and the uninstall check box remove them with the others.

## Trust

The [threat](plugin-system.md#threat) of the plugin system is unchanged: someone who can write to the workspace folder. This design adds no way in for them:

- **Sync cannot start a sign-in, or change where it goes.** The sign-in entries come from the manifest of a plugin the user installed on this computer. `data` can only reach a trusted plugin as input, as before.
- **The user sees the real service.** Sign-in happens in their own browser, at the address in the manifest, which the install dialog showed.
- **A stolen code is useless.** Another program on the computer could try to listen on the same port, or read the redirect. `state` stops it from injecting its own code, and PKCE stops it from using a code it read. A random path and a single answer reduce what it can try.
- **The token stays in the app.** The page asks `fetch` to use it, and the app adds it only for `apiHosts`.
- **A plugin cannot open browser tabs on its own.** Each sign-in needs the user's click in the app's dialog.

What it does not stop: a plugin written to do harm can still ask for broad scopes, and use the token for anything those scopes allow on `apiHosts`. As with every other permission, installing is the trust decision.

## Services

Checked on 2026-12-11 against each service's own documentation. These rules change; a plugin author checks them again.

### Slack

- Supports PKCE, as an opt-in per Slack app. Opting in is one way: it "cannot be disabled without contacting Slack support".
- Redirects to `localhost` count as desktop redirects only when the app has opted into PKCE; otherwise they are treated as server redirects, which need the client secret. Custom schemes are always desktop redirects. The page does not mention `127.0.0.1`; whether Slack accepts it is to be checked.
- Desktop redirects cannot ask for bot scopes, so a plugin asks for user scopes (`user_scope`).
- With PKCE the token exchange sends `code_verifier` and no `client_secret`.
- Once PKCE is on, refresh tokens expire after 30 days.
- Its docs do not say whether the port must match the registered redirect address. Third-party reports say it does, which is why the manifest can name fixed `redirectPorts`.
- No device flow.

### GitHub

- Supports PKCE (`S256` only) for OAuth apps and GitHub Apps, recommended but not required.
- The token exchange of the browser flow still lists `client_secret` as required, so option B does not fit GitHub without a secret.
- Supports the device flow, which needs no client secret once enabled in the app's settings. A GitHub plugin uses option C.
- For loopback redirects the port need not match the registered callback address, and `127.0.0.1` is recommended.
- User access tokens expire after 8 hours, and refresh tokens after 6 months without use.

### Google

- Supports the loopback redirect, on `http://127.0.0.1:<port>` or `http://[::1]:<port>`, for desktop clients, and asks them to use PKCE. It is retiring loopback redirects for iOS, Android and Chrome clients, not desktop ones.
- It gives desktop clients a client secret, and says that desktop apps cannot keep it confidential. Developers report that the token endpoint still requires it. See [client secrets](#client-secrets).

## Client secrets

Some services, such as Google, give desktop apps a "client secret" that they themselves treat as public. Others, such as GitHub's browser flow, require a secret that is meant to stay secret.

The proposal leaves `clientSecret` out of the manifest, since a field with that name invites authors to put real secrets in a file anyone can unzip. If Google plugins turn out to matter, a later decision could add a field such as `publicClientSecret`, documented as published, for services that say so.

## Cost

- **Code.** A `PluginSignIn` class in `mp_web` with the listener, the device flow polling, the token swap and refresh, about the size of `PluginNetwork`. A dialog in `mp_ui`. Changes to the manifest parser, the bridge, `fetch` and the install dialog. Tests against a local fake service, as `tst_plugin_network` does.
- **No new library.** `QTcpServer` and `QNetworkAccessManager` are in Qt Network, which the app already uses.
- **Platform code.** None expected. The loopback listener and opening the browser work the same on the three systems. A firewall prompt on Windows is not expected for a listener on `127.0.0.1` only; to be checked.

## Open questions

- Does Slack accept `127.0.0.1`, or only `localhost`? If only `localhost`, the listener must answer on both `127.0.0.1` and `::1`.
- Should `start` need a click in the page first, as browsers require for pop-ups, in addition to the app's dialog?
- Should the plugin be able to read the access token at all, for services whose API needs it somewhere other than the `Authorization` header? A later `app.signIn.token(name)` could, behind its own permission.
- Is a per-workspace sign-in right for services where one account per computer is the norm?
- Is a plugin that needs sign-in common enough to build this before [phase 3](plugin-system.md#phases)?

## Decisions to record

If this goes ahead, each of these becomes a decision record, as Proposed, before a code plan:

1. Plugins sign in through the app, in the system browser, never in a page or a window of the app (options B and C; E and F rejected).
2. The loopback redirect on `127.0.0.1` with PKCE and `state`, and the device flow, are the two flows; custom schemes wait.
3. Tokens from sign-in are kept as reserved secrets, and `fetch` adds them for `apiHosts`, so the page never holds them.
4. The manifest has no client secret.

## Sources

- RFC 8252, [OAuth 2.0 for Native Apps](https://www.rfc-editor.org/rfc/rfc8252)
- RFC 7636, [Proof Key for Code Exchange](https://www.rfc-editor.org/rfc/rfc7636)
- RFC 8628, [OAuth 2.0 Device Authorization Grant](https://www.rfc-editor.org/rfc/rfc8628)
- Slack, [Using PKCE](https://docs.slack.dev/authentication/using-pkce/)
- GitHub, [Authorizing OAuth apps](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps), and the changelog [PKCE support for OAuth and GitHub App authentication](https://github.blog/changelog/2025-07-14-pkce-support-for-oauth-and-github-app-authentication/)
- Google, [OAuth 2.0 for Desktop Apps](https://developers.google.com/identity/protocols/oauth2/native-app) and the [Loopback IP Address flow Migration Guide](https://developers.google.com/identity/protocols/oauth2/resources/loopback-migration)
