# 0009. macOS, Windows and Linux

- Status: Accepted
- Date: 2026-12-07

## Decision

Build, test and package for macOS, Windows and Linux, as Mirante does. Code that differs per system lives in `src/platform/`. CI runs on all three.

## Consequences

- The native messaging host must be registered three ways, and Chrome found three ways.
- Packaging and signing follow Mirante's workflows.
