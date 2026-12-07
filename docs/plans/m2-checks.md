# M2 checks by hand

These are the checks for [milestone M2](../roadmap.md#m2-editing-and-sync) that tests cannot make. Run them on macOS, with Qt 6.10.3, on a copy of the sample, never on the sample itself, which is read-only:

```bash
export QT_ROOT_DIR="$HOME/Qt/6.10.3/macos"
task build PRESET=release
cp -R resources/sample /tmp/m2-workspace
task run PRESET=release -- --workspace /tmp/m2-workspace
```

Tick each box, or note what is wrong next to it.

## Editing

- [ ] The `+` button in the sidebar header offers New Group…, New Project…, New Task… and New Tab Group…. The last three are disabled when the selected row has no group, project or task.
- [ ] A new group, project, task and tab group each appears in the sidebar, selected, and its file appears in the workspace folder about half a second later.
- [ ] Edit Group… changes the name and colour. The group's projects and its open tab groups' tab strips take the new colour.
- [ ] Edit Project… moves a project to another group. Edit Task… moves a task to another project and changes its state.
- [ ] Edit Tab Group… changes the name and colour. An open tab group's top tab follows.
- [ ] New Web Page… on a tab group refuses an address that is not `http` or `https`, and takes the host name as the title when the title is left empty. New Markdown Note adds a note named "Notes".
- [ ] State ▸ Done hides the task; the filter button shows it dimmed.
- [ ] `F2` on a row opens its dialog. `Delete` on a row does what its menu's delete command does.

## Moving

- [ ] Dragging reorders groups, projects, tasks, tab groups and items among their siblings, and the order survives a restart.
- [ ] Dragging a project onto another group, a task onto another project, a tab group onto another task and an item onto another tab group moves it there.
- [ ] A drop on the dragged row itself or on its children is refused.
- [ ] Move to Task… on a tab group, and Move to… on an item, open the destination picker. The search field filters, and recent destinations come first.
- [ ] An open tab group that moves to another task stays open, on the same tab.

## Deleting and the trash

- [ ] Delete Project… and Delete Task… move to the trash without asking. The Trash row appears after the Inbox, with the count.
- [ ] The Trash tab lists the trashed project with its tasks, and the trashed task, with where each was. Restore brings each back to its place.
- [ ] Restoring a task whose project is in the trash restores the project too.
- [ ] Shift with Delete Task… asks, then deletes the file. Empty Trash… names the counts, deletes the files, and the Trash row goes.
- [ ] Remove Tab Group… and Remove Item… ask first; with Shift they do not. The Undo bar shows "Removed '…'" for ten seconds, and Undo puts the entry back in its place.
- [ ] Delete Group… names its projects and tasks, and deletes their files.

## Inbox

Add Inbox entries by copying `tests/data` files, or by hand, as `inbox/<uuid>.json` in the workspace folder while the app runs.

- [ ] The new entries appear in the Inbox list and its count, without a restart.
- [ ] Dragging selected entries onto a tab group files them, in order: the items appear in the tab group, and the entry files go.
- [ ] Move to… (`M`) files the selected entries through the picker. The tab group is then a recent destination.
- [ ] New Tab Group from Selection… suggests the entries' Chrome tab group name when they share one.
- [ ] `Delete` removes entries without asking, and Undo brings them back.

## Sync

- [ ] Start a second instance with its own settings on the same folder:

  ```bash
  build/release/mirantepages.app/Contents/MacOS/mirantepages --settings /tmp/m2-second.ini --workspace /tmp/m2-workspace
  ```

  Each change in one window shows in the other within a second: a new task, a rename, a move of a tab group between tasks, a filed Inbox entry, a deletion.
- [ ] Editing a task file in a text editor while the app runs updates the sidebar. A file made invalid shows in the warning bar; fixing it clears the warning.
- [ ] Copy a task file to `tasks/<uuid> (conflicted copy).json` with a changed title. The conflict bar names the task. Compare shows both, with the changed line marked. Use other takes the copy's title and removes the copy; Keep current removes the copy.
- [ ] Quitting right after a change still writes it.
- [ ] With a task file made unwritable (for example, replaced by a folder of the same name), a change to it shows in the warning bar, and quitting asks "Some changes could not be saved. Quit anyway?".
- [ ] The sample workspace writes nothing: its title bar says "(read-only)".
