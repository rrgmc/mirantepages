# 0028. A bin folder in each build, as in Mirante

- Status: Accepted
- Date: 2026-12-07

## Context

M1 left out deployment: a build ran in place, finding Qt through its RPATH on macOS and Linux. Windows has no RPATH, so a Windows build starts only from a shell with Qt's `bin` folder on `PATH`. For the app that is a nuisance. For `mirantepages-host` it is a failure: Chrome starts the host with Chrome's own environment, so the host cannot find Qt's libraries, and the extension never connects. The M4 checks on Windows could not run.

Qt's `qt_standard_project_setup()` also builds every executable in the top build folder on Windows, for the same reason, so the host, which was placed in `src/`, was not next to the app there.

## Decision

Copy Mirante's `cmake/MiranteDeploy.cmake` as `cmake/MpDeploy.cmake`. Each build copies the app and the host to `<build>/bin` and runs the system's deploy tool on them: `windeployqt` on Windows, `macdeployqt` on the copied bundle on macOS, and on Linux a plain copy, since RPATH finds Qt. The copy in `bin` starts on its own, and Chrome can start its host. Unlike Mirante, it runs as a target of its own that depends on both executables, so a change to the host alone refreshes the copy. The macOS copy is not signed yet.

On Windows the host is built in the same folder as the app, the top build folder.

## Alternatives

- **Qt's `bin` folder on `PATH`.** Enough for the app started from a shell, but not for the host, which Chrome starts.
- **`windeployqt` in the build folder itself.** No second copy, but the tests in that folder would then load Qt from it, with only the plugins the app needs, and they need the offscreen platform.
- **Wait for the packages of M5.** The M4 checks on Windows need a host that Chrome can start now.

## Consequences

- On Windows, `task run` starts `build\<preset>\bin\mirantepages.exe`, and the M4 checks on Windows use that copy, so the host's manifest names `build\<preset>\bin\mirantepages-host.exe`.
- Each build that changes the app or the host runs the deploy tool: a few seconds on Windows after the first time, and about 350 MB in `bin`, mostly Qt WebEngine.
- The packages of M5 can start from the same step.
