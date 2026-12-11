# 0071. Plugin pages run in a sandboxed profile per plugin

- Status: Accepted
- Date: 2026-12-10

## Context

A plugin is trusted once installed ([decision 0069](0069-installing-is-the-only-trust-decision.md)), but it still reads untrusted input: its items' data, which sync can change, and the answers of the services it calls. A bug in a plugin should not let such input reach other sites, the user's web logins, or code.

## Decision

The app serves a plugin's files from memory under its own scheme, `mirante-plugin://<id>/`, registered with `SecureScheme` and `FetchApiAllowed` only. A URL's path is only a key into the plugin's files in memory, never a path on disk.

Each plugin gets its own off-the-record `QWebEngineProfile`, which shares no cookies, cache or storage with the login profiles or other plugins. On it and its pages:

- a request interceptor blocks every request outside the plugin's own scheme and host, WebSocket connections included;
- navigation outside the plugin and new windows are refused, and links go through the API;
- every permission request is denied, downloads are cancelled, and service workers cannot register;
- every reply carries a content security policy with `script-src 'self'`, so no inline script, `eval` or WebAssembly runs, and text from data or an API answer cannot become code;
- `WebRTCPublicInterfacesOnly` is set, and a script injected into every frame removes `RTCPeerConnection` before the page's scripts run.

Network access goes only through the API's `fetch` ([decision 0072](0072-one-bridge-method-for-the-plugin-api.md)), to hosts the manifest lists.

## Alternatives

- **Plugin pages in the login profiles.** Plugins would share cookies with the user's web logins, and a plugin could act as the user on any site.
- **One profile for all plugins.** Plugins would share storage and cookies with each other.
- **Network access from the page, limited by the content security policy.** Fewer API calls, but CORS blocks many APIs, and the app would not see what the page sends.
- **A sandbox in JavaScript**, as Figma tried first with a shim. Figma's shim had a flaw; Chromium's renderer process and the interceptor are a stronger boundary.

## Consequences

- A plugin's mistakes stay inside the plugin: it reaches only its own files, the hosts it lists, and the API.
- The sandbox does not stop a plugin written to do harm. Qt has no setting to turn WebRTC off, and removing it with a script can be undone through a new frame, so a plugin that means to can reach the network. `preconnect` and `dns-prefetch` links may also escape the content security policy. Only installing guards against such a plugin.
- Each plugin with an open page costs at least one renderer process, since pages of different profiles never share one.
- Storage in the page does not outlive the app: lasting data goes in the item's data or in secrets.
