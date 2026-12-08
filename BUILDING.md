# Building Mirante Pages

Mirante Pages is in early development. You need:

- CMake 3.21 or newer;
- Ninja;
- a C++17 compiler: Xcode on macOS, Visual Studio 2022 with its C++ tools on Windows, or GCC on Linux;
- Qt 6.10.3, with its default parts and the modules Qt WebEngine, Qt WebChannel and Qt Positioning.

## Installing Qt

Install Qt 6.10.3 with the [Qt Maintenance Tool](https://doc.qt.io/qt-6/get-and-install-qt.html), or with [aqtinstall](https://github.com/miurahr/aqtinstall):

```sh
aqt install-qt mac desktop 6.10.3 clang_64 -m qtwebengine qtwebchannel qtpositioning                # macOS
aqt install-qt windows desktop 6.10.3 win64_msvc2022_64 -m qtwebengine qtwebchannel qtpositioning   # Windows
aqt install-qt linux desktop 6.10.3 linux_gcc_64 -m qtwebengine qtwebchannel qtpositioning          # Linux
```

Then set the environment variable `QT_ROOT_DIR` to the Qt folder. The presets pass it to CMake. For example:

| System | Folder |
|---|---|
| macOS | `~/Qt/6.10.3/macos` |
| Windows | `C:\Qt\6.10.3\msvc2022_64` |
| Linux | `~/Qt/6.10.3/gcc_64` |

Without `QT_ROOT_DIR`, CMake stops and says what to set. See [decision 0024](docs/decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md).

On Linux, Qt also needs a few system packages. On Ubuntu 24.04:

```sh
sudo apt-get install ninja-build libxkbcommon-dev libxkbcommon-x11-0 libgl1-mesa-dev \
  libegl1 libfontconfig1 libfreetype6 libdbus-1-3 libxcb-cursor0
```

## Building and testing

There are three presets:

| Preset | Build |
|---|---|
| `dev` | Debug |
| `release` | Release |
| `ci` | Release, with warnings as errors and no precompiled headers, as in CI |

Each preset builds in `build/<preset>`. To configure, build and test a preset:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

On Windows, run these commands from a Developer Command Prompt for VS 2022 (x64), so that Ninja finds the MSVC compiler.

With [Task](https://taskfile.dev) installed, the common commands are the same on every system:

```sh
task                              # lists the tasks
task build                        # builds the dev preset
task test                         # builds the dev preset and runs its tests
task test PRESET=release          # the same for another preset
task run                          # builds the dev preset and starts the app
task run -- --workspace <folder>  # passes arguments on to the app
task clean                        # removes the build folder of the preset
```

The tests run on Qt's offscreen platform, so they open no windows. On Windows, put Qt's `bin` folder on `PATH` before `ctest`, so the tests find Qt's libraries.

Each build also makes `build/<preset>/bin`, a copy of the app and of `mirantepages-host` that starts without Qt on `PATH`, made with `windeployqt` on Windows and `macdeployqt` on macOS. On Windows, `task run` starts that copy, and Chrome can start its host. See [decision 0028](docs/decisions/0028-bin-folder-as-in-mirante.md).

On macOS, CMake may warn that Qt has not been tested with your version of the macOS SDK. This happens when Xcode is newer than Qt 6.10.3. The warning is expected, and the build still works.

## Compiling faster

If [ccache](https://ccache.dev) is installed, the build uses it, so worktrees and presets share what they have compiled. To share it between worktrees at different paths, tell it once where they live, with the parent folder of all of them:

```sh
ccache --set-config base_dir=<parent folder>
```

To compile without ccache, configure with `-DMP_CCACHE=OFF`.

## CI

`.github/workflows/ci.yml` builds and tests the `ci` preset on macOS, Windows and Linux for each push that changes more than documentation. It can also be started by hand from the Actions tab.
