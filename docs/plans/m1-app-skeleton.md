# M1 code plan: app skeleton

This plan implements [milestone M1](../roadmap.md#m1-app-skeleton). M1 builds the base of the app, so the code is written to last.

M1 reads a workspace folder and writes nothing. It shows the sidebar, opens tab groups as top tabs, and shows their items as tabs with placeholder views. There are no web pages, no editing and no file watching.

The code comes from Mirante's `mirante-core`, as [architecture](../architecture.md#what-is-copied-from-mirante) lists. Each copied file starts with a comment naming its source, such as `// Adapted from mirante-core src/ui/AppStyle.cpp.`

## Changes to the documents

[Decision 0024](../decisions/0024-qt-from-qt-root-dir-and-modules-when-used.md) is proposed with this plan. The other changes are made in the commit that adds the build skeleton (task T0), after the user approves this plan.

- **Decision 0024**: the presets find Qt through the environment variable `QT_ROOT_DIR`, CI installs Qt with `jurplel/install-qt-action`, and Qt modules are added in the milestone that first uses them. M1 uses Core, Gui, Widgets, Svg and Test. [Architecture](../architecture.md#build) is changed to match.
- **[Data model](../data-model.md#group)**: a group's colour tints its projects in the sidebar and the item tab strip of its open tab groups, as [ui](../ui.md#look) says. The data model wrongly says "the top tabs".
- **[Architecture](../architecture.md#what-is-copied-from-mirante)**: add `DialogScreens`, a Windows fix that opens a dialog on its window's screen, to the copied table.

## Source layout

```
CMakeLists.txt            project, options, subfolders
CMakePresets.json         dev, release, ci
Taskfile.yml              build, test, run, clean
VERSION                   0.1.0
.gitattributes            LF everywhere, as in Mirante
BUILDING.md
cmake/
  MpTargets.cmake         mp_add_library(), mp_add_test(), mp_add_tests(), warnings, PCH
  MpPrecompiled.h
  Version.h.in
.github/workflows/ci.yml
resources/
  icons/                  line icons, compiled into mp_ui
  sample/                 the sample workspace, compiled into mp_core as :/sample
src/
  main.cpp
  core/       mp_core      Qt Core only
  kinds/      mp_kinds     ItemKind, KindRegistry, web/, markdown/
  platform/   mp_platform  AttachedDialogs, DialogScreens
  ui/         mp_ui        AppStyle, sidebar, tab bars, TabGroupView, InboxView, MainWindow
tests/
  support/    OffscreenByDefault.cpp
  data/       test-only workspaces
  core/  kinds/  platform/  ui/
```

Each folder in `src/` is one static library. The executable `mirantepages` links `mp_ui`, which links the others. Dependencies run `ui → kinds → core` and `ui → platform`. `core` and `kinds` link Qt Core only.

**Globbing.** As in Mirante's [decision 0017](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0017-parallel-tasks-with-fixed-interfaces.md), each library compiles every `.cpp` file in its folder and its subfolders, found with `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`. Each `tests/<folder>/tst_*.cpp` file becomes one test executable, named `<folder>_tst_<name>`. Adding a file never edits a shared `CMakeLists.txt`.

**Namespace.** All code is in `namespace mirantepages`. Free functions sit in a nested namespace named after their file, such as `mirantepages::store`.

**Private data.** Every class with state keeps it in a `struct Private` in its `.cpp` file, behind `std::unique_ptr<Private> d`. The task that implements a class then chooses its members without changing the header.

## Part 1: build, presets and CI

Copied from Mirante's top `CMakeLists.txt`, `src/module_api/cmake/MiranteTargets.cmake`, `cmake/MirantePrecompiled.h`, `cmake/Version.h.in`, `CMakePresets.json`, `Taskfile.yml`, `tests/support/OffscreenByDefault.cpp` and `.github/workflows/ci.yml`.

**CMake.**

- CMake 3.21, `project(mirantepages LANGUAGES CXX)`, with the version read from `VERSION`. C++17 without extensions.
- `set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "")` before `project()`. Qt 6.10 needs macOS 13.
- `find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Svg Test)`, then `qt_standard_project_setup()`.
- Options: `MP_WERROR` (off; on in the `ci` preset), `MP_PCH` (on; CI turns it off to catch missing includes and help ccache), `MP_CCACHE` (on when ccache is found).
- Warnings: `/W4 /permissive- /utf-8` on MSVC, `-Wall -Wextra -Wpedantic` elsewhere.
- `cmake/Version.h.in` becomes `generated/Version.h` with `MP_APP_NAME "Mirante Pages"`, `MP_ORGANISATION "rrgmc"`, `MP_VERSION`, `MP_HOMEPAGE`. The organisation and application names decide where `QSettings` keeps device settings.
- Kept from Mirante: CMP0141, the ccache block, `mp_autogen_tracks_sources` (it stops moc missing a header that a merge added), `enable_testing()`.
- Left out: modules, manifests, editions, translations, qtkeychain, QHotkey, signing, deploy and install. Mirante's workaround for AGL is not needed on Qt 6.10.

**Targets.**

| Folder | Target | Links |
|---|---|---|
| `src/core` | `mp_core` | `Qt6::Core`; the sample workspace resource |
| `src/kinds` | `mp_kinds` | `mp_core` |
| `src/platform` | `mp_platform` | `Qt6::Widgets`; on macOS `AttachedDialogsMac.mm` and `-framework AppKit`, with `SKIP_PRECOMPILE_HEADERS` on the `.mm` file |
| `src/ui` | `mp_ui` | `mp_kinds`, `mp_platform`, `Qt6::Widgets`, `Qt6::Svg`; the icons resource |
| `src` | `mirantepages` | `WIN32 MACOSX_BUNDLE`, bundle id `com.rrgmc.mirantepages`, links `mp_ui` and `Qt6::Svg` so the deploy tools later carry the SVG plugins |

Resources: `qt_add_resources(mp_ui icons PREFIX /icons BASE resources/icons FILES <glob *.svg>)` and `qt_add_resources(mp_core sample PREFIX /sample BASE resources/sample FILES <glob recursive>)`.

**Tests.** `mp_add_test(name SOURCES ... LIBS ...)` links `tests/support/OffscreenByDefault.cpp` and sets `QT_QPA_PLATFORM=offscreen` and `QT_FORCE_STDERR_LOGGING=1` in the test's environment. `mp_add_tests(folder LIBS ...)` calls it for each `tst_*.cpp`. Every test gets two compile definitions with absolute paths, so no test depends on `__FILE__`:

- `MP_SAMPLE_DIR`: `resources/sample` in the source tree;
- `MP_TEST_DATA_DIR`: `tests/data` in the source tree.

Tests only read these folders.

**Presets.** `CMakePresets.json`, version 3, Ninja, `binaryDir` `${sourceDir}/build/${presetName}`, and `CMAKE_PREFIX_PATH` set to `$env{QT_ROOT_DIR}`. No local path is committed.

| Preset | Use |
|---|---|
| `dev` | Debug |
| `release` | Release |
| `ci` | Release, `MP_WERROR=ON`, `MP_PCH=OFF` |

Each has a build preset and a test preset with `outputOnFailure`.

**Taskfile.** `task build`, `task test`, `task run` and `task clean`, each with `PRESET=dev` by default. `task run` opens `build/<preset>/src/mirantepages.app` on macOS and runs the executable elsewhere.

**CI.** `.github/workflows/ci.yml` runs on every push except changes to `docs/**` and `**.md` only, and by hand (`workflow_dispatch`). One concurrency group per branch.

- A `build` job on `macos-15`, `windows-2022` and `ubuntu-24.04`, with `fail-fast: false`.
- Qt 6.10.3 from `jurplel/install-qt-action@v4` with `cache: true`. It sets `QT_ROOT_DIR`, which the presets read. Its default archives include qtsvg.
- ccache with `hendrikmuhs/ccache-action`, saved on `master` only.
- Windows: `ilammy/msvc-dev-cmd` so Ninja finds MSVC.
- Linux: `apt-get install ninja-build libxkbcommon-dev libxkbcommon-x11-0 libfreetype6 libgl1-mesa-dev libegl1 libfontconfig1 libdbus-1-3 libxcb-cursor0`. macOS: `brew install ninja` if it is missing.
- Steps: `cmake --preset ci`, `cmake --build --preset ci`, `ctest --preset ci`.

**BUILDING.md** says how to build on each system: install Qt 6.10.3 with the Maintenance Tool or aqtinstall, set `QT_ROOT_DIR`, then use the presets or the Taskfile.

## Part 2: core

The core links Qt Core only. Colours are `"#rrggbb"` strings here; `QColor` is used only in `ui`.

### Entities

`src/core/Entities.{h,cpp}`, adapted from Mirante's `Entities`. Copied as they are: the `Reader` that starts with a copy of the JSON as `extra` and removes each key it reads, `withExtra()`, `listToJson()`, the state strings, and `operator==` as `a.toJson() == b.toJson()`. Removed: priority, folders, dashboards, layouts, accounts, module settings.

Rules:

- `fromJson()` returns `std::nullopt` and sets `*error` when the object cannot be used, such as an entity without an `id` or an item without a `kind`. A field of the wrong type falls back to its default, and its value stays in `extra`, so it is written back unchanged.
- Unknown keys go to `extra`. `toJson()` writes the known fields, then `extra` over them. A `priority` key from another app lands in `extra` with no special code ([decision 0020](../decisions/0020-no-priority-or-focus.md)).
- Dates are kept as the strings read, so they are written back exactly.
- `schemaVersion` is the Store's business, not the entities'.
- A bad tab group or item makes its whole task file unusable, as in Mirante. The file then never enters the model, so M2 never writes over it.

```cpp
namespace mirantepages {

enum class TaskState { Active, Done, Archived };

struct Profile {
    QString id;
    QString name;
    QJsonObject extra;
    static std::optional<Profile> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

// workspace.mirantepages, without schemaVersion.
struct WorkspaceInfo {
    QString id;
    QString name;
    std::vector<Profile> profiles;   // stored order; bad or duplicate entries skipped
    QString defaultProfile;          // as stored
    QJsonObject extra;
    static std::optional<WorkspaceInfo> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Group {
    QString id;
    QString name;
    int order = 0;
    QString colour;    // "#rrggbb"; empty or invalid: a palette colour by id
    QString profile;   // written only when set
    QJsonObject extra;
    static std::optional<Group> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Project {
    QString id;
    QString groupId;
    QString name;
    int order = 0;
    QString trashedAt;   // ISO 8601 UTC; empty when not in the trash
    QJsonObject extra;
    bool isTrashed() const { return !trashedAt.isEmpty(); }
    static std::optional<Project> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Item {
    QString id;
    QString kind;               // required
    QString title;
    bool titleFromPage = false; // written only when true
    QJsonObject config;         // the kind's fields; kept as is for unknown kinds
    QString profile;            // written only when set
    QString addedAt;            // ISO 8601 UTC
    QString source;             // "extension" or empty; written only when set
    QJsonObject extra;
    static std::optional<Item> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct TabGroup {
    QString id;
    QString name;
    QString colour = QStringLiteral("grey");  // a Chrome colour name; unknown names kept
    QString profile;                          // written only when set
    std::vector<Item> items;                  // tab order
    QJsonObject extra;
    static std::optional<TabGroup> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct Task {
    QString id;
    QString projectId;
    QString title;
    TaskState state = TaskState::Active;
    int order = 0;
    std::vector<TabGroup> tabGroups;   // sidebar order
    QString trashedAt;
    QJsonObject extra;
    bool isTrashed() const { return !trashedAt.isEmpty(); }
    bool isClosed() const { return state != TaskState::Active; }
    static std::optional<Task> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

struct InboxEntry {
    QString id;
    Item item;              // required
    QString suggestedName;  // written only when set
    QJsonObject extra;
    static std::optional<InboxEntry> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};

QString taskStateToString(TaskState state);
std::optional<TaskState> taskStateFromString(const QString &text);

// operator== and operator!= for every struct above, through toJson().

} // namespace mirantepages
```

### Migrations and conflict names

`src/core/Migrations.{h,cpp}` and `src/core/ConflictNames.{h,cpp}` are copied as they are. There are no migration steps yet; the tests inject fake ones, as Mirante's do. `ConflictNames` recognises `.mirantepages` instead of `.mirante`. M1 lists conflict copies but does not act on them.

```cpp
namespace mirantepages::migrations {
enum class FileKind { Workspace, Group, Project, Task, InboxEntry };
constexpr int currentSchemaVersion = 1;
using Step = std::function<void(FileKind, QJsonObject &)>;
// Brings json up to currentSchemaVersion. False, with *error set, for a newer file.
bool migrate(FileKind kind, QJsonObject &json, QString *error = nullptr);
bool migrate(FileKind kind, QJsonObject &json, const std::vector<Step> &steps, QString *error = nullptr);
}

namespace mirantepages::conflicts {
// For a conflict copy such as "<uuid> (conflicted copy).json", the original file
// name "<uuid>.json". Empty for a file that is not a conflict copy.
QString originalOf(const QString &fileName);
}
```

### Model

`src/core/Model.{h,cpp}`, adapted from Mirante's `Model`. Kept: `std::map` storage, so pointers stay valid until the entity changes; setters that add or replace and emit nothing when the value is equal; removers that remove children first; indexes where the first holder of a duplicate id wins. Signals carry ids only; receivers look the entity up again.

`reset()` sets everything, then emits one `modelReset()`. Mirante's loader emitted it before the workspace name and profiles were set; this order fixes that. The setters and removers are not used by M1's loader, but M1 implements and tests them, because the sidebar and `TabGroupView` tests use them and M2 needs them.

Tab groups and items change through their task, since the task file is the unit of storage: `setTabGroup()` and `setItem()` replace the task and emit `taskChanged()`.

```cpp
namespace mirantepages {

struct ModelData {
    WorkspaceInfo workspace;
    std::vector<Group> groups;
    std::vector<Project> projects;
    std::vector<Task> tasks;
    std::vector<InboxEntry> inbox;
};

class Model : public QObject {
    Q_OBJECT
public:
    explicit Model(QObject *parent = nullptr);
    ~Model() override;

    void reset(ModelData data);   // replaces everything, then emits modelReset() once

    const WorkspaceInfo &workspace() const;
    const std::vector<Profile> &profiles() const;   // never empty: a "Default" profile if none

    const Group *group(const QString &id) const;            // nullptr for an unknown id
    const Project *project(const QString &id) const;
    const Task *task(const QString &id) const;
    const TabGroup *tabGroup(const QString &id) const;
    const Task *taskOfTabGroup(const QString &tabGroupId) const;
    const Item *item(const QString &id) const;
    const TabGroup *tabGroupOfItem(const QString &itemId) const;
    const InboxEntry *inboxEntry(const QString &id) const;

    std::vector<const Group *> groups() const;                              // unsorted
    std::vector<const Project *> projectsOfGroup(const QString &groupId) const;
    std::vector<const Task *> tasksOfProject(const QString &projectId) const;
    std::vector<const InboxEntry *> inboxEntries() const;                   // by addedAt, then id

    // True when the task, or its project, is in the trash.
    bool taskInTrash(const QString &taskId) const;

    void setWorkspace(const WorkspaceInfo &workspace);
    void setGroup(const Group &group);
    void setProject(const Project &project);
    void setTask(const Task &task);
    void setTabGroup(const QString &taskId, const TabGroup &tabGroup);  // add or replace, then taskChanged
    void setItem(const QString &tabGroupId, const Item &item);          // add or replace, then taskChanged
    void setInboxEntry(const InboxEntry &entry);
    void removeGroup(const QString &id);       // removes its projects and their tasks first
    void removeProject(const QString &id);     // removes its tasks first
    void removeTask(const QString &id);
    void removeInboxEntry(const QString &id);

signals:
    void modelReset();
    void workspaceChanged();
    void groupAdded(const QString &id);
    void groupChanged(const QString &id);
    void groupRemoved(const QString &id);
    void projectAdded(const QString &id);
    void projectChanged(const QString &id);
    void projectRemoved(const QString &id);
    void taskAdded(const QString &id);
    void taskChanged(const QString &id);
    void taskRemoved(const QString &id);
    void inboxEntryAdded(const QString &id);
    void inboxEntryChanged(const QString &id);
    void inboxEntryRemoved(const QString &id);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
```

### Store

`src/core/Store.{h,cpp}`, adapted from the loading path of Mirante's `Store`: `parseFile`, the check that an entity's id matches its file name, `readFolder`, the parent checks, `newerFiles`, `serialise` and `toBytes`. Writing, watching and conflict handling come in M2; their places in the class are marked.

Loading a folder:

1. The folder must hold `workspace.mirantepages`. If not, `open()` fails and the model is unchanged.
2. `newerFiles()` looks for any file with a `schemaVersion` above the current one. If there is one, `open()` fails, names the files, and the model is unchanged ([data model](../data-model.md#files)).
3. It reads `workspace.mirantepages`, then `groups/`, `projects/`, `tasks/` and `inbox/`. Only `*.json` files are read; hidden files are skipped. Conflict copies are listed in `conflictCopies` and not read.
4. A file that cannot be parsed, has no usable entity, or whose id differs from its file name is a problem. It is left out of the model.
5. A project whose group is missing, or a task whose project is missing or left out, is a problem and is left out.
6. The model gets everything in one `reset()`.

Problems are sorted by file, then message, so tests never depend on hash order.

```cpp
namespace mirantepages {

struct LoadProblem {
    QString file;      // relative to the workspace folder, with forward slashes
    QString message;   // through tr()
};

struct LoadResult {
    bool opened = false;
    QString error;                       // why it was not opened; empty when opened
    std::vector<LoadProblem> problems;   // files left out; sorted
    QStringList conflictCopies;          // relative paths, sorted; not read
};

namespace store {
QString workspaceFileName();                       // "workspace.mirantepages"
bool isWorkspace(const QString &dir);
QStringList newerFiles(const QString &dir);        // relative paths, sorted
QStringList conflictCopies(const QString &dir);    // relative paths, sorted
// Reads dir into model with one reset(). Does not check isWorkspace or newerFiles.
LoadResult load(const QString &dir, Model &model);
// Every file of the model, by relative path, each with its schemaVersion.
std::map<QString, QJsonObject> serialise(const Model &model);
// Indented JSON; QJsonObject already keeps keys sorted.
QByteArray toBytes(const QJsonObject &json);
}

class Store : public QObject {
    Q_OBJECT
public:
    explicit Store(Model &model, QObject *parent = nullptr);
    ~Store() override;

    // Checks isWorkspace and newerFiles, then loads. The model is unchanged on failure.
    // A dir starting with ":" (the sample) is always read-only.
    LoadResult open(const QString &dir);
    void close();                     // empties the model
    QString dir() const;              // empty when closed
    bool isReadOnly() const;          // true in M1
    const LoadResult &lastResult() const;
    // M2: writing with FileWriter, watching with FolderWatcher, conflicts.

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
```

### Sorting

`src/core/Sorting.{h,cpp}`, adapted from Mirante's. Groups, projects and tasks are sorted by `order`, then name or title ignoring case, then id. Tab groups and items are not sorted: the order in the file is the order shown. Trashed projects and tasks are left out. Done and archived tasks are left out unless `showClosedTasks` is on; then they are kept, and the sidebar dims them.

```cpp
namespace mirantepages::sorting {
bool groupBefore(const Group &a, const Group &b);
bool projectBefore(const Project &a, const Project &b);
bool taskBefore(const Task &a, const Task &b);
std::vector<const Group *> sortedGroups(std::vector<const Group *> groups);
std::vector<const Project *> sortedProjects(std::vector<const Project *> projects);     // no trashed
std::vector<const Task *> sortedTasks(std::vector<const Task *> tasks, bool showClosedTasks); // no trashed
}
```

### Colours

`src/core/GroupColours.{h,cpp}`, copied from Mirante with its eight-colour palette and FNV-1a hash, so both apps give a group the same colour. A new `tabgroupcolours` namespace in the same files maps Chrome's tab group colour names to colours.

```cpp
namespace mirantepages::groupcolours {
const QStringList &palette();
bool isValid(const QString &colour);           // "#rrggbb"
QString fallback(const QString &groupId);      // palette colour by hash of the id
QString of(const Group &group);                // its colour if valid, else fallback
QString ofTabGroup(const Model &model, const QString &tabGroupId);  // its group's colour; empty if unknown
}

namespace mirantepages::tabgroupcolours {
const QStringList &names();   // grey, blue, red, yellow, green, pink, purple, cyan, orange
bool isKnown(const QString &name);
QString hex(const QString &name, bool dark);   // an unknown name gives grey
}
```

The values are Chrome's tab group colours, from Chromium's `chrome/browser/ui/color/tab_group_color_ids.h` (`gfx::kTabGroup<Name>LightMode` and `DarkMode`), which `chrome_color_mixer.cc` uses for the tab strip's group colour. The hand checks compare them with Chrome.

| Name | Light | Dark |
|---|---|---|
| grey | `#5f6369` | `#dfe2e9` |
| blue | `#436bd7` | `#a8bcff` |
| red | `#db1b2b` | `#ff928b` |
| yellow | `#ffd036` | `#ffdd7a` |
| green | `#188129` | `#87eb84` |
| pink | `#c809a8` | `#ff96de` |
| purple | `#9d39f3` | `#cb93ff` |
| cyan | `#007b83` | `#88e3eb` |
| orange | `#ff9436` | `#ffb379` |

### Device settings

`src/core/DeviceSettings.{h,cpp}`, adapted from Mirante's, with only what M1 uses. Keys follow Mirante's. The open tab groups are restored from M3.

```cpp
namespace mirantepages {

struct SidebarState {
    QStringList collapsed;   // groups and projects, which start expanded
    QStringList expanded;    // tasks and tab groups, which start collapsed
    bool showClosedTasks = false;
};

class DeviceSettings {
public:
    DeviceSettings();                                  // the app's QSettings
    explicit DeviceSettings(const QString &iniFile);   // tests
    ~DeviceSettings();

    QString lastWorkspace() const;
    void setLastWorkspace(const QString &dir);
    QStringList recentWorkspaces() const;              // most recent first, at most 10
    void addRecentWorkspace(const QString &dir);       // moves it first
    void removeRecentWorkspace(const QString &dir);
    void clearRecentWorkspaces();

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);
    QByteArray splitterState() const;
    void setSplitterState(const QByteArray &state);

    // Per workspace, keyed by a hash of its cleaned path, as in Mirante.
    SidebarState sidebarState(const QString &workspaceDir) const;
    void setSidebarState(const QString &workspaceDir, const SidebarState &state);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
```

### The sample workspace

`resources/sample/` is the sample workspace. It is compiled in as `:/sample`, which the app opens when it has no workspace yet, and which File > Open Sample Workspace opens. It must load with no problems and no conflict copies. Tests read it from the source tree through `MP_SAMPLE_DIR`.

Ids are valid UUIDs with one leading digit per kind, so they are readable: `a…` groups, `b…` projects, `c…` tasks, `d…` tab groups, `e…` items, `f…` Inbox entries, such as `a0000000-0000-4000-8000-000000000001`. Files are written in `toBytes()` format, with every field that `toJson()` always writes, so the write-back test can compare bytes.

| File | Content |
|---|---|
| `workspace.mirantepages` | name "Sample workspace"; profiles `default` ("Default") and Work (a UUID); `defaultProfile` `default` |
| `groups/a…01` | "Work", order 0, profile Work, and an unknown field `"futureField": {"tags": ["office"]}` |
| `groups/a…02` | "Personal", order 1, colour `#22c55e` |
| `projects/b…01`, `b…02` | "Backend" and "Website", in Work |
| `projects/b…03` | "Home", in Personal |
| `projects/b…04` | "Old trip", in Personal, in the trash |
| `tasks/c…01` | "Release 2.4", active, in Backend. Tab group "Review MR 13500" (blue) with three web items: one with `titleFromPage`, one with its own profile, one with `source: "extension"`. Tab group "Release notes" (green) with a Markdown item and a web item. |
| `tasks/c…02` | "Upgrade Go", done, in Backend. Tab group (grey). |
| `tasks/c…03` | "Old spike", archived, in Backend. Tab group (purple). |
| `tasks/c…04` | "Redesign", active, in Website. Tab group (pink) with its own profile. Tab group (orange) with an item of the unknown kind `pdf` and an item with a `priority` field. |
| `tasks/c…05` | "Plan holidays", active, in Home, in the trash. Tab group (cyan). |
| `tasks/c…06` | "Flights", active, in the trashed project. Tab groups (yellow) and (red). |
| `inbox/f…01` | a web item from the extension, with `suggestedName` "Research" |
| `inbox/f…02` | a Markdown item |

This covers all nine colours, the three task states, both kinds of trash, an unknown kind and unknown fields.

`tests/data/` holds the test-only workspaces:

- `problems/`: a file that is not JSON, a group whose id differs from its file name, an item without a kind, a project whose group is missing, a task under that project, and conflict copies of a group file and of `workspace.mirantepages`;
- `newer/`: a valid workspace with one project file at `schemaVersion` 2;
- `not-a-workspace/`: a folder with a `groups/` folder and no `workspace.mirantepages`.

## Part 3: item kinds

`src/kinds/`, new. M1 needs only a kind's name, icon and address, for the sidebar and the placeholder views. The rest of [item kinds](../item-kinds.md) (`acceptsUrl`, `configFromUrl`, views) is added in M3.

```cpp
namespace mirantepages {

class ItemKind {
public:
    virtual ~ItemKind() = default;
    virtual QString id() const = 0;        // "web", "markdown"
    virtual QString name() const = 0;      // through tr(): "Web page", "Markdown"
    virtual QString iconName() const = 0;  // a line icon in resources/icons, without ".svg"
    // The address the item shows, such as config.url for a web page. Empty if none.
    virtual QString address(const QJsonObject &config) const = 0;
};

class KindRegistry {
public:
    KindRegistry();
    ~KindRegistry();
    void add(std::unique_ptr<ItemKind> kind);
    const ItemKind *find(const QString &id) const;   // nullptr for a kind this build does not know
    std::vector<const ItemKind *> all() const;        // in the order added
private:
    std::vector<std::unique_ptr<ItemKind>> kinds;
};

void registerKinds(KindRegistry &registry);   // src/kinds/registerKinds.cpp: web, then markdown

} // namespace mirantepages
```

`src/kinds/web/WebKind.{h,cpp}` (icon `page`, address `config.url`) and `src/kinds/markdown/MarkdownKind.{h,cpp}` (icon `note`, no address).

## Part 4: look and platform

### AppStyle and its helpers

| Mirante | Mirante Pages | Change |
|---|---|---|
| `src/ui/AppStyle.{h,cpp}` | `src/ui/AppStyle.{h,cpp}` | None to the drawing ([decision 0022](../decisions/0022-mirante-look.md)). Includes and namespace; the class name it checks becomes `"mirantepages::SidebarTree"`. |
| `colourDot`, `isColourDot`, `SwatchIconEngine` from `src/ui/ColourChooser.{h,cpp}` | `src/ui/ColourDot.{h,cpp}` | Only those parts. The colour chooser comes in M2. |
| `tabbar::paintTabs`, `setSelectionShown`, `selectionShown` from `src/ui/RootTabBar.cpp` | `src/ui/TabBars.{h,cpp}` | `paintTabs` takes `std::function<bool(int)> italic` instead of one index, ready for M3's temporary tabs. |
| `src/items/PaintedIconEngine.h` | `src/ui/PaintedIconEngine.h` | Namespace. |
| `src/layout/CellStyle.{h,cpp}` and the copies of `mix()` | `src/ui/Tints.{h,cpp}` | One `mix()`; header tint, warning colours; tint strengths as constants. |
| `src/platform/AttachedDialogs.{h,cpp}`, `AttachedDialogsMac.mm` | `src/platform/` | Namespace. |
| `src/platform/DialogScreens.{h,cpp}` | `src/platform/` | Namespace. |

```cpp
namespace mirantepages {

class AppStyle : public QProxyStyle { /* Mirante's declaration, unchanged */ };

QIcon colourDot(const QColor &colour);   // a round swatch; AppStyle keeps its colour on the current tab
bool isColourDot(const QIcon &icon);

namespace tabbar {
void paintTabs(QTabBar *bar, const std::function<bool(int)> &italic);
void setSelectionShown(QTabBar *bar, bool shown);
bool selectionShown(const QTabBar *bar);
}

namespace tints {
constexpr qreal projectStrength = 0.10;    // sidebar project rows
constexpr qreal itemStripStrength = 0.12;  // item tab strip and, in M3, the page toolbar
QColor mix(const QColor &base, const QColor &colour, qreal amount);
// Sets the widget's Window colour to mix(application Window, colour, strength), with autoFillBackground.
void tintHeader(QWidget *widget, qreal strength, const QColor &colour);
QColor problemFill();   // amber
QColor problemText();   // dark text on amber
QColor tabGroupColour(const QString &name, const QPalette &palette);  // dark values when Window is dark
}

QIcon lineIcon(const QString &name);   // ":/icons/<name>.svg"; one place for a later dark-mode change

namespace platform {
void installAttachedDialogs();   // in main(); does nothing outside macOS
void installDialogScreens();     // in main(); does nothing outside Windows
}

} // namespace mirantepages
```

**Light and dark.** Colours that are set into a palette, such as the sidebar grey, the strip tint and the warning bar, do not follow a change of the system's mode by themselves. Each widget that sets one derives it again from `QApplication::palette()` in `changeEvent(QEvent::ApplicationPaletteChange)`. Mirante does this in only one place; M1 does it everywhere.

### Icons

Line icons, 16 by 16, `stroke="#4b5563"`, `stroke-width="1.2"`, round caps and joins, no fill, one colour, so `AppStyle` can recolour them on the current tab.

- Copied from Mirante: `filter`, `expand-all`, `collapse-all`.
- New, drawn the same way: `inbox`, `page` (Web page), `note` (Markdown), `unknown` (a kind this build does not know).

## Part 5: sidebar

Adapted from Mirante's `SidebarModel`, `SidebarDelegate`, `SidebarTree` and `Sidebar`. Removed: priority markers, attention badges, the hover tint, the state tabs, the trash list, drag and drop, and the context menus (M2).

**Structure.** The tree has the Inbox first, then groups, projects, tasks, tab groups and items. Groups, projects and tasks are sorted with `Sorting`. Tab groups and items keep their stored order. A tab group shows its colour dot and its number of items. Items show their kind's icon, or `unknown`.

**Model.** As in Mirante: a flat `std::vector` of nodes, with each `QModelIndex` holding a node's position, and a hash from id to node. Ids are UUIDs that are unique across the workspace, so every node is found by id. On any Model signal the tree is built again. If the rows are the same, it emits `dataChanged` for the changed rows; otherwise it resets. `groupChanged` repaints the group's project rows too, because of the tint. `modelReset` always resets.

**Drawing.** As in Mirante: `SidebarTree::drawRow` paints the rounded selection in the active highlight and the tinted project rows, inset by 6 pixels with a radius of 5. The tree's base is the window colour, and `Sidebar` sets its own window colour to `mix(Window, WindowText, 0.04)`. The inactive highlight is the active one. `SidebarDelegate` draws group pills as Mirante does, dims closed tasks and every row under them to 0.5 opacity, and draws the count dimmed at the right, narrowing the text so it elides before the count.

**Header.** A row above the tree: the workspace name, bold and elided, then the buttons for the filter (show done and archived tasks), expand all and collapse all.

**Opening.** A click on a tab group, or `Enter` on it, asks to open it. A click on an item asks to open its tab group at that tab. A click on the Inbox asks to open the Inbox. A click on a branch arrow only expands or collapses. On macOS, `QTreeView` does not emit `activated` for `Enter`, so `SidebarTree` handles the key itself.

**Expansion.** Groups and projects start expanded; tasks and tab groups start collapsed. The state is kept per workspace in `DeviceSettings` and applied again after every reset.

```cpp
namespace mirantepages {

inline const QString kInboxId = QStringLiteral("inbox");

class SidebarModel : public QAbstractItemModel {
    Q_OBJECT
public:
    enum class Kind { Inbox, Group, Project, Task, TabGroup, Item };
    enum Role {
        KindRole = Qt::UserRole + 1,  // Kind, as int
        IdRole,                       // entity id; kInboxId for the Inbox
        TaskIdRole,                   // tasks, tab groups, items
        TabGroupIdRole,               // tab groups, items
        GroupColourRole,              // groups, projects: QColor
        CountRole,                    // Inbox: entries; tab groups: items; else no value
        ClosedRole,                   // true for a done or archived task and every row under it
    };
    SidebarModel(const Model &model, const KindRegistry &kinds, QObject *parent = nullptr);
    ~SidebarModel() override;

    void setShowClosedTasks(bool show);   // resets the model
    bool showClosedTasks() const;
    QModelIndex indexOf(const QString &id) const;   // invalid if not shown

    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

class SidebarDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit SidebarDelegate(QObject *parent = nullptr);
    static constexpr qreal dimmedOpacity = 0.5;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    static QRect countRect(const QStyleOptionViewItem &option, const QModelIndex &index);
protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;
};

class SidebarTree : public QTreeView {
    Q_OBJECT
public:
    explicit SidebarTree(QWidget *parent = nullptr);
    static constexpr int selectionInset = 6;   // the rounded selection's inset; the count sits inside it
signals:
    void enterPressed(const QModelIndex &index);   // Enter or Return, on every platform
protected:
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
};

class Sidebar : public QWidget {
    Q_OBJECT
public:
    Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~Sidebar() override;

    SidebarModel *model() const;
    SidebarTree *tree() const;
    void setShowClosedTasks(bool show);   // also checks the filter button
    bool showClosedTasks() const;
    void expandAll();     // projects first, then tasks
    void collapseAll();   // tasks first, then projects
    SidebarState state() const;
    void setState(const SidebarState &state);
    void reveal(const QString &id);   // expands its parents and selects it

signals:
    void tabGroupOpenRequested(const QString &tabGroupId, const QString &itemId);  // itemId may be empty
    void inboxOpenRequested();
    void showClosedTasksChanged(bool show);

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
```

## Part 6: main window, tabs and placeholder views

**`MainWindow`** is a horizontal `QSplitter`: the sidebar, 260 pixels wide at first, and the content. The content holds, from the top: the warning bar, the `TopTabBar`, and a `QStackedWidget` with one view per open tab: a `TabGroupView`, or the `InboxView`. With nothing open, the stack shows "Open a tab group from the sidebar."

- **Menus.** File: Open Workspace… (`Ctrl+O`), Open Recent (built when shown: up to ten folders, "No Recent Workspaces" when empty, Clear Recent), Open Sample Workspace, Quit (`Ctrl+Q`). View: Show Done and Archived Tasks (checkable, in step with the sidebar's filter button), Expand All, Collapse All. Help: About Mirante Pages.
- **Opening a workspace.** Open Workspace… asks for the `workspace.mirantepages` file, as Mirante does. `openWorkspace()` accepts the folder or that file. It calls `Store::open()`. On success it closes every open tab, saves the last workspace, adds it to the recent list, applies the sidebar state and sets the title. On failure the current workspace and its tabs stay, and the warning bar shows the error. The sample is never added to the recent list; opening it clears the last workspace, as in Mirante. A recent folder that is gone shows a warning and leaves the list.
- **Start.** `main.cpp` calls `openStartWorkspace()` with the folder given by `--workspace <folder>`, if any. It opens that folder, else the last workspace if it still is one, else the sample. If the folder is refused, it opens the sample and the warning bar keeps the refusal. The last workspace setting is then kept, so the folder is tried again at the next start.
- **Title.** "Workspace name - Mirante Pages". The name is the workspace's name, else its folder's name.
- **Warning bar.** Copied from Mirante: dark text on amber, no frame, a close button. It shows load problems ("2 files could not be read" with the first problem), a refused workspace, and a missing recent folder. Conflict copies wait for M2.
- **Open tab groups.** Opening a tab group adds its top tab after the current one and makes it current. Opening it again only makes it current, at the given item if one is given. Closing a top tab closes the view. A tab group that leaves the model closes its tab.
- **Device settings.** Geometry and splitter state are restored at start and saved at quit. The sidebar state is saved when the workspace changes and at quit.

**`TopTabBar`**, adapted from Mirante's `RootTabBar`: closable, movable, no base line, not expanding, scroll buttons, names elided at the right, a middle click closes. Each tab holds a tab group id, or `kInboxId`. A tab group's tab shows `colourDot` in its Chrome colour, its name, and the tooltip "Group / Project / Task". The Inbox tab shows the `inbox` icon.

**`TabStrip`**: a `QTabBar` of the items of one tab group, in order, with each item's kind icon and title. In M1 it is not closable or movable and has no `+` button. Both bars use `tabbar::paintTabs`, so each shows its own current tab.

**`TabGroupView`** holds a header widget with the `TabStrip`, tinted with `tints::itemStripStrength` of the group's colour, then a `QStackedWidget` with one `ItemPlaceholder` per item.

- It matches tabs to items by id ([architecture](../architecture.md#data-flow)). On `taskChanged` for its task, it reorders, adds and removes tabs, and keeps the views of items that remain.
- It tints the header again on `groupChanged` and on a palette change.
- When its tab group leaves the model, it emits `tabGroupRemoved()`.

**`ItemPlaceholder`** shows the item's title, its kind's name and its address. For an unknown kind it says "This item is of the kind 'pdf', which this version of Mirante Pages cannot show." Its kind and config are kept.

**`InboxView`**, read-only in M1: a list of the Inbox entries with title, address, the date added, and the suggested name.

```cpp
namespace mirantepages {

class TopTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit TopTabBar(QWidget *parent = nullptr);
    int indexOfTab(const QString &id) const;   // tab group id or kInboxId; -1 if absent
    QString idAt(int index) const;
signals:
    void tabPressed(int index);
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;   // middle click: tabCloseRequested
    void paintEvent(QPaintEvent *event) override;
};

class TabStrip : public QTabBar {
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = nullptr);
    int indexOfItem(const QString &itemId) const;
    QString itemAt(int index) const;
protected:
    void paintEvent(QPaintEvent *event) override;
};

class ItemPlaceholder : public QWidget {
    Q_OBJECT
public:
    ItemPlaceholder(const Item &item, const ItemKind *kind, QWidget *parent = nullptr);
    void setItem(const Item &item, const ItemKind *kind);
};

class TabGroupView : public QWidget {
    Q_OBJECT
public:
    TabGroupView(const Model &model, const KindRegistry &kinds, const QString &tabGroupId,
                 QWidget *parent = nullptr);
    ~TabGroupView() override;
    QString tabGroupId() const;
    QString currentItemId() const;
    void setCurrentItem(const QString &itemId);
    TabStrip *strip() const;
    QWidget *header() const;
    QWidget *viewOf(const QString &itemId) const;   // nullptr if absent
signals:
    void currentItemChanged(const QString &itemId);
    void tabGroupChanged();   // name or colour: the window updates the top tab
    void tabGroupRemoved();   // gone from the model: the window closes the top tab
protected:
    void changeEvent(QEvent *event) override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

class InboxView : public QWidget {
    Q_OBJECT
public:
    InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~InboxView() override;
    int rowCount() const;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
               QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openWorkspace(const QString &path);   // folder or its workspace.mirantepages
    void openStartWorkspace(const QString &requested = {});   // see Start above
    void openSampleWorkspace();
    QString workspace() const;

    void openTabGroup(const QString &tabGroupId, const QString &itemId = {});
    void openInbox();
    void closeTab(const QString &id);   // tab group id or kInboxId
    QStringList openTabs() const;       // in tab order
    QString currentTab() const;

    Sidebar *sidebar() const;
    TopTabBar *topTabBar() const;
    TabGroupView *tabGroupView(const QString &tabGroupId) const;   // nullptr if not open
    QString warningText() const;        // empty when the warning bar is hidden

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
```

`main.cpp`: create `QApplication` with the names from `Version.h`; set `AppStyle` around the platform style; install attached dialogs and dialog screens; create `Model`, `Store`, `DeviceSettings`, `KindRegistry` with `registerKinds()`, and `MainWindow`; open the start workspace; show the window.

## Tests

One executable per file, on the offscreen platform.

| Test | Covers |
|---|---|
| `core/tst_entities` | defaults and fields of every entity; task states; `titleFromPage`, `profile`, `source` and `suggestedName` written only when set; item config kept as is; an unknown tab group colour kept; unknown fields kept, nested too; `priority` kept as an unknown field; wrong types fall back and keep their value; bad data rejected with an error; round trips |
| `core/tst_migrations` | Mirante's tests, with `FileKind::InboxEntry` |
| `core/tst_conflict_names` | conflict copy names of Dropbox, iCloud, Syncthing and others, with `.json` and `.mirantepages`; ordinary names |
| `core/tst_model` | empty model has one profile; `reset` emits one signal after everything is set; lookups; children; tab group and item indexes; duplicate ids, first wins; `taskInTrash`; setters emit added, changed or nothing; `setTabGroup` and `setItem` emit `taskChanged`; removers remove children first; Inbox order; unknown ids are ignored |
| `core/tst_store_load` | the sample loads with no problems and one reset, and its counts and details are right; `:/sample` loads; each case of `tests/data/problems`; `newer` is refused and leaves the model unchanged; `not-a-workspace` is refused; conflict copies are listed and not read; an empty folder; problems are sorted |
| `core/tst_write_back` | `serialise` of the loaded sample equals each file's bytes, so unknown fields and field order survive; `toBytes` is indented and sorted |
| `core/tst_sorting` | groups, projects and tasks by order, name and id; input order does not matter; trashed entries left out; closed tasks hidden, and shown on request |
| `core/tst_group_colours` | Mirante's tests; `ofTabGroup`; every Chrome name known, light and dark; an unknown name gives grey |
| `core/tst_device_settings` | empty at first; last workspace; recent list most recent first, without duplicates, at most ten; remove and clear; geometry; sidebar state per workspace |
| `kinds/tst_kind_registry` | web and Markdown registered in order; names, icons, addresses; an unknown id gives nullptr |
| `platform/tst_attached_dialogs`, `platform/tst_dialog_screens` | Mirante's tests |
| `ui/tst_app_style` | metrics: close button on the right, no overlap; a selected tab's shape is filled with the highlight; a line icon on the current tab takes the highlighted text colour and a colour dot keeps its colour; push buttons have no focus ring; `SidebarTree` inherits `"mirantepages::SidebarTree"`, the name `AppStyle` checks |
| `ui/tst_sidebar_model` | `QAbstractItemModelTester` on the sample; Inbox first, then the sorted tree; trashed and closed tasks hidden; `setShowClosedTasks` shows closed tasks with `ClosedRole` on them and their rows; roles: group colours, counts, tab group dot, unknown kind icon; `indexOf` for every kind; a same-shape change gives `dataChanged`, a new tab group gives a reset |
| `ui/tst_sidebar_delegate` | a closed row is painted at half opacity; the count's rect is at the right and narrows the text; the pill fill is `mix(Base, colour, 0.28)`; group rows are taller |
| `ui/tst_sidebar` | a click or `Enter` on a tab group asks to open it; a click on its branch arrow does not; a click on an item asks with the item's id; the Inbox asks to open the Inbox; the filter button and `setShowClosedTasks` agree; expansion defaults, and the state survives a reset; the name label follows the model; the inactive highlight equals the active one |
| `ui/tst_tab_group_view` | tabs match items in order; one placeholder per item; a reorder or a new item keeps the same views; a removed item drops its view; the header colour is `mix(Window, group colour, 0.12)`; it changes with the group's colour and with a dark palette; `tabGroupRemoved` when the tab group goes |
| `ui/tst_main_window` | opening the sample sets the title, the sidebar and the recent list; a refused folder shows the warning and keeps the workspace; a missing recent folder leaves the list; opening a tab group adds its tab after the current one and makes it current; opening it again adds no tab; the top tab has a colour dot and the name; closing and middle click close it; a tab group removed from the model closes its tab; the Inbox tab |

Dark mode is tested by setting a dark `QPalette` on the application, since the offscreen platform cannot change the system's mode.

## Tasks for parallel work

As in Mirante's [decision 0017](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0017-parallel-tasks-with-fixed-interfaces.md).

### Rules

- **Interfaces first.** T0 writes every header in this plan, with the declarations given here, and stub implementations that compile and do nothing. Later tasks implement behind those headers.
- **Each task owns its files.** A task changes only its files, and may add files in the folders it owns. If it needs a change to a header or to a file it does not own, it stops and reports the change. The coordinator makes it on `m1-app-skeleton`, and the task merges that branch and carries on.
- **Tests without the whole app.** Widget tasks build their model by hand with `Model::reset()`, so they do not wait for `Store`.
- **One compile at a time.** Agents run in parallel, but compiles on this machine do not. Each agent wraps every compile in the machine's build lock and builds with `-j 6`.

### Roles

- **The coordinator** is the main session. It does T0 and T8, starts each task when its needs are merged, and merges finished branches into `m1-app-skeleton` one at a time, building and testing after each.
- **An agent** gets one task. It works in its own worktree, on the branch named in the table, commits there and reports. It does not merge or push.
- **The user** approves this plan, does the checks in [m1-checks.md](m1-checks.md), and says when to push.

### Brief for an agent

> Read `CLAUDE.md`, `docs/README.md` and `docs/plans/m1-app-skeleton.md`, in particular the parts that task Tn names and its row in the task table. Implement Tn behind the existing headers, adapting the Mirante files the plan names. Mirante is at `<path>`; read it only. Change only the files Tn owns. If you need any other change, stop and report it. Build and test with the `dev` preset, every compile through the build lock. Commit on your branch with focused commits. Do not merge or push. Report what you did, the test results, and anything left open.

### Tasks

| Task | Branch | Work | Owns | Needs |
|---|---|---|---|---|
| T0 | `m1-app-skeleton` | Part 1 except CI: top `CMakeLists.txt`, `cmake/`, presets, `Taskfile.yml`, `VERSION`, `.gitattributes`, `.gitignore` entries, every library target, the test helpers and `tests/support`. Every header of parts 2 to 6, with stubs. Empty `resources/icons` and `resources/sample` with placeholders. `main.cpp` showing an empty `MainWindow`. One smoke test per test folder. The document changes listed above. | everything it creates; afterwards the headers and `CMakeLists.txt` files belong to the coordinator | none |
| T1 | `m1-ci` | The CI workflow and `BUILDING.md`. | `.github/`, `BUILDING.md` | T0 |
| T2 | `m1-entities` | Entities, Migrations, ConflictNames and their tests. | `src/core/{Entities,Migrations,ConflictNames}.cpp`, `tests/core/tst_{entities,migrations,conflict_names}.cpp` | T0 |
| T3 | `m1-model` | Model, Sorting, GroupColours with the Chrome colours, DeviceSettings and their tests. | `src/core/{Model,Sorting,GroupColours,DeviceSettings}.cpp`, their tests | T0 |
| T4 | `m1-look` | Part 4: `AppStyle`, `ColourDot`, `TabBars`, `PaintedIconEngine`, `Tints`, `lineIcon`, the icons, `AttachedDialogs`, `DialogScreens`, and their tests. | `src/ui/{AppStyle,ColourDot,TabBars,Tints,LineIcons}.cpp`, `src/ui/PaintedIconEngine.h`, `src/platform/*.cpp`, `src/platform/*.mm`, `resources/icons/`, `tests/ui/tst_app_style.cpp`, `tests/platform/` | T0 |
| T5 | `m1-store` | Store, the sample workspace, the test-only workspaces, `tst_store_load`, `tst_write_back`. | `src/core/Store.cpp`, `resources/sample/`, `tests/data/`, those tests | T2, T3 |
| T6 | `m1-sidebar` | Part 5 and its tests. | `src/ui/Sidebar*.cpp`, `tests/ui/tst_sidebar*.cpp` | T3, T4 |
| T7 | `m1-window` | Part 3 and Part 6: kinds, tab bars, `TabGroupView`, `ItemPlaceholder`, `InboxView`, `MainWindow`, `main.cpp`, and their tests. | `src/kinds/`, `src/ui/{TopTabBar,TabStrip,TabGroupView,ItemPlaceholder,InboxView,MainWindow}.cpp`, `src/main.cpp`, `tests/kinds/`, `tests/ui/tst_{tab_group_view,main_window}.cpp` | T3, T4; T5 for `tst_main_window` |
| T8 | none | The coordinator: connect what is left, build and test both presets, the review, the roadmap. | any | all |

### Waves

| Wave | Tasks | At the same time |
|---|---|---|
| 0 | T0 | 1 |
| 1 | T1, T2, T3, T4 | 4 |
| 2 | T5, T6, T7 | 3; T5 is merged before T7 |
| 3 | T8 | 1 |

## Checking

- **Automatic:** the tests above, in the `dev` and `release` presets on macOS, and in the `ci` preset on macOS, Windows and Linux once the user pushes.
- **Review:** a review agent reads the milestone's diff and this plan, and lists problems. The coordinator fixes or answers each one.
- **By hand:** [m1-checks.md](m1-checks.md), on macOS, in light and dark modes.

## Changes during implementation

These were decided while M1 was built, after the review.

- **Displayed names.** `src/ui/DisplayNames.{h,cpp}` gives one fallback for empty names, used by the sidebar, the top tabs, the item tabs and the placeholder: "Untitled tab group"; an item's address, then its kind's name, then "Untitled"; "Untitled workspace".
- **Sidebar rows** find their tab group through their task, and their item through their tab group, so damaged data with a duplicate id still shows each row's own entity.
- **`TopTabBar`** paints with Qt's own tab drawing while a tab is dragged, as Mirante's `RootTabBar` does, and with `tabbar::paintTabs` otherwise.
- **Done and archived tasks** keep Mirante's struck-out and italic fonts, on top of the dimming that [ui](../ui.md#look) asks for.
- **Qt sends a change of the application palette** to widgets as `QEvent::PaletteChange`, not `ApplicationPaletteChange`. Widgets that set palette colours handle both, and set a colour only when it differs, so setting it does not loop.

## Left for M2

- `WorkspaceInfo` drops profile entries it cannot use (no id, not an object, a repeated id). M1 writes nothing, so nothing is lost yet. Before M2 writes `workspace.mirantepages`, these entries must be kept and written back, as unknown fields are.

## Out of scope

- Writing files, watching the folder, conflict copies in the warning bar: M2.
- Creating, renaming, moving and deleting entities, context menus, drag and drop, the trash: M2.
- Web pages, profiles in use, the page toolbar, Markdown editing, restoring open tab groups, detached windows: M3.
- The `Ctrl+K` switcher and the keyboard shortcuts: M5.
- The single-instance lock: M3, with the web profiles.
