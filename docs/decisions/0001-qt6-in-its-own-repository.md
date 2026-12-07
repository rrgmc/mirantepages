# 0001. Qt 6 in its own repository, copying from Mirante

- Status: Accepted; the Qt version superseded by [0023](0023-qt-6-10.md)
- Date: 2026-12-07

## Context

The app needs embedded web pages with separate logins, a sidebar tree and file storage. Mirante already solves these in Qt 6, and its author knows that code well.

## Decision

Build Mirante Pages with Qt 6.8 LTS, Qt Widgets and Qt WebEngine, in C++17 with CMake, in its own repository. Copy and simplify the parts of Mirante that apply. Do not link `mirante-core`.

## Alternatives

- **Build on `mirante-core` as a library.** Less code, but every change would follow Mirante's module interface and release cycle, and most of the core (dashboards, modules, status cache) does not apply.
- **Electron with TypeScript.** Real Chromium and the same language as the extension, but no reuse of Mirante's code, and a larger app.
- **Tauri.** Small, but it uses the system's web view, which handles several pages per window and separate logins poorly.

## Consequences

- Proven code for profiles, memory, sync and packaging is available from the start.
- Fixes in Mirante do not reach Mirante Pages by themselves; they are copied by hand when useful.
- Sign-in limits of embedded browsers apply, as in Mirante.
