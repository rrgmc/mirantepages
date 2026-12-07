# 0017. The extension is for Chrome only

- Status: Accepted
- Date: 2026-12-07

## Decision

The extension and its native messaging host are made and tested for Google Chrome only. The app registers the host for Chrome only. Pages opened without the extension go to the system's default browser, whatever it is ([decision 0014](0014-open-in-browser-through-the-extension.md)).

## Alternatives

- **Every Chromium browser**, such as Edge, Brave and Vivaldi. Each needs its own registration path and its own testing.

## Consequences

- The registration paths are kept in one table per system, so other browsers can be added with a new decision.
