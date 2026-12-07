# 0024. Qt found through `QT_ROOT_DIR`, and Qt modules added when first used

- Status: Accepted
- Date: 2026-12-07

## Context

The build needs to find Qt 6.10 on each computer and in CI, without a local path in the repository. Mirante downloads Qt with its own scripts, `tools/setup-qt.sh` and `setup-qt.ps1`, through aqtinstall, so local and CI builds get Qt the same way. On the user's computer, Qt 6.10.3 is installed with the Qt Maintenance Tool instead.

[Architecture](../architecture.md#build) lists Qt WebEngine, Qt WebChannel and Qt Network, but M1 uses none of them.

## Decision

- The CMake presets set `CMAKE_PREFIX_PATH` from the environment variable `QT_ROOT_DIR`, such as `~/Qt/6.10.3/macos`. Each developer sets it once.
- CI installs Qt with `jurplel/install-qt-action`, which caches Qt and sets `QT_ROOT_DIR` itself.
- A Qt module is added to `find_package` and to CI in the milestone that first uses it, as Mirante did. M1 uses Core, Gui, Widgets, Svg and Test. WebEngine and WebChannel come in M3, and Network in M4.

## Alternatives

- **Mirante's download scripts.** They are not needed here, since local Qt comes from the Maintenance Tool, and they are more code to keep.
- **A path in `CMakeUserPresets.json`.** It still works for IDEs, since the file is not committed, but the command line and the Taskfile need the variable anyway.
- **All modules from the start.** CI would download and cache WebEngine, which is large, for milestones that do not use it.

## Consequences

- `cmake --preset` fails with a clear message when `QT_ROOT_DIR` is not set.
- CI and local builds may differ in how Qt was installed, but not in its version.
- Each milestone that adds a module updates `find_package`, CI and [architecture](../architecture.md#build).
