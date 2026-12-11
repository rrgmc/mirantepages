# 0072. The plugin API is one QWebChannel object with one call method

- Status: Accepted
- Date: 2026-12-10

## Context

A plugin page needs to read and write its item's data, set its title, open links, and, later, make network requests and keep secrets. Every such call must be checked against the plugin's manifest and limits, and the checks should be in one place so none is missed.

## Decision

The page loads `/_mirante/api.js`, which connects to the app through `QWebChannel` and defines `mirante.connect()`. The app publishes one object, `PluginBridge`, with:

- one invokable method, `call(id, method, args)`, through which every API call passes;
- a `reply(id, result)` signal that settles each call, with `{"ok": true, "value": …}` or `{"ok": false, "code": …, "message": …}`;
- an `event(name, payload)` signal, used for `dataChanged`.

`call` checks, in order: the rate (50 calls a second, bursts of 100), that the method exists in this app, the manifest's permission, then the arguments. Refusals use a fixed set of error codes: `badRequest`, `unknownMethod`, `notPermitted`, `hostNotAllowed`, `tooLarge`, `rateLimited`, `network`, `timeout` and `unavailable`.

Phase 1 has `data.get`, `data.set`, `setTitle`, `openInBrowser` and `openHere`. Phase 2 adds `fetch`, made by the app with `QNetworkAccessManager` to the manifest's hosts, with every redirect checked, and `secrets`. The limits are those of the [plugin system research](../research/plugin-system.md#the-api).

## Alternatives

- **One invokable method per call.** The checks would be spread over many methods, and a new method could forget one.
- **`window.postMessage` with an injected script.** No Qt module, but the app would write its own message transport, which `QWebChannel` already is.

## Consequences

- Qt WebChannel becomes a module the app uses, added as [decision 0024](0024-qt-from-qt-root-dir-and-modules-when-used.md) says.
- Qt's web channel takes messages only from the page's main frame, so frames inside a plugin page cannot call the API.
- Binary bodies cross the channel as base64, since it carries JSON.
- Figma's plugin system draws the same lesson: plugin code reaches the outside only through a small allow-listed API.
