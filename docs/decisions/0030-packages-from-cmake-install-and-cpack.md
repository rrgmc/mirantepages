# 0030. Packages from `cmake --install` and CPack, as in Mirante

- Status: Proposed
- Date: 2026-12-07

## Context

M5 ships the app on macOS, Windows and Ubuntu. Each package must carry Qt and Qt WebEngine, the native messaging host next to the app, and the built Chrome extension ([decision 0018](0018-extension-loaded-unpacked-from-the-app.md)). Mirante already makes its packages with `cmake --install`, Qt's deploy script and CPack (its decisions 0098 and 0099).

## Decision

The packages are made as Mirante's: `cmake --install` lays out the app with Qt's deploy script, then CPack makes a DragNDrop `.dmg` on macOS, an NSIS setup on Windows and a `.deb` on Ubuntu. The code is copied from Mirante's `MiranteInstall.cmake` and trimmed.

- The deploy script also deploys `mirantepages-host`, as an additional executable.
- The macOS bundle is `Mirante Pages.app`, with the host in `Contents/MacOS` and the extension in `Contents/Resources/extension`.
- On Windows the app and the host are in `bin` of the install folder, and the extension in `extension`, beside `bin`.
- On Linux the app and the host are in `/opt/mirantepages/bin`, and the extension in `/opt/mirantepages/extension`, with a link in `/usr/bin`, a desktop file, icons and an AppArmor profile for Qt WebEngine's sandbox.
- A package check, copied from Mirante's `check-package.py`, fails when a file is missing from the install.

## Alternatives

- **Each system's own tools by hand** (`macdeployqt`, `windeployqt`, `dpkg-deb`). Three scripts to keep in step instead of one CMake file, and nothing Mirante has proven.
- **The extension next to `mirantepages.exe` on Windows**, in `bin\extension`. Windows and Linux would then differ, and `bin` holds Qt's files.

## Consequences

- One `cmake --install` and `cpack` make every package, locally and in the release workflow.
- The bundle's executable is `Mirante Pages`, so `task run` and the M4 checks use the new name.
- The app finds the extension from its own folder: `../extension` on Windows and Linux, `../Resources/extension` in the bundle.
