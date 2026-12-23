# Building Mirante Pages

You need:

- CMake 3.25 or newer;
- Ninja;
- a C++20 compiler: Xcode on macOS, Visual Studio 2022 with its C++ tools on Windows, or GCC on Linux;
- Qt 6.10.3, with its default parts, Qt SVG, and the modules Qt WebEngine, Qt WebChannel and Qt Positioning, as CI installs them;
- Node 22 with npm, to build the Chrome extension;
- Python 3, to check a package.

## Installing Qt

With [uv](https://docs.astral.sh/uv/) installed, the setup script of your system installs Qt with aqtinstall and prints the `QT_ROOT_DIR` to set. Qt goes into the folder `QT_ROOT` names, which projects and worktrees can share, or else into `.qt` in the checkout:

```sh
sh scripts/setup.sh                # macOS and Linux
pwsh -File scripts/setup.ps1       # Windows
```

Or install Qt 6.10.3 with the [Qt Maintenance Tool](https://doc.qt.io/qt-6/get-and-install-qt.html), or with [aqtinstall](https://github.com/miurahr/aqtinstall) by hand:

```sh
aqt install-qt mac desktop 6.10.3 clang_64 -m qtwebengine qtwebchannel qtpositioning qtimageformats                # macOS
aqt install-qt windows desktop 6.10.3 win64_msvc2022_64 -m qtwebengine qtwebchannel qtpositioning qtimageformats   # Windows
aqt install-qt linux desktop 6.10.3 linux_gcc_64 -m qtwebengine qtwebchannel qtpositioning qtimageformats          # Linux
```

With the Qt Maintenance Tool, choose Qt WebEngine, Qt WebChannel, Qt Positioning and Qt Image Formats under Qt 6.10.3. Qt Image Formats reads WebP icons; without it they read as nothing, with no error.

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
  libegl1 libfontconfig1 libfreetype6 libdbus-1-3 libxcb-cursor0 \
  libnss3 libnspr4 libxcomposite1 libxdamage1 libxrandr2 libxtst6 \
  libxkbfile1 libxshmfence1 libgbm1 libdrm2 libasound2t64 \
  libsecret-1-dev pkg-config
```

`libsecret-1-dev` and `pkg-config` are for QtKeychain, which keeps plugin secrets in the system's key store. macOS and Windows need nothing for it. To make the `.deb` package, also install `dpkg-dev`.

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
task extension                    # builds the Chrome extension into extension/dist
task package                      # makes the package of this system (see below)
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

## Packaging

A package carries the app, its native messaging host `mirantepages-host`, Qt with Qt WebEngine, and the built Chrome extension. See [decision 0030](docs/decisions/0030-packages-from-cmake-install-and-cpack.md). To make the package of the system you are on:

```sh
task package
```

It runs these steps, which can also be run by hand:

```sh
task extension                    # builds extension/dist
task test PRESET=release          # builds and tests the release preset
cmake --install build/release --component MirantePages --prefix build/release/install
python3 tools/check-package.py build/release/install
cd build/release && cpack && cd ../..
cmake -E rm -rf build/release/_CPack_Packages   # cpack's working folder, over 1 GB on macOS
```

`check-package.py` fails, naming each missing file, when the install lacks a part of the app, of Qt, of the extension or of the icons. It also fails when the extension's version differs from `VERSION`, which means `extension/dist` is stale. The install stops when `extension/dist` has no `manifest.json`. The cache variable `MP_EXTENSION_DIST` names another folder of the built extension.

`cpack` writes the package into `build/release`:

| System | Package | Installs |
|---|---|---|
| macOS | `mirantepages-X.Y.Z-macos.dmg` | `Mirante Pages.app`, with the host in `Contents/MacOS` and the extension in `Contents/Resources/extension` |
| Windows | `mirantepages-X.Y.Z-win64.exe`, an NSIS setup | `C:\Program Files\Mirante Pages`, with the app and the host in `bin` and the extension in `extension` |
| Linux | `mirantepages_X.Y.Z_amd64.deb` | `/opt/mirantepages`, with the app and the host in `bin` and the extension in `extension`; a link `/usr/bin/mirantepages`, a desktop file, the icons and an AppArmor profile for Qt WebEngine's sandbox |

Making the Windows setup needs [NSIS](https://nsis.sourceforge.io).

### Signing on macOS

The install signs the bundle last, with `tools/sign-macos.sh`. By default it signs ad hoc, which is enough to open the app on the Mac that made it. To sign with a Developer ID certificate from your keychain, with the hardened runtime, configure with its name:

```sh
cmake --preset release -DMP_MACOS_DISTRIBUTION_IDENTITY="Developer ID Application: <name> (<team id>)"
```

Notarising is a separate step, by hand. Make the disk image, then notarise and staple it with an App Store Connect API key:

```sh
cd build/release && cpack && cd ../..
MP_NOTARY_KEY=<path of the .p8 file> MP_NOTARY_KEY_ID=<key id> MP_NOTARY_ISSUER=<issuer id> \
  sh tools/notarise-macos.sh build/release/mirantepages-X.Y.Z-macos.dmg "<identity>"
```

## Releasing

Releases are made by `.github/workflows/release.yml` from a version tag. See [decision 0031](docs/decisions/0031-releases-from-a-version-tag.md).

1. Raise the version in `VERSION`, as `X.Y.Z`. The extension's version follows it.
2. Merge the fragments in `changelog.d/` into the section `## [X.Y.Z]` of `CHANGELOG.md` and delete them (`/personal-rules:release` does both), and commit it with `VERSION` on `master`. See [decision 0032](docs/decisions/0032-changelog-fragments.md).
3. Push the tag: `git tag vX.Y.Z && git push origin vX.Y.Z`. A prerelease is `vX.Y.Z-rc.N`. The workflow fails if X.Y.Z differs from `VERSION`.
4. The workflow builds, tests and checks the app on the three systems, signs and notarises the macOS disk image, and makes a draft release with the three packages and the changelog's section. Check the draft and try the packages.
5. Publish the draft on GitHub.

The signing job runs in the GitHub environment `release`, which holds five secrets. Create it once, in the repository's settings:

| Secret | Holds |
|---|---|
| `MACOS_CERTIFICATE_P12` | The Developer ID Application certificate with its private key, as a `.p12` file in base64 |
| `MACOS_CERTIFICATE_PASSWORD` | The password of the `.p12` file |
| `NOTARY_API_KEY` | The App Store Connect API key, the `.p8` file's contents |
| `NOTARY_API_KEY_ID` | The key's id |
| `NOTARY_API_ISSUER` | The key's issuer id |

Without the secrets, the macOS app is signed ad hoc and not notarised. The Windows setup is not signed.

## CI

Changes go into the branch `next`, through pull requests that start no CI, so the tests on your own computer are the only ones there. What you could not test goes into `untested.d/<branch>.md`, as its [README](untested.d/README.md) says. A batch of changes reaches `master` in one pull request, the **promotion**, which `/personal-rules:promote` makes when the owner asks ([decision 0108](docs/decisions/0108-an-integration-branch-with-promotions.md)).

`.github/workflows/ci.yml` builds and tests the `ci` preset, and checks the extension:

| Run | Systems |
|---|---|
| A pull request into `next`, or a push to any branch | None |
| A promotion: a pull request from `promote/<date>` into `master` | Linux, plus macOS with the label `ci:macos` and Windows with `ci:windows`, or every system with `ci:full` |
| Started by hand: `gh workflow run ci.yml --ref <branch>` | macOS, Windows and Linux |
| A release tag, through `release.yml` | macOS, Windows and Linux |

`master` takes changes only through pull requests whose `CI result` passed ([decision 0050](docs/decisions/0050-master-only-through-pull-requests.md)), and `CI result` fails on one that is not a promotion. Only the owner lets an urgent fix through, with the label `hotfix`; it is tested like a promotion.

A promotion of only documentation, the website in `site/`, `Taskfile.yml`, the scripts in `scripts/`, or the scripts in `tools/` that only the release or developers run builds nothing, and one of only the extension checks only the extension. The check `CI result` passes when every job passed or was skipped. When a new folder or job is added, update the path rules of the `changes` job in the same change.

CI can be paused ([decision 0107](docs/decisions/0107-ci-can-be-paused.md)) with the Actions variable `CI_PAUSED`, which `/personal-rules:ci-pause on` and `off` set and delete:

```sh
gh variable set CI_PAUSED --body on   # pause
gh variable delete CI_PAUSED          # resume
gh variable list                      # the state now
```

While it is `on`, no job starts on pull requests, in the merge queue, on `master` or on the daily run, and `CI result` counts as passed without testing anything, so test each change locally first. The website is not published either. A release still builds and tests every system, and so does a run started by hand. After resuming, `gh workflow run ci.yml --ref master` tests on every system what was merged meanwhile.

## The website

`site/` holds the project's page, <https://rrgmc.github.io/mirantepages/>, in plain HTML, CSS and JavaScript. `task site` assembles it in `build/site`, with the screenshots of `docs/images/` and the app's icon; open `build/site/index.html` to see it. `.github/workflows/pages.yml` publishes it when a change to it reaches `master`; while CI is paused, start it by hand with `gh workflow run pages.yml`. The page reads the latest release from GitHub, so a release needs no change to it; a change to what the README says about installing does.
