# 0010. The extension talks to the app through native messaging

- Status: Accepted
- Date: 2026-12-07

## Context

The extension must list destinations from the app and send pages to it. The app must be able to open pages in Chrome, as Chrome tab groups.

## Decision

Use Chrome's native messaging. Chrome starts `mirantepages-host`, which relays JSON messages to the app's `QLocalServer`, reachable only by the same user. The extension keeps the connection open, so the app can also send requests to it.

## Alternatives

- **A local HTTP server** with a pairing token. Easier to debug, but an open port that any local program or web page can try.
- **A custom URL scheme.** One way only: the extension could not list destinations.

## Consequences

- Only the extension whose id is in the host manifest can start the host.
- The app must write the host manifest for Chrome, on each system.
- A host executable ships with the app.
