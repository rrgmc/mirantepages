# M7 Plugins, phase 1: code plan

Phase 1 of the plugin system: plugins that show a page and keep their own data, but reach nothing outside. The design is the [plugin system research](../research/plugin-system.md), and decisions [0067](../decisions/0067-plugins-are-pages-in-one-item-kind.md) to [0076](../decisions/0076-miniz-and-qtkeychain.md) and [0078](../decisions/0078-plugins-are-experimental-and-off-by-default.md). The checks by hand are in [m7-checks.md](m7-checks.md).

## Scope

In phase 1:

- the setting that turns plugins on, off by default;
- the package: manifest, versions, archive rules, reading from memory;
- installing, updating, reinstalling, downgrading and uninstalling, into `<web data folder>/plugins.d`;
- debugging folders, outside every workspace, with Inspect and Pack;
- the workspace's plugin list, its notice bar, and the version bar;
- the `plugin` kind and its view, the `+` menu entries, the placeholders;
- serving under `mirante-plugin`, a profile per plugin, the sandbox;
- the API calls `info`, `data.get`, `data.set`, `data.onChanged`, `setTitle`, `openInBrowser` and `openHere`.

Not in phase 1: `fetch`, secrets, QtKeychain, `addItems`, badges, plugins without a tab, opening a `.mpplugin` file from the system. A manifest that asks for `fetch` or `secrets` is accepted, and those calls reject with `unknownMethod`.

## Where this plan differs from the research document

The research document's Part 2 was written before reading every file it touches. Where they differ, this plan wins, and the research document points here. Decision 0075, still Proposed, is amended in the same commit to match the first two rows.

| Research document | This plan | Why |
|---|---|---|
| `registerKinds(registry, plugins)` replaces `registerKinds(registry)` | An overload. `registerKinds(registry)` calls it with empty `PluginServices`. | About twenty test callers keep working unchanged. |
| The `+` menus build their entries from `newItemChoices()` | The three hard-coded menus (`MainWindow::Private::fillNewMenu`, `TabGroupView`'s empty-strip menu and its `+` button menu) get one shared filler, `NewItemMenu::fill()`, that lists every kind's choices. | Today each menu names New Web Page and New Markdown Note itself. |
| `PluginSnapshot::icon` is a `QImage` | `QByteArray iconData` and its format; the UI decodes it. | `mp_plugins` links only Qt Core. |
| Installed files are read with `QtConcurrent::run` | A `QThreadPool` owned by the library, results posted back with `QMetaObject::invokeMethod`, and `waitForDone()` in its destructor. | `QtConcurrent` is its own Qt module, and decision 0024 adds modules only when needed. The global pool could post to a library already destroyed at quit. |
| The placeholder reuses `ItemPlaceholder` and shows the item's title | A new `PluginPlaceholder`, with `ItemPlaceholder`'s look, showing the plugin's name or id and the reason. | `ItemPlaceholder` shows an unknown kind's address and has no buttons, and `ItemContext` has no title; the tab shows the title anyway. |
| The scheme handler serves the snapshot `snapshotForLoad()` gave out | Through a new `PluginLibrary::served()`, which never reads. | `snapshotForLoad()` reads a debugging folder again, so calling it per request would mix files of different reads. |
| Placeholders do not cover plugins still being read at start | A "Loading" placeholder while `isReading()`; on `changed()` a view loads its page itself. | Tabs restored at start load before the library has read its files. |
| Settings' "Turn on plugins" acts at once | Kept: it acts when toggled, as Register and Unregister of the extension do in the same dialog, and Cancel does not undo it. From Settings, **Plugins…** opens the Plugins dialog modally, as a child of Settings. | Plugins… in the same group needs plugins on, and Settings is modal. |
| Inspect is in "the tab menu" | `ItemView` gains `fillTabMenu(QMenu *)`, which `TabGroupView` calls for the tab's view; `PluginView` adds Inspect. | Kinds have no way to add to the tab menu today. |
| `data.set` always succeeds | It replies `unavailable` when the task file cannot be changed now, through a quiet `ItemContext::canUpdateConfig()`. | `EntityActions::setItemConfig()` informs with a dialog on every refused change. |
| Focus tab groups' `+` | Unchanged in phase 1: it still offers web pages and notes only. `addNewToFocus()` refuses other kinds. | A plugin item can still be added to focus from its tab. |

## Order of work

Following Mirante's decision 0017: the coordinator commits the shared headers and the CMake skeleton, then agents own separate files.

1. **Skeleton** (coordinator, one commit): miniz, CMake, every new header with empty bodies that build, `NewItemChoice` and the default `newItemChoices()`, `ItemView::fillTabMenu()`, `ItemContext::canUpdateConfig()` with its `TabContext` implementation, the `plugin.svg` line icon, and two pieces implemented in full, because the parallel parts' tests need them: the four `DeviceSettings` plugin methods, and the `WorkspaceInfo` declarations.
2. **In parallel**, each in its own worktree:
   - **A. Package and library:** `src/plugins/*.cpp`, `tests/plugins/`, `tests/data/plugins/`.
   - **B. Core:** `Entities.cpp`, and the tests of `Entities` and of the `DeviceSettings` methods.
   - **C. Web:** `src/web/Plugin*.cpp`, their tests. Its tests build `PluginSnapshot` values by hand, since `readFolder()` is still a stub.
3. The coordinator merges A, B and C, builds and runs the tests after each.
4. **In parallel:**
   - **D. Kinds:** `src/kinds/plugin/`, `resources/plugin-api/api.js`, their tests.
   - **E. UI:** the dialogs, bars, menus (`MainWindow::Private::fillNewMenu` included), `TabGroupView`'s menus and `addChoice()`, `EntityActions` changes, `SettingsDialog`, `ItemIcons`, their tests. Its `tst_new_item_menu` uses a fake kind with two choices, not `PluginKind`.
5. The coordinator merges D, then E, then wires `main.cpp` and the rest of `MainWindow`, and writes the docs.

## 1. Skeleton

### Build

- **`third_party/miniz/`**: the amalgamated `miniz.c` and `miniz.h` of the latest release, its `LICENSE`, a `VERSION` file naming the release, and a `CMakeLists.txt`:

  ```cmake
  add_library(mp_miniz STATIC miniz.c)
  target_include_directories(mp_miniz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(mp_miniz PUBLIC MINIZ_NO_STDIO)
  set_target_properties(mp_miniz PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
  # Vendored code: no warnings of ours. A generator expression, since
  # CMake files test no compiler or system with if().
  target_compile_options(mp_miniz PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/W0,-w>)
  ```

  The top `CMakeLists.txt` enables `C` in `project()` and adds `add_subdirectory(third_party/miniz)` before `src`.
- **`find_package`** in the top `CMakeLists.txt` gains `WebChannel`. Setup scripts, CI and the release workflow already install `qtwebchannel`, and Qt WebEngine already depends on it, so the deploy step already carries it.
- **`src/plugins/CMakeLists.txt`**: `mp_add_library(mp_plugins LIBS mp_core mp_platform_base mp_miniz Qt6::Core)`, for `platform::fileNamesIgnoreCase()` (see [`PluginLibrary`](#pluginlibrary)). `src/CMakeLists.txt` adds `plugins` after `core`; `mp_platform_base` is defined later, in `platform/base`, which CMake allows, as `mp_web` already does.
- **`mp_web`** adds `mp_plugins`. **`mp_kinds`** adds `mp_plugins` and `Qt6::WebChannel`. `mp_ui` gets both through `mp_kinds`.
- **`resources/plugin-api/api.js`**, compiled into `mp_kinds`: `qt_add_resources(mp_kinds plugin_api PREFIX /plugin-api BASE ${PROJECT_SOURCE_DIR}/resources/plugin-api FILES ${PROJECT_SOURCE_DIR}/resources/plugin-api/api.js)`.
- **`resources/icons/plugin.svg`**: a line icon of a puzzle piece, made as the other line icons are.
- **`tests/CMakeLists.txt`**: `mp_add_tests(plugins LIBS mp_plugins)`, after `core`.

### Headers

The declarations below are committed with bodies that build: functions return empty values, and classes do nothing.

- `src/plugins/PluginVersion.h`, `PluginManifest.h`, `PluginSnapshot.h`, `PluginArchive.h`, `PluginFolder.h`, `PluginPacker.h`, `PluginLibrary.h`.
- `src/web/PluginScheme.h`, `PluginProfiles.h`, `PluginPage.h`.
- `src/kinds/plugin/PluginServices.h`, `PluginKind.h`, `PluginView.h`, `PluginBridge.h`, `PluginPlaceholder.h`.
- `src/ui/PluginsDialog.h`, `PluginInstallDialog.h`, `PluginNoticeBar.h`, `NewItemMenu.h`.
- `src/core/Entities.h`: `WorkspacePlugin` and the two `WorkspaceInfo` members.
- `src/core/DeviceSettings.h` and `.cpp`: the four plugin methods, implemented.
- `src/kinds/ItemKind.h`: `NewItemChoice` and `newItemChoices()`; `src/kinds/KindRegistry.h`: the `registerKinds` overload.
- `src/kinds/ItemView.h`: `virtual void fillTabMenu(QMenu *menu) { (void)menu; }`, the actions a view adds to its tab's menu.
- `src/kinds/ItemContext.h`: `virtual bool canUpdateConfig() const { return true; }`, whether `updateConfig()` would be written now, without telling the user. `TabContext` in `src/ui/ItemContexts.cpp` implements it with `Store::canChange()` of the item's file and `!isReadOnly()`; `FakeItemContext` gets a `bool canUpdate = true` member.

Their content is given in each part below.

## A. Package and library

All in `namespace mirantepages`. Texts for people go through `QCoreApplication::translate("Plugins", …)`. Every rule, limit and message is the research document's; this part gives the code's shape.

### `PluginVersion`

```cpp
class PluginVersion {
public:
    static std::optional<PluginVersion> parse(const QString &text);   // SemVer 2.0.0, at most 64 characters
    QString toString() const;                                         // as written
    friend std::strong_ordering operator<=>(const PluginVersion &a, const PluginVersion &b);
    friend bool operator==(const PluginVersion &a, const PluginVersion &b);   // build metadata ignored
private:
    quint64 m_major = 0, m_minor = 0, m_patch = 0;
    QStringList m_preRelease;
    QString m_text;
};
```

Hand-written parser: split off `+build`, then `-pre`, then three numeric parts. Numeric parts and numeric pre-release identifiers have no leading zero and fit `quint64`. Identifiers are `[0-9A-Za-z-]+`.

### `PluginManifest`

```cpp
struct PluginManifest {
    int manifestVersion = 0;
    QString id, name, entry, icon;
    PluginVersion version;
    std::optional<PluginVersion> minAppVersion;
    QUrl updateUrl;
    QStringList hosts, permissions;
    QJsonObject raw;
};

struct ManifestResult {
    std::optional<PluginManifest> manifest;
    QString error;
};

// appVersion: this app's version, for minAppVersion. files: the entry names.
ManifestResult parseManifest(const QByteArray &json, const QSet<QString> &files, const PluginVersion &appVersion);
```

Known permissions are `fetch` and `secrets`. An `icon` over 256 KB is refused.

### `PluginSnapshot`

```cpp
struct PluginSnapshot {
    enum class Source { Installed, Debugging };
    Source source = Source::Installed;
    QString path;
    QByteArray bytes;                      // the archive as read; empty for a folder
    QString error;
    PluginManifest manifest;
    std::map<QString, QByteArray> files;
    QByteArray iconData;                   // the manifest icon's bytes, or empty
};
using PluginSnapshotPtr = std::shared_ptr<const PluginSnapshot>;
```

### `PluginArchive`, `PluginFolder`, `PluginPacker`

```cpp
namespace plugins {
PluginSnapshotPtr readArchive(const QByteArray &bytes, const QString &path, const PluginVersion &appVersion);
PluginSnapshotPtr readFolder(const QString &dir, const PluginVersion &appVersion);
QString pack(const QString &dir, const QString &target, const PluginVersion &appVersion);   // error, empty on success
}
```

- `readArchive` follows the five steps of the research document, with miniz's reader on memory. All entries are checked before any is extracted.
- `readFolder` walks the folder with `QDirIterator`, skipping names that start with `.`, refusing symbolic links (`QFileInfo::isSymLink()`), and applying the same limits to the files' sizes before reading them. Names use `/` on every system.
- `pack` checks with `readFolder`, then writes with miniz's heap writer, entries sorted by name, deflate level 6, time 1980-01-01 00:00, then `QSaveFile`. On an error the target is untouched.

### `PluginLibrary`

As the research document's [`PluginLibrary`](../research/plugin-system.md#pluginlibrary), with these settled:

```cpp
class PluginLibrary : public QObject {
    Q_OBJECT
public:
    PluginLibrary(QString folder, DeviceSettings &settings, PluginVersion appVersion, QObject *parent = nullptr);

    void setEnabled(bool on);
    bool isEnabled() const;

    std::vector<PluginEntry> all() const;
    std::optional<PluginEntry> find(const QString &id) const;
    PluginSnapshotPtr snapshotForLoad(const QString &id);
    // The snapshot snapshotForLoad() last gave out for id, else the one
    // that runs; null when it does not run. Never reads. The scheme handler
    // serves from it.
    PluginSnapshotPtr served(const QString &id) const;
    bool isReading() const;   // installed files are still being read after setEnabled(true)

    InstallCheck check(const QString &file) const;
    QString install(const InstallCheck &checked);
    QString uninstall(const QString &id);

    QStringList debugFolders() const;
    // Refuses, with an error for people, a folder inside a known workspace.
    QString addDebugFolder(const QString &dir);
    void removeDebugFolder(const QString &dir);
    void setKnownWorkspaces(const QStringList &dirs);

    void setWorkspacePlugins(const std::vector<WorkspacePlugin> &plugins);
    enum class UseState { Installed, NotInstalled, Older };
    struct WorkspaceUse { WorkspacePlugin entry; UseState state; };
    std::vector<WorkspaceUse> workspaceUses() const;
    std::optional<PluginVersion> newerInWorkspace(const QString &id) const;
    void noteUsed(const QString &id);

    PluginVersion appVersion() const;

signals:
    void changed();
    void used(const QString &id, const PluginSnapshotPtr &running);
};
```

- **Reading.** `setEnabled(true)` lists `plugins.d/*.mpplugin`, refuses files over 20 MB from their size, and reads the others on the library's own `QThreadPool` member. Each worker captures only values (the path and the app version) and posts its snapshot back to the library with `QMetaObject::invokeMethod(this, …, Qt::QueuedConnection)`. A generation counter drops results of reads started before a later `setEnabled()`. `isReading()` is true until all have arrived; `changed()` is emitted then. The destructor calls `waitForDone()`.
- **`snapshotForLoad()`** reads a debugging folder again; when its files differ from the stored snapshot's, it stores the new one and emits `changed()`, so other pages of that plugin reload. It is the only reading call besides `setEnabled()` and `install()`.
- **Installing.** `check()` reads the file on the calling thread, since the user waits for the dialog. `install()` creates `plugins.d` when missing, writes `checked.snapshot->bytes` to `plugins.d/<id>.mpplugin` through `QSaveFile`, replaces the entry's installed snapshot, emits `changed()`, then `used()` for the plugin.
- **Canonical paths.** `QFileInfo(dir).canonicalFilePath()`; a path inside another when it equals it or starts with it followed by `/`. Compared case-insensitively when `platform::fileNamesIgnoreCase()` (`src/platform/base/FileNames.h`) says so, as on macOS and Windows.
- **Debugging folders** are kept in `DeviceSettings::debugPluginFolders()`, a string list as `recentWorkspaces` is; `addDebugFolder` and `removeDebugFolder` write it and refresh.
- **States** as the research document's table. `refresh()` emits `changed()` only when something differs.

### Tests

| Executable | Checks |
|---|---|
| `plugins/tst_plugin_version` | as the research document's `tst_plugin_version` |
| `plugins/tst_plugin_manifest` | as its `tst_plugin_manifest` |
| `plugins/tst_plugin_archive` | as its `tst_plugin_archive`; broken archives are built in the test with miniz's writer |
| `plugins/tst_plugin_folder` | as its `tst_plugin_folder`; the link case is skipped on Windows when links cannot be made |
| `plugins/tst_plugin_packer` | as its `tst_plugin_packer` |
| `plugins/tst_plugin_library` | as its `tst_plugin_library`, plus: off reads nothing and gives no entries; on, then off, then on gives the entries again; a read finishing after off is dropped |

Test plugins in `tests/data/plugins/`: `hello/` (the hand-check plugin of the research document, version 1.0.0), `bridge-probe/` (part D), and `minimal/` (a manifest and an `index.html`).

## B. Core

### `Entities.h` and `.cpp`

```cpp
struct WorkspacePlugin {
    QString id, name, version, updateUrl;
    QJsonObject extra;   // unknown fields of the entry
    QJsonObject toJson() const;
};

// in WorkspaceInfo, after hostIcons:
std::vector<WorkspacePlugin> plugins;   // stored order; bad or duplicate entries skipped
QJsonArray otherPlugins;                // skipped entries, written after the usable ones, unchanged
```

`fromJson` takes `plugins` out of the reader, as `hostIcons` is, so `extra` does not keep a second copy. It keeps an entry when `id` matches the manifest's id rule, `name` is 1 to 80 characters, `version` is a string of 1 to 64 characters, `updateUrl` is missing or a string, and the id is not already kept; at most 64 are kept. `toJson` writes `plugins` only when either list is not empty. `operator==` compares them.

### `DeviceSettings`

Implemented in the skeleton; part B only tests them.

```cpp
bool pluginsEnabled() const;               // "plugins/enabled", false when missing
void setPluginsEnabled(bool on);
QStringList debugPluginFolders() const;    // "plugins/debugFolders", a string list
void setDebugPluginFolders(const QStringList &dirs);
```

### Tests

| Executable | Checks |
|---|---|
| `core/tst_entities` | `plugins` round-trips; bad and duplicate entries kept after the good ones; unknown fields of an entry kept; an empty list not written; the 65th entry kept as other |
| `core/tst_device_settings` | the four methods, and `pluginsEnabled()` false on a new file |

## C. Web

As the research document's [`PluginScheme`](../research/plugin-system.md#pluginscheme), [`PluginProfiles`](../research/plugin-system.md#pluginprofiles) and [`PluginPage`](../research/plugin-system.md#pluginpage), with these settled:

- `plugins::registerScheme()` lives in `PluginScheme.cpp`. `tests/support/PluginTestMain.h` defines a macro `MP_PLUGIN_TEST_MAIN(TestClass)`, like `MP_WEB_TEST_MAIN` of `WebTestMain.h`, that calls it before making the `QApplication`.
- The handler serves `_mirante/api.js` from `:/plugin-api/api.js`. That resource is compiled into `mp_kinds`, so `mp_web`'s tests that need it add the resource file to their test, or serve a fixed string through a setter `PluginSchemeHandler::setApiScript(QByteArray)` that `PluginProfiles` calls with the resource's content. Use the setter: `mp_web` then needs no resource of `mp_kinds`.
- `PluginProfiles` takes a `std::function<PluginSnapshotPtr(const QString &id)>` that returns the snapshot to serve, instead of the whole library, so its tests need no library. `main.cpp` passes a lambda over `PluginLibrary::served()`, never `snapshotForLoad()`.
- `PluginPage(QWebEngineProfile *profile, QString pluginId, bool logConsole, QObject *parent = nullptr)`: `logConsole` is true for debugging folders, and only then do console messages reach the log.
- Inspect's developer tools page lives in an off-the-record profile of its own, never the plugin's, whose interceptor would block `devtools://`. `PluginProfiles::devToolsProfile()` makes it once.
- The content security policy is one constant in `PluginScheme.cpp`.

| Executable | Checks |
|---|---|
| `web/tst_plugin_scheme` | as the research document's `tst_plugin_scheme` |
| `web/tst_plugin_page` | as its `tst_plugin_page`. Cases whose result is only recorded (WebRTC through a new frame, `preconnect`) use `QEXPECT_FAIL` or a `qInfo` line, so a Qt update that changes them shows in the log without failing CI. |

## D. Kinds

### `PluginServices.h`

```cpp
struct PluginServices {
    PluginLibrary *library = nullptr;
    PluginProfiles *profiles = nullptr;
    std::function<void()> showPlugins;
    std::function<void()> showSettings;
    // Asks before opening an address that came from synced data: shows its
    // host and opens it only on OK. MainWindow fills it; null opens nothing.
    std::function<void(const QUrl &)> openUntrustedUrl;
};
```

### `ItemKind` and `registerKinds`

```cpp
struct NewItemChoice {
    QString kindId;
    QString name;
    QIcon icon;            // null: the kind's line icon
    QJsonObject config;
    QString title;
};
virtual std::vector<NewItemChoice> newItemChoices() const;   // default: one entry from name(), newConfig(), defaultTitle()

void registerKinds(KindRegistry &registry);                                  // unchanged, calls the next with {}
void registerKinds(KindRegistry &registry, const PluginServices &plugins);  // adds PluginKind after Markdown
```

`ItemKind.h` gains no include of `PluginServices.h`: only `KindRegistry.h` forward-declares it. `PluginKind` keeps a copy of the `PluginServices` it is given, since `main.cpp` passes a temporary.

### `PluginKind`, `PluginView`, `PluginBridge`, `PluginPlaceholder`

As the research document's [mp_kinds](../research/plugin-system.md#mp_kinds), with these settled:

- `PluginKind::newItemChoices()` returns nothing when the library is null or off; else one entry per running plugin, with its icon decoded from `iconData` by `QIcon` through `QPixmap::loadFromData`.
- `PluginPlaceholder` is a `QWidget` with the plugin's name, or its id, a reason line, and one button whose text and action the view sets, hidden when there is none. Every label is `Qt::PlainText`.
- `PluginView` decides the placeholder in this order: plugins off; the library still reading ("Loading plugins…", no button); no library entry and no workspace entry (not installed, by id); a workspace entry but not installed (not installed, by name, with **Get New Version** through `openUntrustedUrl`); the entry's state reason.
- **Loaded state.** A view that shows a placeholder after `load()` emits `loadFinished()` and reports `isLoaded()` true, so staged loading moves on. On `library.changed()`, a view whose plugin now runs, or runs another snapshot, either loads its page at once when it is visible, or becomes unloaded (`isLoaded()` false, `loadedChanged(false)`) so that showing its tab loads it. A view whose plugin stops running unloads into its placeholder.
- **`fillTabMenu()`** adds Inspect for a plugin from a debugging folder; it opens the page's developer tools in a top-level window the view owns, with a page in `PluginProfiles::devToolsProfile()`.
- `PluginBridge` implements `data.get`, `data.set`, `setTitle`, `openInBrowser` and `openHere`; `fetch` and `secrets.*` give `unknownMethod`. `data.set` replies `unavailable`, and changes nothing, when `context.canUpdateConfig()` is false. The token bucket uses `QElapsedTimer`.
- `api.js` defines the whole API, phase 2 calls included, so plugin authors see one shape; those calls reject as the app answers.

### Tests

| Executable | Checks |
|---|---|
| `kinds/tst_kind_registry` | `newItemChoices()` default for web and Markdown; the overload adds `plugin` after Markdown |
| `kinds/tst_plugin_kind` | as the research document's `tst_plugin_kind` |
| `kinds/tst_plugin_view` | as its `tst_plugin_view`, with `FakeItemContext` and the `bridge-probe` plugin from a debugging folder |

## E. UI

### `NewItemMenu`

```cpp
namespace NewItemMenu {
// Adds one action per choice of every kind, in the registry's order. When
// only is not empty, only kinds whose id it holds are listed. enabled: false
// disables every action, as the toolbar's menu does with no tab group shown.
void fill(QMenu *menu, const KindRegistry &kinds, std::function<void(const NewItemChoice &)> chosen,
          const QStringList &only = {}, bool enabled = true);
}
```

- `MainWindow::Private::fillNewMenu`, `TabGroupView`'s empty-strip menu and its `+` button menu call it, in place of their two fixed actions. The `+` button's menu is filled when it is about to show, so plugins installed since appear.
- `TabGroupView` gains `bool isFocus() const` and `void addChoice(const NewItemChoice &choice)`. `addChoice` calls `addBlankPage()` for a web page and `addMarkdownNote()` for a note, as now; any other choice calls `EntityActions::addChoice()` with the view's tab group and makes the new tab current. In a focus view it does nothing for other kinds.
- Every menu's `chosen` calls `view->addChoice(choice)`. Focus views, and the toolbar's menu while a focus view is shown, pass `only = {"web", "markdown"}`.

### `EntityActions`

```cpp
// A new item from a kind's choice, after beforeId, in the tab group. For a
// plugin item, also adds the plugin to the workspace's list. The new id.
QString addChoice(const QString &tabGroupId, const NewItemChoice &choice, const QString &beforeId = {});
void setPluginLibrary(PluginLibrary *library);   // null: no list is written
void raiseWorkspacePlugin(const QString &id, const PluginSnapshotPtr &running);
bool removeWorkspacePlugin(const QString &id);   // asks, saying how many items use it
```

- `addChoice()` makes the item from the choice's config and title. For a `plugin` item it sets `titleFromPage`, so `setTitle` from the page renames it until the user does.
- Each writes the list as the research document's [writing the list](../research/plugin-system.md#other-ui-points) says, through `model.setWorkspace()`. Nothing is written while the library is off, or when `store` is null or `store->isReadOnly()`, as for the sample workspace: `Store::canChange()` is true for a store without a writer, so it is not enough. Then `store->canChange(store::workspaceFileName())`.
- Elsewhere, the Inbox, the switcher, drag and drop, Duplicate and Move to… treat a `plugin` item as any item; nothing changes for them. Its address is empty, so Copy Address and Open in Browser behave as for a note, which has none either.

### Dialogs and bars

- **`PluginsDialog`** and **`PluginInstallDialog`**, as the research document's [mp_ui](../research/plugin-system.md#mp_ui). **Get New Version** on a workspace row goes through `openUntrustedUrl`.
- **`PluginNoticeBar`**: a `QFrame` like `UpdateBar`, with a text, **Plugins…** and a close button. `showFor(const std::vector<PluginLibrary::WorkspaceUse> &)` shows it when any use is Not installed or Older, else hides it.
- **`SettingsDialog`**: its constructor gains a last parameter, `PluginLibrary *plugins = nullptr`, since the layout is finished in the constructor. With a library, a **Plugins** group built by `Private::buildPlugins()` after the extension group. The title row is a bold "Plugins" label and an "Experimental" label in the palette's placeholder text colour. Toggling "Turn on plugins" calls `settings.setPluginsEnabled()` and `plugins->setEnabled()` at once. **Plugins…** opens a `PluginsDialog` with Settings as its parent, modally.
- **`ItemIcons`**: `setPluginLibrary(PluginLibrary *)`; for a `plugin` item without an icon of its own, the running plugin's decoded icon, cached per plugin. On the library's `changed()` it clears the cache and emits its own `changed()`, so the sidebar and tabs repaint.

### Tests

| Executable | Checks |
|---|---|
| `ui/tst_entity_actions` | as the research document's `tst_entity_actions` row, plus `addChoice()` for web, Markdown and a plugin, with `titleFromPage` on the plugin item; nothing written for the sample workspace or with the library off |
| `ui/tst_tab_group_view` | `addChoice()` makes the tab current; a focus view refuses a plugin choice; `fillTabMenu()` actions appear in the tab's menu |
| `ui/tst_new_item_menu` (new) | default entries in order; a plugin's entry when on and none when off; `only` |
| `ui/tst_dialogs` | `PluginInstallDialog`: the four action wordings, the downgrade confirmation, an error check; `SettingsDialog`: the group, the Experimental label, toggling calls the library, Plugins… follows the box |
| `ui/tst_plugins_dialog` (new) | rows and states from a library with a debugging folder and an installed file; Uninstall; Add Debugging Folder refusing a folder inside a workspace; the workspace section |
| `ui/tst_plugin_notice_bar` (new) | shown for Not installed and Older, hidden otherwise, names in order, Plugins… signal |
| `ui/tst_item_icons` | a plugin item takes its plugin's icon |

## 5. Wiring by the coordinator

### `main.cpp`

1. `plugins::registerScheme()` before `QApplication`.
2. After `DeviceSettings` and the web data folder: `PluginLibrary pluginLibrary(webDataFolder + "/plugins.d", settings, *PluginVersion::parse(MP_VERSION));`, `pluginLibrary.setEnabled(settings.pluginsEnabled());`, and `PluginProfiles pluginProfiles([&](const QString &id) { return pluginLibrary.served(id); });`. Both are declared before the views and the window, so they outlive every plugin page.
3. `registerKinds(kinds, PluginServices{&pluginLibrary, &pluginProfiles, …})`. The kinds are registered before `MainWindow` exists, so the three callbacks capture a `QPointer<MainWindow>` declared before them and set once the window is made; a callback with a null window does nothing.
4. `window.setPlugins(&pluginLibrary)`.

### `MainWindow`

- `void setPlugins(PluginLibrary *library);`, as `setExtension()`: gives the library to `EntityActions`, `ItemIcons` and Settings; connects `library->used` to `EntityActions::raiseWorkspacePlugin`; adds the `PluginNoticeBar` after the update bar.
- When a workspace opens: `setKnownWorkspaces(open + recent)`, `setWorkspacePlugins(model.workspace().plugins)`, then the notice bar: at once when `!library->isReading()`, else on the first `changed()` after reading ends. On every change of the model's workspace, including one reloaded from disk after sync: `setWorkspacePlugins()` again, without the bar.
- `showPlugins()` and `showSettings()` become public members, since `main.cpp`'s callbacks call them. `showPlugins()` opens one `PluginsDialog`, non-modal, with the main window as parent, raised if open.
- `openUntrustedUrl(url)`: refuses anything but `https`, then asks "Open <host> in the browser?" and opens it with `BrowserOpener`.

### Docs and changelog

- `docs/item-kinds.md`, `data-model.md`, `web-views.md`, `ui.md`, `architecture.md` as the research document's [documentation](../research/plugin-system.md#documentation-to-update-with-the-code) list says, plus `NewItemMenu`, `PluginNoticeBar` and `PluginPlaceholder` in `architecture.md`.
- `docs/plugins.md` for plugin authors, with the `hello` plugin as its example.
- The research document's status: phase 1 built; its Part 2 points to this plan.
- `docs/roadmap.md`: M7's boxes.
- `changelog.d/`: a fragment "Experimental plugins: web pages in zip files, installed on each computer, turned on in Settings."
- Decisions 0067 to 0076 and 0078 stay Proposed until the user accepts them.

## Agents and effort

| Part | Effort | Why |
|---|---|---|
| A. Package and library | high | untrusted input, file states, threads |
| B. Core | medium | follows `profiles` and `hostIcons` |
| C. Web | high | the sandbox and its tests |
| D. Kinds | high | the bridge, load and unload, the data round trip |
| E. UI | medium | dialogs and menus specified here |
| Review of the milestone's diff | high | as CLAUDE.local.md says |
