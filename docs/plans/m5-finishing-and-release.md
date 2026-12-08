# M5 code plan: finishing and release

This plan implements [milestone M5](../roadmap.md#m5-finishing-and-release). It builds on M4, which connects the app and the Chrome extension.

M5 finishes the app and ships it:

- The `Ctrl+K` switcher, and a check of every keyboard shortcut in [ui](../ui.md).
- Freezing the pages of hidden windows.
- The app icon, drawn as the extension's.
- Packages for macOS, Windows and Ubuntu, each with the host and the built extension, and a release workflow on version tags.
- Settings > Install the Extension…, which shows the steps.
- A README with installation and first steps.
- File > New Workspace…, which the packaged app needs to be usable.

## Headers

The headers that task T0 commits are the reference. They say what each class does. This plan says how the parts fit, and the rules that the headers do not. Where they differ, the headers are right.

## Changes to the documents

T0 makes these changes:

- **[Decision 0029](../decisions/0029-freeze-pages-of-minimised-windows-and-a-hidden-app.md)**: a window is hidden while it is minimised, and every window while the app is hidden.
- **[Web views](../web-views.md#memory-policy)**: the freezing rule names minimised windows and links decision 0029.
- **[UI](../ui.md#switcher)**: what the switcher lists and how it ranks; View > Go To… holds `Ctrl+K`.
- **[Architecture](../architecture.md)**: the new classes and files; the install layout and the Linux host in `/opt/mirantepages/bin`.
- **[Browser extension](../browser-extension.md)**: the extension folder on Windows, beside `bin`, and the Linux host's path.
- **Decisions [0030](../decisions/0030-packages-from-cmake-install-and-cpack.md) and [0031](../decisions/0031-releases-from-a-version-tag.md)**: the packages and the releases.

## Source layout

```
src/core/FuzzyMatch.{h,cpp}          copied from Mirante
src/ui/Switcher.{h,cpp}              the Ctrl+K switcher, adapted from Mirante's QuickSwitcher
src/web/PageFreezer.{h,cpp}          adapted from Mirante
src/ui/InstallExtensionDialog.{h,cpp}  Settings > Install the Extension…
src/platform/base/AppFolders.{h,cpp} where the packaged extension is
src/platform/AppIcon.{h,cpp}          the window icon, adapted from Mirante
cmake/MpInstall.cmake                install and CPack, adapted from Mirante
resources/app/                       the icons and the Windows resource file
resources/linux/, resources/macos/   adapted from Mirante
tools/                               the icon tool, the macOS scripts, the package check
.github/workflows/release.yml        the release workflow
CHANGELOG.md
tests/core/tst_fuzzy_match.cpp       copied from Mirante
tests/ui/tst_switcher.cpp
tests/web/tst_page_freezer.cpp
tests/ui/tst_install_extension_dialog.cpp
tests/platform/tst_app_folders.cpp
```

Changed: `MainWindow`, `DetachedWindow`, `SettingsDialog`, `README.md`, and the build and packaging files of part 4.

## Part 1: the switcher

### FuzzyMatch

Copied from Mirante's `src/core/FuzzyMatch.{h,cpp}` without changes but the namespace. Its tests come from Mirante's `tests/core/tst_fuzzy_match.cpp`.

### Candidates

`Switcher::candidates()` walks the model as the sidebar sorts it, so the order of an empty query is the sidebar's order:

- Every tab group of every task whose task and project are not in the trash. Its label is `displaynames::tabGroupName()`. Its detail is "Group › Project › Task".
- Every item of those tab groups. Its label is `displaynames::itemTitle()`. Its address is the kind's address of the item, the saved address for a web page, empty for a note. Its detail is "Project › Task › Tab group".
- Entries of done and archived tasks are `closed`. They are listed, since the user may look for an old tab group, but after open ones at equal scores, and dimmed.
- The Inbox and its entries are not listed.

### Ranking

`rank()` scores each entry with `fuzzyMatch()` against the label. For an item it also scores the address, minus 32, and keeps the better of the two. The rows show the matched characters of the label in bold; an entry matched by its address shows no bold characters and shows its address dimmed after the detail. At equal scores: open before closed, tab groups before items, then by label and detail, ignoring case. At most 200 rows are listed.

### The popup

As Mirante's `QuickSwitcher`, copied and adapted:

- A `QFrame` child of the window it shows over, centred near the top. `popup(window)` reparents it when the window changes, so one switcher serves the main window and the detached windows.
- The line edit keeps the focus. Up, Down, Page Up, Page Down move the selection; Enter chooses; Escape hides. A click on a row chooses it. The switcher hides when the focus moves out.
- Each row shows a small dimmed kind tag ("Tab group" or "Item"), the label, then the detail, dimmed. A tab group's row shows its colour dot before the tag; an item's row shows its kind's icon. A closed entry is dimmed as a whole.
- The placeholder text is "Go to a tab group or a page…".

### MainWindow

- View > **Go To…**, `Ctrl+K`, with `Qt::ApplicationShortcut`, so it works in detached windows too. It opens the switcher over the active window when that is the main window or a detached window, else over the main window.
- `activated` calls `MainWindow::openTabGroup(tabGroupId, itemId)`, which shows the tab group where it is open, or opens it in the main window, at that item.

## Part 2: keyboard shortcuts

Every shortcut in [ui](../ui.md) exists from M2 to M4, except `Ctrl+K`. T2 checks each against the code and fixes what differs, and the [checks list](m5-checks.md) has one box per shortcut, since Qt Test cannot press keys through a web page.

## Part 3: freezing pages

### PageFreezer

Adapted from Mirante's `src/web/PageFreezer`, which freezes all windows at once and thaws all at once. Here it works per window:

- `freeze(window)` finds the `QWebEngineView`s in the window, and for each page not yet followed: marks it not visible with `QWebEnginePage::setVisible(false)`, follows `recommendedStateChanged`, and sets `Frozen` when Chromium recommends `Frozen` or `Discarded`. `Discarded` is never used.
- `thaw(window)` stops following the window's pages, sets each one that is not active back to `Active`, and sets each page visible again only if its view is visible, so the hidden tabs of a shown window stay hidden to Chromium.
- A page deleted while frozen is forgotten: the freezer holds `QPointer`s.

### When windows freeze

`MainWindow` owns one `PageFreezer` for all windows.

- **Minimised.** A `WindowStateChange` of the main window, or of a detached window, which the main window watches with an event filter, freezes that window when it becomes minimised, and thaws it when it is no longer minimised, unless the app is hidden.
- **App hidden.** `QGuiApplication::applicationStateChanged` to `Qt::ApplicationHidden` freezes every window. Leaving `Qt::ApplicationHidden` thaws every window that is not minimised.
- A detached window that closes is thawed first, so its pages are not left followed.
- Staged loading goes on while a window is hidden. Pages made then are frozen at the next `freeze()` of that window, as decision 0029 says.

## Part 4: the app icon and the packages

Most of this part is copied from Mirante: `cmake --install` with Qt's deploy script, CPack, the macOS signing scripts, the package check and the release jobs. Mirante has no host executable and no extension; those are the additions. Its modules, translations, editions, updater, sign-in start, `MiranteRelease.cmake`, `build.ps1`, `setup-qt.*`, `release-macos.sh`, `release-tag.yml`, `tag-release.yml`, `update-app.yml` and changelog fragments are left out. See decisions [0030](../decisions/0030-packages-from-cmake-install-and-cpack.md) and [0031](../decisions/0031-releases-from-a-version-tag.md).

Mirante's files are in `mirante-core`: `cmake/MiranteInstall.cmake`, `resources/app/mirante.rc.in`, `resources/linux/`, `resources/macos/webengine.entitlements`, `tools/sign-macos.sh`, `tools/notarise-macos.sh`, `tools/package-macos.sh`, `tools/check-package.py`, `tools/make-macos-icon.sh` (for the icon grid), `.github/workflows/build-app.yml`, `.github/workflows/release-app.yml`, and `setAppIcon()` in `src/platform/Platform.cpp`. Each copied file starts with a comment that names its source.

### Names

| What | Value |
|---|---|
| App name | Mirante Pages |
| Executable | `mirantepages`; in the macOS bundle, `Mirante Pages` |
| Bundle | `Mirante Pages.app`, identifier `com.rrgmc.mirantepages` |
| Host | `mirantepages-host`, host name `com.rrgmc.mirantepages`; signed on macOS as `com.rrgmc.mirantepages.host` |
| Install component | `MirantePages` |
| CPack package name | `mirantepages`; install folder and display name "Mirante Pages" |
| Files | `mirantepages-X.Y.Z-macos.dmg`, `mirantepages-X.Y.Z-win64.exe`, `mirantepages_X.Y.Z_amd64.deb` |
| Disk image volume | Mirante Pages |

### The icon

`extension/tools/make-icons.mjs` moves to `tools/make-icons.mjs`, since it now serves the app too. It still uses only Node's own modules. `task icons` runs it.

- `draw(size, margin)` draws the shapes relative to the rounded square. With the extension's margin, 0.0625, the extension's four PNG files stay byte for byte the same: `git diff extension/icons` shows nothing.
- **macOS** uses the macOS icon grid, as Mirante's `make-macos-icon.sh` does: the square fills 824 of 1024 pixels, 100 in from each edge, with a corner radius of about 0.225 of its side.
- **Windows and Linux** use the extension's margin.
- The tool writes:
  - `extension/icons/icon-{16,32,48,128}.png`, unchanged;
  - `resources/app/icons/mirantepages-{16,24,32,48,64,128,256,512}.png`, for Linux and the window icon;
  - `resources/app/mirantepages.ico`, with PNG entries of 16, 20, 24, 32, 40, 48, 64 and 256 pixels;
  - `resources/app/mirantepages.icns`, with PNG entries `icp4`, `icp5`, `ic07`, `ic08`, `ic09`, `ic10`, `ic11`, `ic12`, `ic13` and `ic14`. It is checked once on macOS with `iconutil --convert iconset`; if `iconutil` refuses it, the tool writes an iconset and calls `iconutil` on macOS instead, as Mirante's script does.
- The generated files are committed. The build does not run Node.
- **In the build:**
  - Windows: `resources/app/mirantepages.rc.in`, adapted from `mirante.rc.in`, sets `IDI_ICON1` and the version block ("Mirante Pages", `mirantepages.exe`, the version from `PROJECT_VERSION_*`).
  - macOS: the `.icns` goes into `Resources`, with `MACOSX_BUNDLE_ICON_FILE mirantepages.icns`, and `OUTPUT_NAME "Mirante Pages"`.
  - At run time, `platform::setAppIcon()` sets the window icon from the PNG files, compiled in as `:/app/mirantepages-<size>.png`. It does nothing on macOS. `main.cpp` calls it, and on Linux also `QGuiApplication::setDesktopFileName("mirantepages")`, so Wayland matches the window to the desktop file.

### Install layout

| | macOS (prefix `.`) | Windows (prefix `.`) | Linux (prefix `/`) |
|---|---|---|---|
| App | `Mirante Pages.app/Contents/MacOS/Mirante Pages` | `bin/mirantepages.exe` | `opt/mirantepages/bin/mirantepages` |
| Host | `Mirante Pages.app/Contents/MacOS/mirantepages-host` | `bin/mirantepages-host.exe` | `opt/mirantepages/bin/mirantepages-host` |
| Extension | `Mirante Pages.app/Contents/Resources/extension` | `extension` | `opt/mirantepages/extension` |
| Icon | `Contents/Resources/mirantepages.icns` | in the `.exe` | `usr/share/icons/hicolor/<n>x<n>/apps/mirantepages.png` |
| Other | `LICENSE` | `LICENSE`, the Visual C++ runtime in `bin` | `opt/mirantepages/LICENSE`, the `usr/bin/mirantepages` link, `usr/share/applications/mirantepages.desktop`, `etc/apparmor.d/mirantepages` |

Qt WebEngine is placed as in Mirante: macdeployqt copies `QtWebEngineCore.framework` with its helper, signed with `webengine.entitlements`; windeployqt puts `QtWebEngineProcess.exe` in `bin` with `resources` and the locales; Qt's generic deploy makes `lib`, `libexec/QtWebEngineProcess`, `plugins`, `resources`, the locales and `bin/qt.conf` on Linux.

### CMake

`cmake/MpInstall.cmake` is adapted from `MiranteInstall.cmake`. The root `CMakeLists.txt` includes it and calls `mp_add_install(mirantepages mirantepages-host)` and `mp_add_package()` after `add_subdirectory(host)`.

- **`mp_add_install(app host)`:**
  - installs the app (`BUNDLE DESTINATION .` on macOS, `bin` elsewhere, `/opt/mirantepages/bin` on Linux), the host into the app's folder (the bundle's `Contents/MacOS` on macOS), and `LICENSE`;
  - installs the extension from the cache path `MP_EXTENSION_DIST`, by default `extension/dist`, to the place in the table. An `install(CODE)` fails first, with a clear message, when its `manifest.json` is missing;
  - generates the deploy script with `qt_generate_deploy_script()` and its own `CONTENT`, since `qt_generate_deploy_app_script()` cannot take a second executable. The content calls `qt_deploy_runtime_dependencies()` with the app (`"Mirante Pages.app"` on macOS, else `$<TARGET_FILE:app>`), the host in `ADDITIONAL_EXECUTABLES` (relative to the prefix on macOS), `GENERATE_QT_CONF` on Windows and Linux, `NO_TRANSLATIONS`, and on Windows Mirante's `DEPLOY_TOOL_OPTIONS`;
  - sets `INSTALL_RPATH @executable_path/../Frameworks` on the host on macOS;
  - keeps Mirante's Linux prefix and `DESTDIR` handling around the deploy script, the removal of `libqtposition_nmea.so`, Windows' `InstallRequiredSystemLibraries`, and the Linux desktop file, icons, AppArmor profile and `/usr/bin` link;
  - on macOS, last, runs `sh tools/sign-macos.sh "<prefix>/Mirante Pages.app" <identity> resources/macos/webengine.entitlements`. The identity is the cache variable `MP_MACOS_DISTRIBUTION_IDENTITY`; empty signs ad hoc with `-`.
- **`mp_add_package()`**: Mirante's CPack settings with the names above. NSIS on Windows, DragNDrop on macOS, DEB on Linux with `DEB-DEFAULT` file names, `shlibdeps`, the private library folder, `postinst` and `prerm`. NSIS keeps only the icons, a "Run Mirante Pages" finish option that starts the app through `explorer.exe`, so it runs as the user who registers the host in `HKCU`, and uninstall before install. The sign-in checkbox, its registry reads, the Portuguese texts and the copy of CPack's NSIS template are left out.
- **`host/CMakeLists.txt`**: the host's output folder is the bundle's `Contents/MacOS` on macOS (`$<TARGET_BUNDLE_CONTENT_DIR:mirantepages>/MacOS`), and `CMAKE_RUNTIME_OUTPUT_DIRECTORY` when it is set, else `src`, elsewhere. `qt_standard_project_setup()` sets that folder on Windows, so today the app and the host may build into different folders there.
- **`src/platform/base/CMakeLists.txt`** defines `MP_EXTENSION_DIST_DIR` privately on `mp_platform_base`, the source tree's `extension/dist`.

`sign-macos.sh` is copied and also signs `Contents/MacOS/mirantepages-host`, before the app, with the hardened runtime, a timestamp, the identifier `com.rrgmc.mirantepages.host` and no entitlements. Mirante's script signs no second executable, and notarisation would refuse it.

### Checking the layout

`tools/check-package.py`, adapted from Mirante's, finds the layout from `Mirante Pages.app`, `bin/mirantepages.exe` or `opt/mirantepages`, and fails naming each missing file:

- every system: the app, the host, `qt.conf` where Qt makes one, Qt Core, Network and WebEngineCore, the WebEngine helper and `qtwebengine_resources.pak`, the platform plugin, `qsvg` and `qsvgicon`, `qtwebengine_locales/en-US.pak` on Windows and Linux, `LICENSE`, and the extension's `manifest.json`, `background.js`, `popup/popup.html`, `import/import.html` and `icons/icon-128.png`;
- the extension's manifest carries `key`, and its `version` equals `VERSION`, which catches a stale `dist`;
- macOS: `mirantepages.icns`, and the Info.plist's `CFBundleIdentifier` and `CFBundleIconFile`;
- Linux: each icon, the desktop file, the AppArmor profile and the `/usr/bin` link.

A workflow step also starts the installed host with standard input closed: it must end at once with 0, which shows its libraries load. On macOS, `otool -L` and `otool -l` of the host must name no folder of the runner's Qt.

### Tasks and CI

- **`task package`**: `task extension`; build and test `PRESET=release`; remove and reinstall `build/<preset>/install`; `check-package.py`; `cpack` in `build/<preset>`. On macOS without a signing identity, the bundle is signed ad hoc, and the `.dmg` opens on that Mac.
- **`task icons`** runs `node tools/make-icons.mjs`.
- **`task run`** opens `build/<preset>/src/Mirante Pages.app` on macOS, and the executable where the build puts it elsewhere.
- **`ci.yml`**: the extension job uploads `extension/dist` as `extension-dist`. The C++ jobs need it, and after the tests install, run `check-package.py` and start the host. On Windows they check that the app and the host are in one build folder. They make no packages.

### Release workflow

`.github/workflows/release.yml` joins Mirante's `build-app.yml` and `release-app.yml`. Triggers: a push of a tag `v*`, and `workflow_dispatch` on any branch, which makes packages as artifacts and publishes nothing. Permissions are `contents: read`, and `contents: write` for the publish job only. Concurrency is `release-${{ github.ref }}`, never cancelled.

1. **prepare** (ubuntu-24.04): a tag must match `^v(X.Y.Z)(-rc.N)?$` with X.Y.Z equal to `VERSION`. Outputs the version, the tag and `prerelease`.
2. **extension** (ubuntu-24.04, Node 22): `npm ci`, `npm run typecheck`, `npm test`, `npm run build`; uploads `extension-dist`.
3. **build** (macos-15, windows-2022, ubuntu-24.04): downloads `extension-dist` into `extension/dist`; installs Qt and the tools as `ci.yml` does, with `dpkg-dev` on Linux and NSIS on Windows; `cmake --preset ci`, universal on macOS (`-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64`); build; tests with `QTWEBENGINE_DISABLE_SANDBOX=1`; install, `check-package.py` and the host start. Linux and Windows run `cpack` and upload `mirantepages-Linux` and `mirantepages-Windows`. macOS uploads the install as a tar file, which keeps the frameworks' links, in `mirantepages-macOS-bundle`. ccache reads the CI cache and saves nothing. No secrets.
4. **sign-macos** (macos-15): copied from Mirante's job, with its actions pinned to the same commits. It checks out `tools` and `resources/macos` only, without credentials, and runs nothing from the build. For a tag it runs in the environment `release`. With the secrets it imports the certificate into a temporary keychain, signs with `sign-macos.sh`, makes the image with `package-macos.sh`, notarises with `notarise-macos.sh`, and deletes the keychain in an `always()` step. Without them it signs ad hoc. It uploads `mirantepages-macOS`.
5. **publish** (ubuntu-24.04, tags only): downloads the packages, takes the notes from the `## [X.Y.Z]` section of `CHANGELOG.md` with Mirante's lines, else `--generate-notes`, and runs `gh release create "$TAG" --verify-tag --draft --title "Mirante Pages $TAG"`, with `--prerelease` for `-rc`.

The secrets, in the environment `release`, keep Mirante's names: `MACOS_CERTIFICATE_P12`, `MACOS_CERTIFICATE_PASSWORD`, `NOTARY_API_KEY`, `NOTARY_API_KEY_ID`, `NOTARY_API_ISSUER`. The scripts read them as `MP_NOTARY_KEY` (the path of the `.p8` file), `MP_NOTARY_KEY_ID` and `MP_NOTARY_ISSUER`. Windows needs none.

`CHANGELOG.md` is new, in the Keep a Changelog format, with a `## [0.1.0]` section written by hand at release.

## Part 5: Install the Extension…

- **`platform::packagedExtensionFolder()`**, `extensionFolder()` and `runsFromTemporaryPlace()`, in `src/platform/base/AppFolders`, as their header says. A dev build points Chrome at `extension/dist`, as the M4 checks do, so a rebuilt extension needs only a reload in Chrome.
- **`InstallExtensionDialog`** shows:
  - "Mirante Pages comes with its Chrome extension. Load it in Chrome once:" and the two steps of [browser extension](../browser-extension.md#installing-the-extension);
  - the folder, as selectable text, with **Show Folder** and **Copy Address** (`chrome://extensions`);
  - a note that Chrome loads the extension from this folder each time it starts, so an update of the app updates it, and Chrome may remind that developer mode extensions are on;
  - when the folder has no `manifest.json`: "The extension was not found in this folder. In a build from the source code, run task extension." Show Folder is then disabled;
  - when the app runs from a temporary place: "Move Mirante Pages to Applications first, then open this again." above the steps.
  - It closes with Close.
- **`SettingsDialog`** gains an **Install the Extension…** button in the extension's section, which opens the dialog over Settings with `platform::extensionFolder(QCoreApplication::applicationDirPath())`.

## Part 6: the README

`README.md` keeps its first paragraph and adds:

- **Installation**, per system: the package to download from the GitHub releases, and where it installs. On macOS, the `.dmg`; on Windows, the setup; on Ubuntu, the `.deb` with `sudo apt install ./mirantepages_<version>_amd64.deb`.
- **Installing the extension**: Settings > Install the Extension…, then the two steps of [browser extension](../browser-extension.md#installing-the-extension).
- **First steps**: open the sample workspace or a new folder; create a group, a project, a task and a tab group; add pages; send pages from Chrome; `Ctrl+K`.
- **Syncing** the workspace folder with Dropbox, iCloud Drive or Syncthing, and that logins stay on each computer.
- **Building** points to `BUILDING.md`. **Documentation** points to `docs/`. **License**: MIT.

`BUILDING.md` drops "early development", names Qt WebEngine and the modules CI installs, and adds the packaging tasks of part 4.

## Part 8: New Workspace…

The app can open a workspace and the read-only sample, but it cannot make a new workspace, so a packaged app could not be used. Mirante has File > New Workspace…; it is copied here, without Mirante's root dashboard, Rename… and Move….

- **`store::createWorkspace(dir, name, error)`**, adapted from Mirante's `src/core/Store.cpp`, as its header says. It writes `workspace.mirantepages` with `QSaveFile`, through the same JSON conversion as `Store`, with `schemaVersion`.
- **File > New Workspace…** (`Ctrl+N`), first in the File menu: chooses a folder with `QFileDialog::getExistingDirectory()`. A folder that is already a workspace opens. Otherwise the app asks for a name, with the folder's name filled in, makes the folder a workspace and opens it. A new workspace starts with one group, "Default", with the first group colour, so the first project has somewhere to go.
- When the folder cannot be made a workspace, the warning bar says why, as a refused workspace does.
- **[UI](../ui.md)** gets a "Workspaces" note under Main window: File > New Workspace…, Open Workspace…, Open Recent and Open Sample Workspace, and that the sample is read-only.
- **Tests**: `tst_store_write` (or a new `tst_create_workspace`) for `createWorkspace()`: the file, its id, name and profile, a folder that does not exist, a folder that is already a workspace, other files left alone; `tst_main_window`: creating a workspace through `MainWindow` with the folder and name answered by the test, the "Default" group, and the warning on failure. The dialogs are replaceable as `setConfirm()` is.

## Part 7: tests

- **core**: `tst_fuzzy_match`, copied from Mirante.
- **ui**: `tst_switcher`: candidates leave out the trash and mark closed tasks; ranking by label and by address, the address penalty, the tie order; Enter, a click and Escape; `activated` opens the tab group at the item through `MainWindow`; `Ctrl+K` in a detached window shows the switcher there. `tst_install_extension_dialog`: the folder text, the copy button puts `chrome://extensions` on the clipboard, Show Folder calls a replaceable opener, a missing folder disables it and says so.
- **platform**: `tst_app_folders`: a bundle path, a plain folder, Windows and Linux, the fallback to the source tree, a disk image and a translocated path.
- **web**: `tst_page_freezer`, with `WebTestMain.h`: a loaded page in a window is frozen and not visible after `freeze()`, active after `thaw()`, visible again only when its view is visible; a page deleted while frozen; a second `freeze()` adds a new view; `thaw()` of another window leaves the first frozen.
- **ui**: `tst_main_window` gains: minimising a window freezes it and restoring thaws it, by sending `WindowStateChange` events, since the offscreen platform does not minimise.

## Tasks for parallel work

As in M1 to M4, with M1's [rules](m1-app-skeleton.md#rules), [roles](m1-app-skeleton.md#roles) and [brief](m1-app-skeleton.md#brief-for-an-agent), with "m1" read as "m5". Every compile runs as `gobuild cmake --build --preset dev -j 6`, so only one compile runs on the machine at a time.

| Task | Branch | Work | Owns | Needs | Effort |
|---|---|---|---|---|---|
| T0 | `m5-finishing-and-release` | Every header of this plan, with stubs that compile. The document changes and decisions. | everything it creates; afterwards the headers belong to the coordinator | none | coordinator |
| T1 | `m5-switcher` | Part 1 but `MainWindow`, with its tests. | `src/core/FuzzyMatch.cpp`, `src/ui/Switcher.cpp`, `tests/core/tst_fuzzy_match.cpp`, `tests/ui/tst_switcher.cpp` | T0 | medium |
| T2 | `m5-freezer` | Part 3, the `MainWindow` part of part 1, and part 2, with their tests. | `src/web/PageFreezer.cpp`, `src/ui/{MainWindow,DetachedWindow}.cpp`, `tests/web/tst_page_freezer.cpp`, `tests/ui/tst_main_window.cpp`, and any file part 2 must fix | T0 | high |
| T3 | `m5-icon` | The icon of part 4. | `tools/make-icons.mjs`, `extension/tools/`, `extension/icons/`, `resources/app/`, `src/platform/AppIcon.cpp`, `src/CMakeLists.txt`, `src/main.cpp` | T0 | medium |
| T4 | `m5-packages` | The CMake, install, signing scripts, package check and Taskfile of part 4. | root `CMakeLists.txt`, `cmake/`, `host/CMakeLists.txt`, `src/platform/base/CMakeLists.txt`, `resources/linux/`, `resources/macos/`, `tools/*.sh`, `tools/check-package.py`, `Taskfile.yml`, `BUILDING.md` | T0 | high |
| T5 | `m5-install-dialog` | Part 5, with its tests. | `src/platform/base/AppFolders.cpp`, `src/ui/{InstallExtensionDialog,SettingsDialog}.cpp`, `tests/platform/tst_app_folders.cpp`, `tests/ui/tst_install_extension_dialog.cpp`, `tests/ui/tst_settings_dialog.cpp` | T0 | medium |
| T6 | `m5-release` | The workflows and the changelog of part 4. | `.github/`, `CHANGELOG.md` | T0 | medium |
| T8 | `m5-new-workspace` | Part 8, with its tests. | `src/core/Store.cpp` (`createWorkspace()` only), `src/ui/MainWindow.cpp`, `docs/ui.md`, `tests/core/tst_create_workspace.cpp`, `tests/ui/tst_main_window.cpp` | T2 merged | medium |
| T7 | none | The coordinator: merge, build and test both presets, `task package` on macOS, the README, the review, the roadmap, the checks list. | any | all | coordinator |

**Waves.** Wave 1: T1 to T6 at once. Wave 2: T8, once T2 is merged, since both change `MainWindow`. Then T7. T3 changes `src/CMakeLists.txt`, which T4 needs for the bundle's name: T4 assumes `Mirante Pages.app` and the coordinator checks the two together after the merge.

## Checking

- **Automatic:** the tests above, in the `dev` and `release` presets on macOS, and the `ci` preset on macOS, Windows and Linux once the user pushes. The package check of part 4 on each system.
- **Review:** a review agent at high effort reads the milestone's diff and this plan, and lists problems. The coordinator fixes or answers each one.
- **By hand:** [m5-checks.md](m5-checks.md).

## Out of scope

- An updater inside the app.
- The Chrome Web Store (decision 0018).
- Translations (decision 0011).

## Changes during implementation

These were decided while M5 was built.

- **Freezing.** Qt refuses to freeze a page that Chromium sees as visible. Minimising a window already hides its pages, through the hide events Qt sends to its children; hiding the app does not. The freezer still marks every page hidden itself, which is harmless when minimised. `freeze()` takes only the views whose top-level window is the one given, so a sign-in dialog's page is left alone. Decision 0029 and the header say so.
- **The switcher** is made at first use. It goes back to the main window before a detached window that holds it closes, so it is not deleted with it. With an empty query, `rank()` keeps the candidates' order with closed entries last, and returns every match; the popup shows at most 200 rows.
- **Shortcuts.** Every shortcut in [ui](../ui.md) was already in the code. The document gains the ones it left out: `Ctrl+PageDown` and `Ctrl+PageUp`, Cmd+Option+Right and Left on macOS, and `Backspace` in the Inbox on macOS. On Linux, `Ctrl+K` in a focused text field deletes to the end of the line, as editing keys come first.
- **The icon tool** draws the square with a margin and a radius per target, so the extension's PNG files are unchanged. `iconutil` accepts the `.icns` written directly, so the fallback was not needed. The PNG files are compiled into `mp_platform`, so its tests load them.
- **The host's build folder** on Windows is `CMAKE_RUNTIME_OUTPUT_DIRECTORY`, which `qt_standard_project_setup()` sets to the top build folder there; the app is built there too. Master made the same change, with `cmake/MpDeploy.cmake` and [decision 0028](../decisions/0028-bin-folder-as-in-mirante.md), while M5 was built; after merging it, `task run` on Windows starts the copy in `bin`, and M5's decisions were renumbered 0029 to 0031.
- **The macOS disk image** made by CPack does not ask to accept the license, as `package-macos.sh`'s does not. Ad hoc signing signs with `--deep`, then signs the host again with its identifier, then seals the app again.
- **The desktop file** adds `StartupWMClass=mirantepages`, and `postinst` also refreshes the icon cache.
- **`check-package.py`** runs on Python 3.8, which this Mac has.
- **Install the Extension…** is enabled also in an instance that does not serve the extension. On macOS it is not attached to Settings, since `AttachedDialogs` leaves a dialog whose parent is a dialog alone.
- **CI** installs and checks the package on all three systems after the tests, and starts the installed host. The release workflow calls `cpack` from the folder of the `cmake` it uses, since Chocolatey puts another `cpack` on the Windows runners.
- **New Workspace…** was added (part 8), since a packaged app could not make a workspace.

### After the review

A review of the milestone's diff led to these changes.

- **Choosing in the switcher** brings the main window to the front, also from minimised, when it shows the chosen tab group, as the extension's Open in app does. The switcher hides when the model is reset, so it never lists another workspace's entries.
- **New Workspace…** removes the file it wrote when the user chooses to stay in the open workspace, so the folder is asked about again later and gets its "Default" group.
- **An app under `/Volumes/`** is told to move only when its volume is read-only, as a disk image is, so an app kept on a second disk is not.
- **`setDesktopFileName()`** moved into `platform::setAppIcon()`, so `main.cpp` has no code per system.
- **The publish job** downloads the three packages by name, not the macOS bundle.
- **The deploy script** passes the executables' build paths on Windows and Linux. The review asked for the installed paths; Qt 6.10's own `qt_generate_deploy_app_script()` passes the build paths too, so it stays.
