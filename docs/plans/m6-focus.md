# M6 Focus: code plan

Focus tab groups hold references to items from any tab group, keep their pages loaded, and close their tabs without a question. See [decision 0055](../decisions/0055-focus-tab-groups-of-item-references.md), [focus](../ui.md#focus) and [the data model](../data-model.md#focus-tab-group). The checks by hand are in [m6-checks.md](m6-checks.md).

## Terms used in this plan

- **Home.** The tab group that holds an item, or the Inbox for an Inbox entry's item.
- **Visible reference.** An id in a focus tab group that shows a tab: its item exists, its task is not in the trash, and no focus tab group earlier in order holds the same id.
- **Owner of a page.** The one tab group view that holds an item's page: the focus tab group of its visible reference, else its home.

## Order of work

1. **Core** (one agent, then merged): entities, model, edits, store and their tests. Everything else reads it.
2. The coordinator then commits the new declarations of `EntityActions.h`, `TabArea.h`, `TabGroupView.h`, `ItemContexts.h`, `SidebarModel.h` and the new `PageOwners.h`, with empty bodies that build.
3. **In parallel**, each in its own worktree, on separate files:
   - **A. Actions and dialogs:** `EntityActions.cpp`, `FocusGroupDialog`, their tests.
   - **B. Sidebar:** `SidebarModel.cpp`, `SidebarDelegate.cpp`, `Sidebar.cpp`, `DragData.cpp`, their tests.
   - **C. Views:** `TabGroupView.cpp`, `TabArea.cpp`, `ItemContexts.cpp`, `PageOwners.cpp`, `FocusPlaceholder`, `Breadcrumb.cpp`, `TabStrip.cpp`, their tests.
4. The coordinator wires `MainWindow.cpp` and `Switcher.cpp`, and merges the branches.

## Core

### `Entities.h` and `.cpp`

```cpp
struct FocusGroup {
    QString id;
    QString name;
    QString colour = QStringLiteral("grey");   // as TabGroup::colour
    int order = 0;
    QStringList items;                         // item ids, tab order; repeats dropped when read
    QJsonObject extra;
    static std::optional<FocusGroup> fromJson(const QJsonObject &json, QString *error = nullptr);
    QJsonObject toJson() const;
};
```

`fromJson` needs an id. Entries of `items` that are not strings stay in `extra` under `items`, which then holds the whole stored array, so the array is written back unchanged until the app changes it. `operator==` and `!=` compare JSON, as the others do.

### `Model.h` and `.cpp`

- `ModelData::focusGroups`.
- `const FocusGroup *focusGroup(const QString &id) const;` and `std::vector<const FocusGroup *> focusGroups() const;`, sorted by `order`, then id.
- `const Item *anyItem(const QString &id) const;`: the item of a task, else of an Inbox entry. `item()` keeps its meaning, since its callers expect a tab group.
- `const FocusGroup *focusGroupOfItem(const QString &itemId) const;`: the focus tab group of the item's visible reference, or nullptr.
- `std::vector<const Item *> focusItems(const QString &focusGroupId) const;`: the items of its visible references, in tab order.
- `void setFocusGroup(const FocusGroup &)`, `void removeFocusGroup(const QString &id)`.
- Signals `focusGroupAdded`, `focusGroupChanged`, `focusGroupRemoved`, with the id. A change to a task or an Inbox entry can change what a focus tab group shows, so the views listen to `taskChanged`, `taskRemoved` and the Inbox signals too; the model does not emit focus signals for them.
- A hash from item id to the ids of the focus tab groups that name it, rebuilt on `reset()` and on each focus change. `focusGroupOfItem()` walks it in order.

### `Edits.h` and `.cpp`

- `FocusGroup newFocusGroup(const QString &name, const QString &colour = "grey");`
- `FocusGroup insertFocusItems(FocusGroup group, const QStringList &itemIds, const QString &beforeId);`: inserts before `beforeId`, or at the end when it is empty or absent. Ids already there move to the new place, in the given order.
- `FocusGroup removeFocusItems(FocusGroup group, const QStringList &itemIds);`
- `std::vector<FocusGroup> moveFocusGroup(std::vector<FocusGroup> all, const QString &id, int index);`, as `moveGroup()`.

### `Store.cpp`

- A folder `focus`, `FileKind::FocusGroup`, `store::focusPath(id)`. It is read with the others by `load()`, written by `fileFor()` and reloaded by the watcher, like the Inbox. Its write order comes after tasks, so a removed item's task file is written first.
- `schemaVersion` 1 for these files. `Migrations` has nothing to do.
- `newerFiles()` and `conflictCopies()` include the folder.

### Tests

| Executable | Checks |
|---|---|
| `core/tst_entities` | a focus tab group's JSON both ways; unknown fields kept; no id refused; repeated ids dropped; an `items` array with a number in it written back unchanged |
| `core/tst_model` | `focusGroups()` order; `anyItem()` finds task and Inbox items; visible references: missing item, trashed task, trashed project, an id in two focus tab groups (the first in order wins, and wins again after a reorder); signals |
| `core/tst_edits` | `insertFocusItems()` at the end, before an id, with ids already there; `removeFocusItems()`; `moveFocusGroup()` |
| `core/tst_store_load`, `tst_store_write`, `tst_store_reload` | the `focus` folder loaded, written with `schemaVersion`, reloaded after an external change, its conflict copies listed |

## Shared declarations (committed by the coordinator)

### `EntityActions.h`

```cpp
QString newFocusGroup();                                      // asks for a name and colour; the new id, or empty
void editFocusGroup(const QString &id);
void deleteFocusGroup(const QString &id);                     // asks unless Shift is held; offers Undo
void moveFocusGroup(const QString &id, int index);
// Adds the items before beforeId, or at the end. An item in another focus
// tab group leaves it. Temporary tab ids are ignored.
void addToFocus(const QString &focusGroupId, const QStringList &itemIds, const QString &beforeId = {});
void removeFromFocus(const QString &focusGroupId, const QStringList &itemIds);   // no question, no Undo
// + in a focus tab group: a web page item, without address, in a new Inbox
// entry, added before beforeId. The new item's id.
QString addNewToFocus(const QString &focusGroupId, const QString &kindId, const QString &beforeId = {});
// Adds "Add to Focus ▸" with its focus tab groups and "New Focus Tab Group…".
void addFocusMenu(QMenu *menu, const QStringList &itemIds);
```

### `ItemContexts.h`

`void setViewHost(ItemView *view, TabHost &host);`: the view's context reports to `host` from now on. Nothing happens for a view made otherwise.

### New: `src/ui/PageOwners.h` and `.cpp`

Hands an item's page from one tab group view to another, so it moves without a reload.

```cpp
class PageHolder {   // TabGroupView::Private implements it
public:
    virtual ~PageHolder() = default;
    // Takes the item's view out of the stack and the pool, for taker, and
    // shows a placeholder in its tab. The view is not deleted. nullptr if
    // none, or if the holder keeps it (see Page owners below).
    virtual ItemView *releaseView(const QString &itemId, const PageHolder *taker) = 0;
};

class PageOwners {
public:
    void hold(const QString &itemId, PageHolder *holder);     // the holder has made or taken the view
    void drop(const QString &itemId, PageHolder *holder);     // only if it is the holder
    void dropAll(PageHolder *holder);                         // a view closing
    // The item's view from another holder, released, or nullptr.
    ItemView *take(const QString &itemId, PageHolder *by);
};
```

`PageServices` gets `PageOwners *owners`, null in tests that do not need it. `TabArea` owns it.

### `TabGroupView.h`

- `enum class Source { TabGroup, Focus };` and a constructor `TabGroupView(PageServices &, const QString &id, Source source = Source::TabGroup, QWidget *parent = nullptr)`. `tabGroupId()` returns the id in both cases; `source()` tells which.
- `void startLoading();`: starts staged loading without being shown. Focus views call it when made.
- Signal `showInFocusRequested(const QString &focusGroupId, const QString &itemId)`.

### `TabArea.h`

- `TabGroupView *openFocusGroup(const QString &id, const QString &itemId = {});`
- `void openAllFocusGroups();`: makes a hidden view for each focus tab group and starts its loading. Called after a workspace opens, then on `focusGroupAdded`.

### `SidebarModel.h`

- `Kind` gains `Focus` (the heading, id `kFocusId = "focus"`), `FocusGroup` and `FocusItem`.
- `FocusGroupIdRole` for `FocusItem` rows. Their `IdRole` is the item id, so `indexOf(id)` keeps finding the home row; `indexOfFocusItem(focusGroupId, itemId)` finds the other.
- Signal `addToFocusRequested(const QStringList &itemIds, const QString &focusGroupId, const QString &beforeId)`.

## A. Actions and dialogs

- **`FocusGroupDialog`** (new): name and `TabGroupColourChooser`, as `TabGroupDialog` without the profile and task rows. Not shared with `TabGroupDialog`, which has fields that do not apply.
- **`addToFocus`**: for each other focus tab group that holds some of the ids, `removeFocusItems()`, then `insertFocusItems()` in the target. Checks `store.canChange()` for every file first, as moves do.
- **`removeItems`** (sidebar Remove Item…) and **`removeEntries`** (Inbox): the `Removal` also keeps the focus tab groups that named the ids, as they were. The ids are removed from them in the same command. `undo()` puts those focus tab groups back as kept, after the items.
- **Removing a tab group** drops its items' ids the same way.
- **Permanent deletion** of tasks and projects, and Empty Trash, drop their items' ids. No Undo, as for the deletion.
- **`deleteFocusGroup`**: `Removal::What::FocusGroups`; Undo writes the file back.
- **Keep and Add Link** in a focus tab group: `TabGroupView` calls the existing `addPage()` with the opener's home tab group and the opener item as `beforeId`'s neighbour, then `addToFocus()` with the new id after the opener's tab.
- **Menus:** `addFocusMenu()` in the sidebar's item menu and selection menu. The menus of `Focus`, `FocusGroup` and `FocusItem` rows as [ui.md](../ui.md#sidebar) lists them. The sidebar's `+` menu gets New Focus Tab Group….

| Test | Checks |
|---|---|
| `ui/tst_entity_actions` | add to focus at the end and before an id; moving from another focus tab group; removing from focus; removing an item drops its id and Undo restores both files; same for an Inbox entry and a tab group; Empty Trash drops ids; delete focus tab group and Undo; `addNewToFocus` makes an Inbox entry and a reference; refused writes change nothing |
| `ui/tst_dialogs` | `FocusGroupDialog`: name required; colour chosen; OK and Cancel |

## B. Sidebar

- **`SidebarModel`**: the `Focus` heading row after the Inbox and the Trash, always shown, with its focus tab groups as children, and their visible references as `FocusItem` rows. Rebuilt on the focus signals, and on the task and Inbox signals when a focus tab group names one of their items.
- **Drops:**

  | Dragged | Onto | Result |
  |---|---|---|
  | `FocusGroup` rows | between `FocusGroup` rows | `moveRequested(Kind::FocusGroup, …)` |
  | `Item` rows | a `FocusGroup` row, or between its `FocusItem` rows | `addToFocusRequested` |
  | `FocusItem` rows | the same or another focus tab group | `addToFocusRequested`, which reorders or moves |
  | tabs from a tab strip | as `Item` rows | as `Item` rows |
  | anything else | focus rows | refused |

  `FocusItem` rows dropped on a tab group are refused: they move nothing in the hierarchy.
- **`DragData`** gets `FocusItem` with the focus tab group's id.
- **`SidebarDelegate`**: the heading as a bold, muted label "Focus" with no pill; `FocusGroup` rows as tab group rows, with their dot, their count and the rail when expanded; `FocusItem` rows as item rows.
- **`Sidebar`**: opening a `FocusGroup` row emits a new `focusGroupOpenRequested(id, itemId)`; a `FocusItem` row opens its focus tab group at that tab. The open row tint covers the `FocusItem` row, not the home row, while a focus tab group shows. Selection rules of decision 0040 apply: `Focus`, `FocusGroup` and `FocusItem` are each their own kind.

| Test | Checks |
|---|---|
| `ui/tst_sidebar_model` | the heading and its rows; hidden references; every row of the drop table, accepted or refused, with the signals and their `beforeId` |
| `ui/tst_sidebar` | the menus of each new row; selection of several `FocusItem` rows; the open row tint |

## C. Views

### `TabGroupView`

- **Source.** In `Focus`, `syncOnce()` reads `model.focusItems(id)` and the focus tab group's name and colour; there is no trash rule. A focus tab group that is gone closes, after the same queued check.
- **Tint.** The header uses the focus tab group's colour, mixed as the group colour is.
- **Placeholders.** In `TabGroup`, an item whose `focusGroupOfItem()` is not null gets a `FocusPlaceholder` (new widget: "Open in Focus › Name", Show in Focus) instead of its view. The tab keeps its title and icon. Show in Focus emits `showInFocusRequested`. The view listens to the focus signals and syncs on them.
- **Page owners.** When a tab needs its view, it first asks `owners->take(itemId, this)`; with a view, it calls `setViewHost()`, puts it in its stack and keeps it. Otherwise it makes one as now. Then `owners->hold()`. `releaseView()` takes the view out, shows the placeholder (or, in a focus tab group, removes the tab, which sync does anyway), and `drop()`s it. A tab group gives its page up only to the focus tab group that shows the item, or, once its tab group no longer holds the item, to the item's new home; so two tab groups that hold the same id each keep their own page, and only an item in focus shows the placeholder. On sync, a tab that loses its page to another owner calls nothing: the new owner takes it. A view left released and not taken by the end of the event loop turn is deleted, so a page never lingers out of sight.
- **Pool.** Views of a `Focus` view are never added to the pool. A view moved into a focus tab group is removed from the pool; one moved home is added, as a view made there would be.
- **Loading.** `startLoading()` starts the loader without waiting for `showEvent`. The `full()` test does not apply to a focus view, since its pages do not count.
- **Close.** In `Focus`, tabs have close buttons. `Ctrl+W`, a middle click, the button, Close Tab, and Close N Tabs on a selection call `removeFromFocus()`; temporary tabs close as now.
- **`+` and `Ctrl+T`** call `addNewToFocus()`. The `+` menu's New Markdown Note makes a note in the Inbox the same way.
- **Menus.** The tab menu and selection menu of a `TabGroup` view get `addFocusMenu()`. A `Focus` view's tab menu has Show in Sidebar and Close Tab, and keeps Reload, Back to Saved, Reset Zoom, Mobile Version, Copy Address, Open in Browser, Rename…, Move to… (moves the home). It drops Duplicate.
- **Drops on the strip.** In `Focus`, a dropped address or link makes an item in the Inbox and adds it, as `+` does; dragging tabs reorders with `addToFocus()`.

### `TabStrip`

`setClosable(bool)`: shows close buttons on item tabs, and emits `closeRequested(index)` for them as for temporary tabs.

### `TabArea`

- Holds `PageOwners`. Opens focus views with `Source::Focus`. `openAllFocusGroups()` after a workspace opens; new focus tab groups get a view when added, removed ones close.
- Breadcrumb for a focus view: "Focus › Name", with the dot. Its menu: Show in Sidebar, Open in Browser, Copy All Addresses, Edit Focus Tab Group…, Close. Close only hides it and shows the empty state; the view stays.
- `showInFocusRequested` opens the focus tab group at that item.
- What is shown is saved and restored as now; the saved id may name a focus tab group.

### `Breadcrumb`

A `setFocusPath(name, colour)` mode: a muted "Focus", then the name in bold after its dot.

### Memory and freezing

`ViewPool` needs no change. `PageFreezer` freezes the pages of the window, focus pages included.

| Test | Checks |
|---|---|
| `ui/tst_tab_group_view` | focus source: tabs follow the references, hidden references give no tab, reorder, close removes the reference, `+` makes an Inbox entry, tint; tab group source: placeholder for an item in focus, Show in Focus signal, its view back when the reference goes |
| `ui/tst_page_owners` (new) | a loaded page moves from home to focus and back without a reload (same `ItemView` pointer, same `currentUrl()`); either view syncing first; a released view not taken is deleted; a closing view drops its pages |
| `ui/tst_tab_area` | `openAllFocusGroups()` loads focus pages without showing them; the breadcrumb and its menu; Close hides only; restore of a shown focus tab group |
| `ui/tst_tab_loader` | a focus view loads all its pages while the pool is full, and none of them is unloaded |

## Wiring by the coordinator

- **`MainWindow`**: connects the sidebar's new signals to `TabArea` and `EntityActions`; calls `openAllFocusGroups()` after opening a workspace.
- **`Switcher`**: lists focus tab groups by name, with "Focus" as their place; choosing one opens it.
- **Docs:** `architecture.md` lists `PageOwners`, `FocusGroupDialog` and `FocusPlaceholder`. A fragment in `changelog.d/` announces focus tab groups.
