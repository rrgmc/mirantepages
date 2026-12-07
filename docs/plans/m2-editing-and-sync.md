# M2 code plan: editing and sync

This plan implements [milestone M2](../roadmap.md#m2-editing-and-sync). It builds on M1, which reads a workspace and writes nothing.

M2 makes the workspace editable and keeps it in step with the folder:

- `Store` writes every change with `QSaveFile`, 500 ms after the last change, and reloads changes made by another app instance or a sync tool.
- Groups, projects, tasks, tab groups and items can be created, renamed, recoloured, moved, reordered and deleted, from menus and by dragging in the sidebar.
- Tasks change state, and projects and tasks go to the trash and back.
- Conflict copies show in a bar with Keep current, Use other and Compare.
- The Inbox can be filed: by dragging entries onto a tab group, or with "Move to…", which opens the destination picker.

The code comes from Mirante's `mirante-core` where it exists: `Edits`, `FileWriter`, `FolderWatcher`, the writing half of `Store`, `ConflictBar`, `EntityActions`, `ColourChooser` and the group, project and task dialogs. Each copied file starts with a comment that names its source.

## Changes to the documents

These changes are made in the commit of task T0, after the user approves this plan.

- **[Decision 0025](../decisions/0025-trash-as-a-list-in-a-top-tab.md)**, proposed with this plan: the trash is a list opened as a top tab, like the Inbox, from a sidebar row shown only while the trash holds something. Mirante's sidebar tabs (Projects, Active, Done, Trash) are not copied.
- **[ui](../ui.md#sidebar)**:
  - The sidebar header gets a `+` button with New Group…, New Project…, New Task… and New Tab Group…, each for the selected row's parent where one is needed.
  - The context menus are listed per row, as in [Menus](#menus) below. A tab group's menu gets "New Web Page…" and "New Markdown Note". The tab strip's `+` button stays in M3.
  - `Delete` (and `Backspace` on macOS) on a sidebar row does what the row's delete command does. `F2` renames.
  - "Delete project…" and "Delete task…" move to the trash without asking. Holding Shift deletes for good after a confirmation, as in Mirante. Deleting a group asks first and names what goes with it. Removing a tab group or an item asks first unless Shift is held, then shows the Undo bar, as [decision 0016](../decisions/0016-closing-a-tab-removes-the-item-after-confirmation.md) says for tabs.
  - A new **Trash** section, from decision 0025.
  - The **Inbox** section: the list allows several selected entries; `Delete` deletes them; double-clicking an entry to preview it waits for M3.
- **[Data model](../data-model.md#device-settings)**: the recent destinations are kept per workspace, at most eight.
- **[Overview](../overview.md)** or **[ui](../ui.md)**, wherever starting the app is described: `--settings <file>` keeps this computer's settings in an INI file instead, so two instances on one computer can test sync, as in Mirante.
- **[Architecture](../architecture.md#main-classes)**: add `EntityActions`, `FileWriter`, `FolderWatcher`, `ConflictBar`, `DestinationPicker` and `TrashView` to the classes, and the M2 test files to [Tests](../architecture.md#tests).
- **[Item kinds](../item-kinds.md#the-kind-interface)**: `newConfig()` is added beside `configFromUrl()`, for a kind that has no address, such as Markdown.

## Headers

The headers that task T0 commits are the reference. Where they differ from the declarations below, such as small additions for tests, the headers are right.

## Source layout

New files, in the existing libraries. The globbing of M1 picks them up, so no `CMakeLists.txt` changes.

```
src/core/
  Edits.{h,cpp}             pure changes to entities           (from Mirante's Edits)
  FileWriter.{h,cpp}        debounced QSaveFile writes          (from Mirante's FileWriter)
  FolderWatcher.{h,cpp}     QFileSystemWatcher, quiet time      (from Mirante's FolderWatcher)
src/ui/
  EntityActions.{h,cpp}     every create, edit, move and delete (from Mirante's EntityActions)
  ColourChooser.{h,cpp}     group colour swatches               (from Mirante's ColourChooser)
  TabGroupColourChooser.{h,cpp}  the nine Chrome colours
  GroupDialog.{h,cpp}       name, colour                        (from Mirante's GroupDialog)
  ProjectDialog.{h,cpp}     name, group                         (from Mirante's ProjectDialog)
  TaskDialog.{h,cpp}        title, project, state               (from Mirante's TaskDialog)
  TabGroupDialog.{h,cpp}    name, colour
  ItemDialog.{h,cpp}        title, and the address of a web page
  DestinationPicker.{h,cpp} search, recent destinations, tree
  ConflictBar.{h,cpp}       conflict copies                     (from Mirante's ConflictBar)
  UndoBar.{h,cpp}           "Removed 'title'. Undo", ten seconds
  TrashView.{h,cpp}         the trash as a list, in a top tab
  DragData.{h,cpp}          the MIME types of sidebar and Inbox drags
```

Changed files: `Entities.cpp` (profile entries kept), `Model`, `Store`, `DeviceSettings`, `ItemKind.h` and both kinds, `SidebarModel`, `Sidebar`, `InboxView`, `TabGroupView`, `MainWindow`, `main.cpp`.

## Part 1: core

### Profile entries kept

M1 left this for M2. `WorkspaceInfo::fromJson()` drops a profile entry it cannot use: no id, not an object, or a repeated id. Such an entry now goes to a new member, `QJsonArray otherProfiles`, in the order read. `toJson()` writes the usable profiles, in their order, followed by `otherProfiles` unchanged. `Model::profiles()` is unchanged. Equality compares the JSON, so it includes them.

### Edits

`src/core/Edits.{h,cpp}`, adapted from Mirante's `Edits`. Pure functions: each takes values and returns changed values, for the `Model` setters. They do not touch the model, so they are tested without one.

```cpp
namespace mirantepages::edits {

QString newId();          // a new UUID without braces
QString nowUtc();         // "2026-12-07T10:15:00Z": ISO 8601 UTC, to the second

// New entities, with order 0. Callers set order to nextOrder() of the
// siblings, so the new one comes last.
Group newGroup(const QString &name);
Project newProject(const QString &groupId, const QString &name);
Task newTask(const QString &projectId, const QString &title);   // active, no tab groups
TabGroup newTabGroup(const QString &name, const QString &colour = QStringLiteral("grey"));
Item newItem(const QString &kind, const QString &title, const QJsonObject &config);  // addedAt = nowUtc()

// One more than the highest order of the siblings, or 0 for none.
int nextOrder(const std::vector<int> &orders);

// Moves an entity to index among its siblings and renumbers order from 0.
// siblings are every group, or every project of one group, or every task of
// one project, hidden and trashed ones included, in any order; the moved one
// is among them, with its new parent already set. index counts the others in
// sorted order (sorting.h) and is clamped. Returns only the siblings whose
// order changed, ready for the setters.
std::vector<Group> moveGroup(std::vector<Group> groups, const QString &id, int index);
std::vector<Project> moveProject(std::vector<Project> siblings, const QString &id, int index);
std::vector<Task> moveTask(std::vector<Task> siblings, const QString &id, int index);

// Within one task. index counts the list without the entry and is clamped;
// -1 means the end. An unknown id returns the task unchanged.
Task insertTabGroup(Task task, const TabGroup &tabGroup, int index);
Task removeTabGroup(Task task, const QString &tabGroupId);
Task insertItem(Task task, const QString &tabGroupId, const Item &item, int index);
Task removeItem(Task task, const QString &itemId);

// The name to suggest for a tab group made from Inbox entries: their
// suggestedName when every entry has the same non-empty one, else empty.
QString suggestedName(const std::vector<const InboxEntry *> &entries);

} // namespace mirantepages::edits
```

### Model

Additions to `src/core/Model.{h,cpp}`:

```cpp
    std::vector<const Project *> projects() const;   // all, trashed included, unsorted
    std::vector<const Task *> tasks() const;         // all, trashed included, unsorted

    // Moves a tab group to index in the task toTaskId, within its task or to
    // another. index counts the destination's tab groups without the moved
    // one, clamped; -1 is the end. Emits taskChanged(toTaskId), then
    // taskChanged(from) when the tasks differ, so Store writes the new file
    // first (data-model.md#tab-group). Nothing happens for an unknown id.
    void moveTabGroup(const QString &tabGroupId, const QString &toTaskId, int index);
    // The same for an item, to index in the tab group toTabGroupId, in its
    // task or another.
    void moveItem(const QString &itemId, const QString &toTabGroupId, int index);
    void removeTabGroup(const QString &id);   // taskChanged
    void removeItem(const QString &id);       // taskChanged
```

**Duplicate ids during a reload.** Another instance moves a tab group by writing the new task file first. While this instance has reloaded only that file, two tasks hold the tab group. `setTask()` accepts this: lookups by id (`tabGroup()`, `taskOfTabGroup()`, `item()`, `tabGroupOfItem()`) then find it in the task set last. When that task drops it, lookups find it in the other task, if that still holds it. The same holds for items. M1's rule that the first holder wins stays for `reset()`.

### FileWriter

`src/core/FileWriter.{h,cpp}`, adapted from Mirante's, with the same interface:

```cpp
class FileWriter : public QObject {
    Q_OBJECT
public:
    explicit FileWriter(const QString &dir, QObject *parent = nullptr);
    ~FileWriter() override;
    void setDelay(int ms);   // 500 by default; 0 writes on the next turn of the event loop
    // nullopt deletes the file. A later call for the same path replaces the
    // pending one and moves it to the end of the queue. Missing folders are made.
    void schedule(const QString &relPath, std::optional<QByteArray> content);
    void flush();            // writes everything pending now, in queue order
    bool pending() const;
    // Whether content is what this writer last wrote to relPath. For a file
    // it deleted, empty content matches.
    bool isOwnWrite(const QString &relPath, const QByteArray &content) const;
signals:
    void writeFailed(const QString &relPath, const QString &message);  // once until it succeeds
    void written(const QString &relPath);
private:
    struct Private;
    std::unique_ptr<Private> d;
};
```

One change from Mirante: pending writes happen in the order they were last scheduled. A move of a tab group schedules the new task file before the old one, so they are written in that order even if the old task was already pending.

### FolderWatcher

`src/core/FolderWatcher.{h,cpp}`, adapted from Mirante's, with its interface. It watches the top folder, for `workspace.mirantepages` and its conflict copies, and `groups/`, `projects/`, `tasks/` and `inbox/`, including folders made after it started, such as `inbox/` when the extension adds the first entry. The quiet time is 300 ms. It uses `store`'s rules for ignored files and conflict copies, so both agree: `Store.cpp`'s `isIgnored()` and `isEntityFile()` move to `store::isIgnored()` and `store::isEntityFile()` in `Store.h`.

### Store

`src/core/Store.{h,cpp}` gains Mirante's writing, reloading and conflicts. The M1 loading code stays.

```cpp
namespace store {
// ... M1 functions ...
bool isIgnored(const QString &fileName);      // hidden, lock, temporary and QSaveFile files
bool isEntityFile(const QString &fileName);   // "*.json" and not a conflict copy
// The content of one file the model would write, such as "tasks/<id>.json",
// with schemaVersion. nullopt if the entity is gone or the path names none.
// serialise() is built on it.
std::optional<QJsonObject> fileFor(const Model &model, const QString &relPath);
} // namespace store

class Store : public QObject {
    Q_OBJECT
public:
    explicit Store(Model &model, QObject *parent = nullptr);
    ~Store() override;

    // Checks, flushes and stops the previous folder, loads dir, then writes
    // and watches it. A dir starting with ":" (the sample) is read-only: edits
    // change the model only.
    LoadResult open(const QString &dir);
    void close();                     // flushes, stops, empties the model
    QString dir() const;
    bool isReadOnly() const;          // the sample, or closed
    const LoadResult &lastResult() const;
    void flush();                     // writes pending changes now; called before quitting

    void setWriteDelay(int ms);       // 500 by default; for tests
    void setReloadDelay(int ms);      // 300 by default; for tests

    // The current problems: of loading, of reloading and of failed writes,
    // sorted by file. Each file has at most one.
    std::vector<LoadProblem> problems() const;

    struct Conflict {
        QString file;   // relative, such as "tasks/<id>.json"
        QString copy;   // relative, the conflict copy
    };
    std::vector<Conflict> conflicts() const;   // sorted by copy
    void keepCurrent(const Conflict &conflict);   // deletes the copy
    void useCopy(const Conflict &conflict);       // writes the copy over the file, deletes the copy, reloads

signals:
    void problemsChanged();
    void conflictsChanged();

private:
    struct Private;
    std::unique_ptr<Private> d;
};
```

**Writing.** `Store` connects to every change signal of the model. Each names one file: `groupChanged(id)` names `groups/<id>.json`, `taskChanged(id)` names `tasks/<id>.json`, `workspaceChanged()` names `workspace.mirantepages`. It schedules `store::toBytes(*fileFor(...))`, or a deletion when `fileFor()` gives nullopt. `modelReset()` writes nothing. A file of a newer schema version, or one left out by loading because it could not be read, is never written over: a change to its entity is refused with a problem. A failed write stays pending, is shown as a problem and is tried again every 5 seconds and at the next flush.

**Reloading.** A file reported changed by the watcher is read, migrated and parsed as in loading, then given to the model's setter. While the change is applied, `Store` ignores the model's signals, so a reload is never written back. A file that parses to an entity equal to the model's changes nothing. A file whose parent is not in the model, such as a task that arrives before its project, waits and is tried again after each later reload. A removed file removes its entity from the model, with its children in the model only. A problem in a reloaded file is shown and the model keeps the entity as it was.

**Conflicts.** `conflictCopies` of `LoadResult` stays. `conflicts()` pairs each copy with its file, from the watcher's `conflictCopiesChanged`, and `conflictsChanged` follows it. `useCopy()` parses the copy first; a copy that cannot be used stays, with a problem.

### Device settings

`DeviceSettings` keeps the destination picker's recent destinations, per workspace, as the sidebar state is:

```cpp
    // Tab group ids, most recent first, at most eight.
    QStringList recentDestinations(const QString &workspaceDir) const;
    void addRecentDestination(const QString &workspaceDir, const QString &tabGroupId);  // moves it first
```

### Item kinds

`ItemKind` gains the members the item dialog needs. The other members of [item kinds](../item-kinds.md#the-kind-interface) come in M3.

```cpp
    virtual bool acceptsUrl(const QUrl &url) const = 0;            // web: http and https
    virtual QJsonObject configFromUrl(const QUrl &url) const = 0;   // web: {"url": ...}; markdown: {}
    virtual QJsonObject newConfig() const = 0;                      // web: {}; markdown: {}
    virtual QString defaultTitle(const QJsonObject &config) const = 0;  // web: the host; markdown: "Notes"
```

## Part 2: commands and dialogs

### EntityActions

`src/ui/EntityActions.{h,cpp}`, adapted from Mirante's. Every command that creates, edits, moves or deletes an entity, shared by the sidebar menus, the `+` button, the menu bar, drops, the Inbox and the trash. Each runs its dialog, then applies the result through the model's setters, using `edits`. The confirmations, dialogs and keyboard modifiers can be replaced, so tests run without a person.

```cpp
class EntityActions : public QObject {
    Q_OBJECT
public:
    EntityActions(Model &model, DeviceSettings &settings, const KindRegistry &kinds, QWidget *dialogParent);
    ~EntityActions() override;

    void setWorkspaceDir(const QString &dir);   // for the recent destinations
    void setExec(std::function<bool(QDialog &dialog)> exec);              // default: exec()
    void setConfirm(std::function<bool(const QString &question)> confirm);  // default: a message box
    void setModifiers(std::function<Qt::KeyboardModifiers()> modifiers);  // default: queryKeyboardModifiers()

    // Creating. Each returns the new id, or empty if cancelled. The new entity
    // comes last among its siblings.
    QString newGroup();
    QString newProject(const QString &groupId);
    QString newTask(const QString &projectId);
    QString newTabGroup(const QString &taskId);
    QString newItem(const QString &tabGroupId, const QString &kindId);   // "web" or "markdown"

    // Editing through the entity's dialog: rename, recolour, and for a project
    // or task, its parent.
    void editGroup(const QString &id);
    void editProject(const QString &id);
    void editTask(const QString &id);
    void editTabGroup(const QString &id);
    void editItem(const QString &id);
    void setState(const QString &taskId, TaskState state);

    // Moving. beforeId names the sibling the entity goes before; empty is the
    // end. A parent of the wrong kind, or a move into the entity itself, does
    // nothing. A project or task moved to another parent keeps its state.
    void moveGroup(const QString &id, const QString &beforeId);
    void moveProject(const QString &id, const QString &groupId, const QString &beforeId);
    void moveTask(const QString &id, const QString &projectId, const QString &beforeId);
    void moveTabGroup(const QString &id, const QString &taskId, const QString &beforeId);
    void moveItem(const QString &id, const QString &tabGroupId, const QString &beforeId);
    void moveTabGroupTo(const QString &id);   // "Move to Task…": the picker, in task mode
    void moveItemTo(const QString &id);       // "Move to…": the picker

    // The trash. Trashing sets trashedAt without asking; restoring clears it.
    // Restoring a task whose project is in the trash restores the project too.
    void trashProject(const QString &id);
    void trashTask(const QString &id);
    void restoreProject(const QString &id);
    void restoreTask(const QString &id);
    void emptyTrash();   // one confirmation naming the counts; nothing when empty
    int trashedProjectCount() const;
    int trashedTaskCount() const;   // counts the tasks of trashed projects too

    // Deleting for good, after a confirmation naming what goes with it.
    void removeGroup(const QString &id);
    void removeProject(const QString &id);
    void removeTask(const QString &id);
    // Asks first unless Shift is held, then offers Undo.
    void removeTabGroup(const QString &id);
    void removeItem(const QString &id);

    // The Inbox. Filing adds the entries' items to the tab group, in the
    // order of the list, before beforeId, then deletes the entries, and
    // records the tab group as a recent destination.
    void fileEntries(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId = {});
    void fileEntriesTo(const QStringList &entryIds);        // "Move to…": the picker
    QString newTabGroupFromEntries(const QStringList &entryIds);   // picker in task mode, then the name
    void removeEntries(const QStringList &entryIds);        // no question; offers Undo

    // Undoes the last removal still offered: puts the tab group, the item or
    // the Inbox entries back where they were, if their task or tab group is
    // still there. Each new removal replaces the one offered.
    void undo();

    // The commands of a sidebar row, a TrashView row and the + button.
    void fillMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id);
    void fillTrashMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id);
    void fillAddMenu(QMenu *menu, SidebarModel::Kind selectedKind, const QString &selectedId);
    // What Delete on a sidebar row does: trash a project or task (Shift
    // deletes for good), remove the others.
    void removeRow(SidebarModel::Kind kind, const QString &id);

signals:
    void undoOffered(const QString &text);   // "Removed 'title'." The window shows the Undo bar.
    void created(SidebarModel::Kind kind, const QString &id);   // the sidebar reveals it
};
```

#### Menus

| Row | Commands |
|---|---|
| Inbox | Open |
| Group | New Project…, Edit Group…, Delete Group… |
| Project | New Task…, Edit Project…, Move to Group ▸ (the other groups), Delete Project… |
| Task | New Tab Group…, Edit Task…, State ▸ (Active, Done, Archived, checkable), Delete Task… |
| Tab group | Open, New Web Page…, New Markdown Note, Edit Tab Group…, Move to Task…, Remove Tab Group… |
| Item | Open, Edit Item…, Move to…, Remove Item… |

Commands whose text ends in "…" open a dialog or ask first. "New Markdown Note" adds a note titled "Notes" without a dialog. "Open in Browser" and "Copy all addresses" wait for M3. In the read-only sample, the commands work on the model only, as in Mirante, and the window says so in its title bar.

### Dialogs

Each dialog takes the entity, returns the edited copy from `value()`, and keeps every field it does not show. OK is refused while the name is empty. Forms fill the dialog, as [ui](../ui.md#look) says. Each has setters for tests, as Mirante's do.

| Dialog | Fields | Source |
|---|---|---|
| `GroupDialog(Group)` | Name; colour with `ColourChooser` | Mirante's, without the profile, which comes in M3 |
| `ProjectDialog(Project, const Model&)` | Name; group | Mirante's, without priority |
| `TaskDialog(Task, const Model&)` | Title; project, under its group, trashed ones left out; state | Mirante's, without priority |
| `TabGroupDialog(TabGroup, const Model&)` | Name; colour with `TabGroupColourChooser` | new |
| `ItemDialog(Item, const KindRegistry&)` | Title; for a kind that `acceptsUrl`, the address, which must be an accepted URL. A new item with an empty title takes `defaultTitle()`. | new |

`ColourChooser` is copied from Mirante with `allowNone`. `TabGroupColourChooser` shows the nine Chrome colours as `ColourDot` swatches, checkable, one always chosen; an unknown colour name shows no swatch chosen and is kept unless the user chooses one.

### DestinationPicker

`src/ui/DestinationPicker.{h,cpp}`. The dialog that "Move to…" opens. See [ui](../ui.md#destination-picker).

```cpp
class DestinationPicker : public QDialog {
    Q_OBJECT
public:
    enum class Mode { TabGroup, Task };
    DestinationPicker(const Model &model, Mode mode, const QStringList &recentTabGroupIds,
                      QWidget *parent = nullptr);
    ~DestinationPicker() override;
    QString chosenId() const;        // a tab group, or a task in Task mode or for a new tab group
    bool wantsNewTabGroup() const;   // "New tab group in this task…" was chosen
    void setExcluded(const QString &id);   // the tab group or task being moved
    // For tests.
    void setFilter(const QString &text);
    void choose(const QString &id);
    QStringList shownIds() const;    // in order: recent first, then the tree
};
```

- A search field at the top, focused. Typing filters rows whose name, or a parent's name, contains each word of the text, ignoring case. Parents of a match stay shown.
- In TabGroup mode, recent destinations come first in a "Recent" section, as "Task › Tab group", skipping ids no longer in the model or not in an active task. The tree lists groups, projects, active tasks not in the trash, and their tab groups. Choosing a task row offers "New tab group in this task…" as its last child.
- In Task mode there are no recent destinations and no tab groups.
- `Enter` or a double click chooses the current row when it is a destination. OK is enabled only then.

## Part 3: widgets

### Sidebar

`SidebarModel`:

- A **Trash** row after the Inbox, with the number of trashed projects and tasks as `CountRole`, shown only when that number is above zero. Its id is `kTrashId` (`"trash"`). `Kind` gains `Trash`.
- **Dragging.** Groups, projects, tasks, tab groups and items can be dragged, one row at a time. `mimeData()` writes the row's kind and id with `DragData`. Inbox entries arrive with their own MIME type from the `InboxView`.
- **Dropping.** `canDropMimeData()` and `dropMimeData()` accept:

  | Dragged | Dropped on | Or between |
  |---|---|---|
  | group | none | groups |
  | project | a group: at the end | projects of any group |
  | task | a project: at the end | tasks of any project |
  | tab group | a task: at the end | tab groups of any task |
  | item | a tab group: at the end | items of any tab group |
  | Inbox entries | a tab group: at the end | items of any tab group |

  A drop on the middle of a row of the dragged kind goes before that row, as in Mirante, for every kind including groups; Inbox entries dropped on an item go before it. A drop that would leave the row in place, just above or below itself, is refused.

  A drop is refused on the dragged row itself and on its own children. `dropMimeData()` emits one of the signals below and returns false, so the view removes nothing. The model's change then rebuilds the tree. A drop between rows names the row after the drop point as `beforeId`, not an index, because hidden done tasks and trashed entries are siblings too.

```cpp
signals:
    void moveRequested(SidebarModel::Kind kind, const QString &id, const QString &parentId,
                       const QString &beforeId);
    void fileRequested(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId);
```

`Sidebar`:

```cpp
    using MenuFiller = std::function<void(QMenu *menu, SidebarModel::Kind kind, const QString &id)>;
    void setMenuFiller(MenuFiller filler);      // context menu of a row
    void setAddMenuFiller(MenuFiller filler);   // the + button, with the selected row
    SidebarModel::Kind currentKind() const;
    QString currentId() const;
signals:
    void trashOpenRequested();
    void removeRequested(SidebarModel::Kind kind, const QString &id);   // Delete, Backspace on macOS
    void editRequested(SidebarModel::Kind kind, const QString &id);     // F2
```

The tree's drag mode is `DragDrop`, with the drop indicator shown. Expansion and selection survive the rebuild after a change, as they do after a reset in M1.

`DragData` (`src/ui/DragData.{h,cpp}`): `application/x-mirantepages-row` holds a kind and an id; `application/x-mirantepages-inbox` holds entry ids. Each has a `make…()` and a `read…()` function.

### InboxView

The M1 list becomes editable:

- Several entries can be selected. Columns: title, address, arrived (as a local date and time), and "From", the suggested name.
- A small toolbar and a context menu: **Move to…** (`M`), **New Tab Group from Selection…**, **Delete** (`Delete`, `Backspace` on macOS).
- Dragging selected entries writes their ids with `DragData`, for the sidebar.
- The list keeps the selection when entries change, for the entries still present.

```cpp
    QStringList selectedIds() const;
    void setSelectedIds(const QStringList &ids);   // for tests
signals:
    void moveRequested(const QStringList &entryIds);
    void newTabGroupRequested(const QStringList &entryIds);
    void removeRequested(const QStringList &entryIds);
```

### TrashView

`src/ui/TrashView.{h,cpp}`. The trash, opened as a top tab like the Inbox. See decision 0025.

- One row per trashed project, with its tasks as children, then one row per trashed task whose project is not trashed. Columns: name, where ("Group › Project" or "Group"), trashed at.
- Buttons below: **Restore**, **Delete Permanently…** for the selected row, and **Empty Trash…**, disabled when the trash is empty. The context menu comes from `EntityActions::fillTrashMenu`.
- Nothing opens from it.

```cpp
class TrashView : public QWidget {
    Q_OBJECT
public:
    TrashView(const Model &model, EntityActions &actions, QWidget *parent = nullptr);
    ~TrashView() override;
    QStringList shownIds() const;   // for tests, in order
};
```

### ConflictBar

`src/ui/ConflictBar.{h,cpp}`, copied from Mirante with its interface. A line per conflict, such as "Two versions of task Fix login", with **Keep current**, **Use other** and **Compare**. Compare shows both files as formatted JSON, with the differing lines marked. It hides itself when there are no conflicts. It uses the warning bar's colours.

### UndoBar

`src/ui/UndoBar.{h,cpp}`. Dark text on amber, with no frame, as [ui](../ui.md#look) says: the text, an **Undo** button and a close button. `showMessage(text)` shows it for ten seconds, restarting the time. Undo emits `undoRequested()` and hides the bar. `setTimeout(int ms)` is for tests.

### TabGroupView

- A tab group moved to another task keeps its view and its current tab. The view already finds its task through the model; it must update its tint when the new task is in another group.
- An item moved out of the tab group loses its tab; an item moved in gains one. A removed current item makes the next tab current, else the previous one.

### MainWindow

- Owns the `EntityActions`, the `ConflictBar`, the `UndoBar` and, while open, the `TrashView` top tab. The Inbox and Trash top tabs have fixed ids, `kInboxId` and `kTrashId`.
- Fills the sidebar's menus from `EntityActions`, and connects `moveRequested`, `fileRequested`, `removeRequested`, `editRequested`, and the Inbox view's signals.
- The warning bar shows the store's problems as it does in M1, and follows `problemsChanged`.
- `closeEvent()` and opening another workspace call `Store::flush()` first.
- A **File > New Group…** command. The title bar says "(read-only)" after the workspace name for the sample.
- After a create, the sidebar reveals and selects the new row.

### main.cpp

`--settings <file>` makes `DeviceSettings` from that INI file. With it, two instances on one computer keep separate settings and can open the same folder.

## Tests

New test files, one executable each:

| Test | Checks |
|---|---|
| `core/tst_edits` | new entities, `nextOrder`, the three `move…` functions with hidden siblings and clamping, inserting and removing tab groups and items, `suggestedName` |
| `core/tst_model` (more) | `projects()`, `tasks()`, `moveTabGroup` and `moveItem` within and across tasks with the signal order, `removeTabGroup`, `removeItem`, duplicate ids during a reload |
| `core/tst_entities` (more) | unusable profile entries written back unchanged |
| `core/tst_file_writer` | delay, a later schedule replacing an earlier one and moving to the end, deletion, folders made, own writes, a failed write retried |
| `core/tst_folder_watcher` | changes reported once after the quiet time, own writes and ignored files not reported, removals, conflict copies, a subfolder made later |
| `core/tst_store_write` | each model change writes its file after the delay; flush; the sample writes nothing; a newer file is never written over; moving a tab group writes the new task file before the old one; filing writes the task before deleting the entry; removing a group deletes its projects' and tasks' files |
| `core/tst_store_reload` | external add, change and removal reach the model without a write back; a task before its project waits; a bad file is a problem and the model keeps the entity; conflict copies with keep and use |
| `core/tst_two_stores` | two `Model` and `Store` pairs on one temporary folder see each other's creates, edits, moves and removals |
| `core/tst_device_settings` (more) | recent destinations: order, limit, per workspace |
| `kinds/tst_kind_registry` (more) | `acceptsUrl`, `configFromUrl`, `newConfig`, `defaultTitle` of both kinds |
| `ui/tst_entity_actions` | every command with dialogs filled by `setExec`: create, edit, state, move with `beforeId`, trash and restore, empty trash, remove with and without Shift, Undo, filing, a new tab group from entries with its suggested name, the read-only sample |
| `ui/tst_dialogs` | each dialog's `value()` keeps unknown fields; OK refused while the name is empty; the item dialog refuses a bad address |
| `ui/tst_destination_picker` | recent first, filtering, active tasks only, task mode, the excluded entry, "New tab group in this task…" |
| `ui/tst_sidebar_model` (more) | the Trash row; `canDropMimeData` for each row of the table and the refusals; `dropMimeData` signals with `beforeId` |
| `ui/tst_inbox_view` | columns, selection kept across changes, the three signals, drag data |
| `ui/tst_trash_view` | rows and their order, buttons enabled |
| `ui/tst_conflict_bar` | a line per conflict, keep and use through a fake store folder |
| `ui/tst_undo_bar` | shows, times out, Undo signals |
| `ui/tst_tab_group_view` (more) | a moved tab group keeps its view; items moved in and out |
| `ui/tst_main_window` (more) | a create reveals the row; a drop moves; filing from the Inbox; the Trash tab; flush on close |

## Tasks for parallel work

As in M1 and Mirante's [decision 0017](https://github.com/rrgmc/mirante-core/blob/master/docs/decisions/0017-parallel-tasks-with-fixed-interfaces.md), with M1's [rules](m1-app-skeleton.md#rules), [roles](m1-app-skeleton.md#roles) and [brief](m1-app-skeleton.md#brief-for-an-agent), with "m1" read as "m2".

| Task | Branch | Work | Owns | Needs | Effort |
|---|---|---|---|---|---|
| T0 | `m2-editing-and-sync` | Every header of this plan, with stubs that compile. The document changes above. | everything it creates; afterwards the headers belong to the coordinator | none | coordinator |
| T1 | `m2-store` | Profile entries kept, `FileWriter`, `FolderWatcher`, `Store` writing, reloading and conflicts, and their tests. | `src/core/{Entities,FileWriter,FolderWatcher,Store}.cpp`, `tests/core/tst_{entities,file_writer,folder_watcher,store_write,store_reload,two_stores}.cpp`, `tests/data/` | T0 | high |
| T2 | `m2-model` | `Model` additions, `Edits`, `DeviceSettings`, the kinds' new members, and their tests. | `src/core/{Model,Edits,DeviceSettings}.cpp`, `src/kinds/**/*.cpp`, `tests/core/tst_{model,edits,device_settings}.cpp`, `tests/kinds/` | T0 | high |
| T3 | `m2-dialogs` | The dialogs, both colour choosers, `DestinationPicker`, and their tests. | `src/ui/{ColourChooser,TabGroupColourChooser,GroupDialog,ProjectDialog,TaskDialog,TabGroupDialog,ItemDialog,DestinationPicker}.cpp`, `tests/ui/tst_{dialogs,destination_picker}.cpp` | T0 | medium |
| T4 | `m2-bars` | `ConflictBar`, `UndoBar`, `DragData`, `InboxView`, `TrashView`, and their tests. | `src/ui/{ConflictBar,UndoBar,DragData,InboxView,TrashView}.cpp`, `tests/ui/tst_{conflict_bar,undo_bar,inbox_view,trash_view}.cpp` | T0 | high: the conflict copies |
| T5 | `m2-actions` | `EntityActions` and its tests. | `src/ui/EntityActions.cpp`, `tests/ui/tst_entity_actions.cpp` | T2, T3 | high |
| T6 | `m2-sidebar` | `SidebarModel` and `Sidebar` changes, and their tests. | `src/ui/Sidebar*.cpp`, `tests/ui/tst_sidebar*.cpp` | T2, T4 | high |
| T7 | `m2-window` | `TabGroupView`, `MainWindow`, `main.cpp`, and their tests. | `src/ui/{TabGroupView,MainWindow}.cpp`, `src/main.cpp`, `tests/ui/tst_{tab_group_view,main_window}.cpp` | T1, T5, T6 | high |
| T8 | none | The coordinator: build and test both presets, the review, the roadmap, the checks list. | any | all | coordinator |

**Waves.** Wave 1: T1, T2, T3 and T4 at once. Wave 2: T5 and T6, when T2, T3 and T4 are merged. Wave 3: T7, when T1, T5 and T6 are merged. Then T8. Agents compile one at a time, through the machine's build lock, with `-j 6`.

## Checking

- **Automatic:** the tests above, in the `dev` and `release` presets on macOS, and in the `ci` preset on macOS, Windows and Linux once the user pushes.
- **Review:** a review agent at high effort reads the milestone's diff and this plan, and lists problems. The coordinator fixes or answers each one.
- **By hand:** [m2-checks.md](m2-checks.md), on macOS, including two instances on one folder.

## Changes during implementation

These were decided while M2 was built, most of them after the review.

- **Writing order holds through failures.** A write that fails stops the flush. It and every write after it stay pending, in order, and are tried again every 5 seconds. A failed write whose file changes again keeps its place in front. So the old task file of a move, or the deletion of a filed Inbox entry, never lands before the file it depends on.
- **Changes made elsewhere win.** When the watcher reports a file changed or removed elsewhere, `Store` drops a pending local write of it and forgets what it last wrote there (`FileWriter::discard()`). The local change is lost if it was still waiting; the file and the model then agree.
- **Unreadable files are protected at reload too.** A file that becomes unreadable or unusable at a reload is never written over, as one found at load is not, until a good version is read or the file is removed.
- **Commands that change two files check both first.** `Store::canChange()` says whether a file's changes are written. Moving a tab group or item to another task, filing Inbox entries and making a tab group from them do nothing, and say why, when either file is refused.
- **Unsaved changes.** `Store::hasUnsavedChanges()` reports writes that keep failing. Quitting, and opening another workspace, ask first.
- **Moves made elsewhere keep open views.** A reload applies task files that gain a tab group or item before those that drop it. An open tab group that disappears from every task closes one event-loop turn later, and only if it is still gone.
- **Drops on a row.** A row dropped on the middle of a row of its own kind goes before that row, as in Mirante.
- **Edit dialogs** apply only the fields the user changed onto the entity as it is when the dialog closes, so a reload while a dialog is open is kept. "Move to…" checks the chosen destination again after the picker closes.
- **Smaller choices.** The move functions of `edits` return the moved entity always. Deleting a task names its tab groups. A new group keeps no stored colour, so it shows its palette colour. Filing into a new tab group suggests the entries' Chrome tab group name. The item dialog shows an address field for a kind that accepts a sample `https` address. The Compare view marks the differing lines without JSON colouring. The warning bar says files "could not be read or saved".
- **Tests never open the source tree's sample**, since a workspace opened by `Store` is now written to. The window test opens a fresh copy before each test.
- **Two line icons** were drawn: `trash` and `add`.

## Out of scope

- The tab strip's `+`, paste, drop, close, reorder and "Move to…" of tabs, and dropping a tab on a sidebar tab group: M3, with the tab strip.
- Previewing an Inbox entry, profiles in dialogs, "Open in Browser" and "Copy all addresses": M3.
- Renaming the workspace and making a new workspace.
- Adding to the Inbox from the app: the extension adds entries in M4.
