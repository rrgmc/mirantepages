// Adapted from mirante-core src/ui/EntityActions.h.
#pragma once

#include "bridge/BrowserOpener.h"

#include "core/Entities.h"
#include "plugins/PluginSnapshot.h"
#include "ui/SidebarModel.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <memory>

class QDialog;
class QKeySequence;
class QMenu;
class QWidget;

namespace mirantepages {

class DeviceSettings;
class ItemIcons;
class ItemView;
class KindRegistry;
class GroupFilter;
class Model;
class PluginLibrary;
class Store;
struct NewItemChoice;

// Every command that creates, edits, moves or deletes an entity, shared by
// the sidebar menus, the + button, the menu bar, drops, the Inbox and the
// trash. Each runs its dialog, then applies the result through the model's
// setters, using edits (core/Edits.h). Store writes the files. See
// docs/plans/m2-editing-and-sync.md#entityactions.
//
// Dialogs, confirmations and the keyboard modifiers can be replaced, so
// tests run without a person.
class EntityActions : public QObject {
    Q_OBJECT
public:
    EntityActions(Model &model, DeviceSettings &settings, const KindRegistry &kinds, QWidget *dialogParent);
    ~EntityActions() override;

    void setWorkspaceDir(const QString &dir);   // for the recent destinations
    // Runs a dialog and says whether it was accepted. The default calls
    // exec(); tests fill the dialog in and accept it instead.
    void setExec(std::function<bool(QDialog &dialog)> exec);
    // Asks the user to confirm. The default shows a message box.
    void setConfirm(std::function<bool(const QString &question)> confirm);
    // Reads the keyboard modifiers when a command runs. The default is
    // QGuiApplication::queryKeyboardModifiers().
    void setModifiers(std::function<Qt::KeyboardModifiers()> modifiers);
    // Tells the user why a command did nothing, such as a task whose file
    // cannot be changed. The default shows a message box.
    void setInform(std::function<void(const QString &text)> inform);
    // Makes the open views write the edits they have not saved yet, such as
    // a note's last typing. Called before removing a tab group or items,
    // after the question, so Undo brings them back with those edits. The
    // default does nothing.
    void setSavePending(std::function<void()> savePending);
    // The store, asked through Store::canChange() before a command that
    // changes two files: moving a tab group or an item to another task,
    // filing Inbox entries, and making a tab group from them; and before a
    // command that changes focus tab groups: adding and removing references,
    // deleting one, and removals and deletions whose items focus tab groups
    // name, which then check the removed entities' files too. When a file
    // cannot be changed, the command does nothing and informs the user.
    // Null, the default, allows every command. It must outlive this object.
    void setStore(const Store *store);
    // Opens pages for Open in Browser on a tab group. Null, the default,
    // leaves the tab group's Open in Browser out of the menu. It must outlive
    // this object.
    void setBrowserOpener(BrowserOpener *opener);
    // The icons of items, for the item dialog's Icon row, which then also
    // changes the workspace's host icons. Null, the default, leaves the row
    // out. It must outlive this object.
    void setItemIcons(ItemIcons *icons);
    // What of the app uses keys already, such as "Go to Favorites" or "the
    // global hotkey"; empty when nothing. The item dialog refuses such keys
    // for an item's shortcut. Unset, the default, nothing. See
    // docs/ui.md#item-shortcuts.
    void setAppKeys(std::function<QString(const QKeySequence &keys)> usedBy);
    // Finds the page view of an item in an open tab group, for Reload and
    // Back to Saved in the sidebar; null when it has none. Unset, the
    // default, finds none, and the sidebar menus leave both commands out.
    void setItemViews(std::function<ItemView *(const QString &itemId)> viewOf);
    // The plugins of this computer, for the workspace's plugin list. Null,
    // the default, writes no list. It must outlive this object.
    void setPluginLibrary(PluginLibrary *library);
    // The toolbar's group filter: the destination picker, Add to Focus and
    // the trash show only what it shows, and new Inbox entries and focus tab
    // groups take its group. Without one, everything. See
    // docs/ui.md#group-filter.
    void setGroupFilter(const GroupFilter *filter);

    // Creating. Each returns the new id, or empty if cancelled or the parent
    // is unknown. The new entity comes last among its siblings, and
    // created() is emitted.
    QString newGroup();
    QString newProject(const QString &groupId);
    QString newTask(const QString &projectId);
    QString newTabGroup(const QString &taskId);
    // kindId is "web", through the item dialog, or "markdown", which adds a
    // note titled with the kind's defaultTitle() without a dialog.
    QString newItem(const QString &tabGroupId, const QString &kindId);

    // Editing through the entity's dialog: rename, recolour, and for a
    // project or task, its parent. A task moved to another project, or a
    // project to another group, comes last there.
    void editGroup(const QString &id);
    void editProject(const QString &id);
    void editTask(const QString &id);
    void editTabGroup(const QString &id);
    void editItem(const QString &id);
    void setState(const QString &taskId, TaskState state);
    // What F2 on a sidebar row does: the row's edit command.
    void editRow(SidebarModel::Kind kind, const QString &id);

    // Moving. beforeId names the sibling the entity goes before; empty, or
    // an id that is not a sibling there, is the end. A parent of the wrong
    // kind, or a move into the entity itself, does nothing.
    void moveGroup(const QString &id, const QString &beforeId);
    void moveProject(const QString &id, const QString &groupId, const QString &beforeId);
    void moveTask(const QString &id, const QString &projectId, const QString &beforeId);
    void moveTabGroup(const QString &id, const QString &taskId, const QString &beforeId);
    void moveItem(const QString &id, const QString &tabGroupId, const QString &beforeId);
    // A sidebar drop: calls the move above that fits kind.
    void moveRow(SidebarModel::Kind kind, const QString &id, const QString &parentId, const QString &beforeId);
    void moveTabGroupTo(const QString &id);   // "Move to Task…": the picker in Task mode
    // "Move to Task…" on several tab groups: one picker, then each goes to
    // the end of the task chosen, in the order given.
    void moveTabGroupsTo(const QStringList &ids);
    void moveItemTo(const QString &id);       // "Move to…": the picker; recorded as a recent destination
    // "Move to…" on several tabs: one picker, then each item goes to the end
    // of the tab group chosen, in the order given. An item of an Inbox
    // entry, as a focus tab group's tab may be, is filed there, keeping its
    // id; when all are, this is fileEntriesTo() on their entries.
    void moveItemsTo(const QStringList &ids);

    // The trash. Trashing sets trashedAt without asking; restoring clears it.
    // Restoring a task whose project is in the trash restores the project too.
    void trashProject(const QString &id);
    void trashTask(const QString &id);
    void restoreProject(const QString &id);
    void restoreTask(const QString &id);
    void emptyTrash();   // one confirmation naming the counts; nothing when empty
    // Deletes for good the projects and tasks chosen in the Trash list. One
    // project or one task asks as removeProject() or removeTask() do; more
    // get one confirmation naming the counts, such as "Permanently delete 2
    // projects and 5 tasks?". Tasks of a chosen project go with it. Ids not
    // in the trash are skipped.
    void removeTrashed(const QStringList &projectIds, const QStringList &taskIds);
    int trashedProjectCount() const;
    int trashedTaskCount() const;   // counts the tasks of trashed projects too

    // Deleting for good, after a confirmation naming what goes with it, such
    // as "Delete group Work, its 2 projects and 5 tasks?". The items' ids
    // leave every focus tab group, as with emptyTrash(); trashing keeps them.
    void removeGroup(const QString &id);
    void removeProject(const QString &id);
    void removeTask(const QString &id);
    // Several groups, projects or tasks, as selected in the sidebar: one
    // confirmation naming the counts. One id asks as the commands above do.
    void removeGroups(const QStringList &ids);
    void removeProjects(const QStringList &ids);
    void removeTasks(const QStringList &ids);
    // Asks first unless Shift is held, then offers Undo (decision 0016).
    void removeTabGroup(const QString &id);
    // Several tab groups: one question naming the counts, unless Shift is
    // held, and one Undo for all of them.
    void removeTabGroups(const QStringList &ids);
    void removeItem(const QString &id);
    // Several items, as the selected tabs of a strip: one question naming
    // the count, unless Shift is held, and one Undo for all of them.
    void removeItems(const QStringList &ids);
    // What Delete on a sidebar row does: trash a project or task, or delete
    // it for good with Shift; remove the others as above. A FocusItem row
    // leaves focusGroupId, the row's FocusGroupIdRole; empty is the focus
    // tab group that shows the item.
    void removeRow(SidebarModel::Kind kind, const QString &id, const QString &focusGroupId = {});
    // What Delete does on several selected rows of one kind: as above, with
    // one question for all of them. See decision 0040. FocusItem rows each
    // leave the focus tab group that shows them.
    void removeRows(SidebarModel::Kind kind, const QStringList &ids);

    // The Inbox. Filing adds the entries' items to the tab group, in the
    // order of the list, before beforeId, then deletes the entries, and
    // records the tab group as a recent destination.
    void fileEntries(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId = {});
    void fileEntriesTo(const QStringList &entryIds);   // "Move to…": the picker
    // The picker in Task mode, then the tab group dialog, with the entries'
    // suggested name. Returns the new tab group's id, or empty.
    QString newTabGroupFromEntries(const QStringList &entryIds);
    void removeEntries(const QStringList &entryIds);   // no question; offers Undo
    // Duplicate Pages' Remove and Keep Only This: items of tab groups and
    // Inbox entries together. One question naming the page or the count,
    // unless Shift is held, and one Undo for all of them. See decision 0100.
    void removeCopies(const QStringList &itemIds, const QStringList &entryIds);

    // The tabs of an open tab group. See docs/plans/m3-tabs-and-pages.md#entityactions.
    //
    // Adds an item as it is given, with its id, before beforeId (empty, or
    // not an item of the tab group: the end). addedAt is set when empty.
    // Returns the item's id, or empty for an unknown tab group, an id
    // already in use, or a task file that cannot be changed. Emits no
    // created(): the tab is shown already.
    QString addItem(const QString &tabGroupId, Item item, const QString &beforeId = {});
    // A web page item made from an address, as pasted, dropped or kept from
    // a temporary tab: the kind's config from the address; the title given,
    // or else the kind's defaultTitle(). titleFromPage is set either way, so
    // the page's own title follows. Empty when no kind accepts the address.
    // id is the new item's id; empty makes one.
    QString addPage(const QString &tabGroupId, const QUrl &url, const QString &title = {},
                    const QString &beforeId = {}, const QString &id = {});
    // Addresses opened from outside the app, as a link handed over by the
    // system or by another start of the app: the destination picker, titled
    // "Add to", then one web page item per address, in order, at the end of
    // the tab group chosen, recorded as a recent destination. The picker
    // offers the Inbox first, and starts there; chosen, each address gets an
    // Inbox entry of its own. Addresses no kind accepts are left out.
    // Returns the new items' ids, in order, or none when cancelled or
    // nothing was added. See decisions 0042 and 0065. A click on the
    // picker's note on saved pages adds nothing, and opens the first place
    // that holds them, with the page selected and shown in the sidebar.
    QStringList addPagesTo(const QList<QUrl> &urls);
    // A web page item made from an address, as addPage() makes it, in a new
    // Inbox entry. The item's id, or empty when no kind accepts the address.
    QString addPageToInbox(const QUrl &url);
    // A web page item without an address, titled "New Page" with
    // titleFromPage set, as + and Ctrl+T make. Its view saves the first
    // address loaded in it. See decision 0026.
    QString addBlankPage(const QString &tabGroupId, const QString &beforeId = {});
    // A new item from a kind's choice of the + menus, before beforeId, as
    // addItem() places it: a web choice as addBlankPage() makes it, any
    // other with the choice's config and title. A plugin item has
    // titleFromPage set, so the page's setTitle names it until the user
    // renames it, and its plugin is added to the workspace's plugin list
    // when the list has no entry for it. The new id, or empty.
    QString addChoice(const QString &tabGroupId, const NewItemChoice &choice, const QString &beforeId = {});
    // A copy right after the item, with a new id and addedAt.
    QString duplicateItem(const QString &id);
    // Replaces an item's config, as its view saves it. Nothing when equal.
    // The item may be in a task or in an Inbox entry, as a focus tab
    // group's are.
    void setItemConfig(const QString &id, const QJsonObject &config);
    // Whether setItemConfig() would write now, without telling the user:
    // the item exists, its file can be changed, and the workspace is not
    // read-only. See ItemContext::canUpdateConfig().
    bool canSetItemConfig(const QString &id) const;
    // Takes the page's title while the item's titleFromPage is set. Nothing
    // when the title is empty or equal. The item may be in an Inbox entry.
    void setTitleFromPage(const QString &id, const QString &title);
    // Rename to Page Title: each item of titles, by id, takes its title
    // there, its page's title, once. titleFromPage stays as it is. Nothing
    // for an empty title or an equal one.
    void renameToPageTitles(const QHash<QString, QString> &titles);
    // The items among ids whose page view, in an open tab group, shows a
    // title other than the item's, with that title.
    QHash<QString, QString> pageTitles(const QStringList &ids) const;
    // The tab group's web pages, by their saved addresses, in the default
    // browser, or in Chrome with the tab group's name and colour.
    void openInBrowser(const QString &tabGroupId, BrowserOpener::Target target = BrowserOpener::Target::DefaultBrowser);
    // The saved addresses of the tab group's items, one per line, to the
    // clipboard.
    void copyAllAddresses(const QString &tabGroupId);
    // The same for several tab groups, one after the other.
    void copyAllAddressesOf(const QStringList &tabGroupIds);

    // The workspace's plugin list. See
    // docs/research/plugin-system.md#who-writes-it. The list is written only
    // while the library is on, with a store that is not read-only, and when
    // the workspace file can be changed now.
    //
    // Connected to PluginLibrary::used(): raises the entry of id to the
    // running version, name and updateUrl, when the list has the entry and
    // the running version is newer. The version never goes down. Says
    // nothing when the file cannot be changed.
    void raiseWorkspacePlugin(const QString &id, const PluginSnapshotPtr &running);
    // Remove from Workspace in the Plugins dialog: asks, saying how many
    // items use the plugin, then drops its entry. Informs the user when the
    // list cannot be written. Whether it was removed.
    bool removeWorkspacePlugin(const QString &id);
    // The items of the workspace, in tasks and in the Inbox, that use the
    // plugin id.
    int pluginItemCount(const QString &id) const;

    // Favorites. See docs/ui.md#favorites.
    //
    // Marks the items as favorites, or takes them out of Favorites. Only
    // items of tab groups are changed; Inbox items and unknown ids are
    // skipped, as are items already as asked. Nothing when a task file
    // cannot be changed.
    void setFavorite(const QStringList &itemIds, bool favorite);
    // "Add to Favorites" while one of the items of tab groups among itemIds
    // is not a favorite, else "Remove from Favorites". Nothing when none is
    // an item of a tab group.
    void addFavoriteAction(QMenu *menu, const QStringList &itemIds);
    // The menu of the Favorites list, after its Open and Show in Sidebar:
    // the items' page actions, Edit Item… for one, and Remove from
    // Favorites.
    void fillFavoritesMenu(QMenu *menu, const QStringList &itemIds);
    // The menu of Recent's lists, after their Open and Show in Sidebar: the
    // items' page actions, Edit Item… for one, and Add to Favorites.
    void fillRecentMenu(QMenu *menu, const QStringList &itemIds);

    // Item shortcuts. See docs/ui.md#item-shortcuts.
    //
    // Takes the items' shortcuts away. Only items of tab groups are changed;
    // Inbox items, unknown ids and items without one are skipped. Nothing
    // when a task file cannot be changed.
    void removeShortcuts(const QStringList &itemIds);
    // The menu of the Shortcuts list, after its Open and Show in Sidebar:
    // Edit Item… for one, and Remove Shortcut.
    void fillShortcutsMenu(QMenu *menu, const QStringList &itemIds);

    // Items in the sidebar, as the tab's menu does them. Reload and Back to
    // Saved act on the items' page views in open tab groups; Back to Saved
    // does not load an unloaded page. The addresses are the saved ones.
    void reloadItems(const QStringList &ids);
    void backToSavedItems(const QStringList &ids);
    void copyItemAddresses(const QStringList &ids);   // one per line
    // In one call, so they open together.
    void openItemsInBrowser(const QStringList &ids, BrowserOpener::Target target = BrowserOpener::Target::DefaultBrowser);

    // Undoes the last removal still offered: puts the tab group, the items or
    // the Inbox entries back where they were, if their task or tab group is
    // still there, or the deleted focus tab groups. Each new removal replaces
    // the one offered.
    //
    // Removing tab groups, items or Inbox entries drops their items' ids from
    // every focus tab group in the same command; Undo puts them back after
    // the items: a focus tab group not changed since as it was, else with
    // each id back before the next one it kept.
    void undo();

    // Focus tab groups. See docs/ui.md#focus and decision 0056.
    //
    // The focus tab group dialog, then a new one last in order. Its id, or
    // empty when cancelled.
    QString newFocusGroup();
    void editFocusGroup(const QString &id);
    // Asks unless Shift is held, then offers Undo. No item is removed.
    void deleteFocusGroup(const QString &id);
    // A sidebar drop: before beforeId, a focus tab group's id; empty is the end.
    void moveFocusGroup(const QString &id, const QString &beforeId);
    // Adds the items before beforeId (an item id), or at the end. An item in
    // another focus tab group leaves it; one already in this one moves to
    // the place. Ids of no item, and temporary tab ids, are ignored.
    void addToFocus(const QString &focusGroupId, const QStringList &itemIds, const QString &beforeId = {});
    // Closing focus tabs: no question, no Undo. The items stay in their homes.
    // Each of the items focusGroupId names leaves it and every other focus
    // tab group that names it too, so its tab does not reappear there.
    void removeFromFocus(const QString &focusGroupId, const QStringList &itemIds);
    // + and Ctrl+T in a focus tab group: a blank web page item (kindId
    // "web") or a note ("markdown") in a new Inbox entry, added before
    // beforeId. The new item's id, or empty.
    QString addNewToFocus(const QString &focusGroupId, const QString &kindId, const QString &beforeId = {});
    // As addItem(), for a focus tab group: the item goes in a new Inbox
    // entry, and its reference before beforeId, or at the end. Returns the
    // item's id, or empty for an unknown focus tab group, an id already in
    // use, or a focus file that cannot be changed.
    QString addItemToFocus(const QString &focusGroupId, Item item, const QString &beforeId = {});
    // As addPage(), for a focus tab group: a web page item made from an
    // address, as pasted, dropped, kept or added from a link, through
    // addItemToFocus(). Empty when no kind accepts the address.
    QString addPageToFocus(const QString &focusGroupId, const QUrl &url, const QString &title = {},
                           const QString &beforeId = {}, const QString &id = {});
    // Whether the store would write a change to the focus tab group's file.
    // When it cannot, informs the user, as a refused command does, and says
    // false. A command that changes another file first, as Keep in a focus
    // tab group changes the home task, asks this before it.
    bool canChangeFocusGroup(const QString &focusGroupId) const;
    // Open in Browser and Copy All Addresses of a focus tab group's visible items.
    void openFocusGroupInBrowser(const QString &focusGroupId, BrowserOpener::Target target = BrowserOpener::Target::DefaultBrowser);
    void copyFocusGroupAddresses(const QString &focusGroupId);
    // Adds "Add to Focus ▸" when an item is in no focus tab group: the
    // focus tab groups, a separator and "New Focus Tab Group…", which adds
    // the items to the new one. When every item is in one, adds "Move to
    // Focus ▸" instead, the same menu, which moves them. Adds "Remove from
    // Focus" when an item is in one, which takes those items out of theirs.
    // Nothing for no items.
    void addFocusMenu(QMenu *menu, const QStringList &itemIds);
    // Adds "Move to Focus ▸", which moves items of focus tab groups to
    // another one or to a new one. A focus tab group that holds every item
    // is disabled. Nothing for no items.
    void addMoveToFocusMenu(QMenu *menu, const QStringList &itemIds);

    // The commands of a sidebar row, a TrashView row and the + button. See
    // docs/plans/m2-editing-and-sync.md#menus. focusGroupId is a FocusItem
    // row's FocusGroupIdRole, as for removeRow().
    void fillMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id, const QString &focusGroupId = {});
    // The menu of several selected sidebar rows of one kind: the commands
    // they share. One id fills fillMenu()'s. See decision 0040.
    void fillRowsMenu(QMenu *menu, SidebarModel::Kind kind, const QStringList &ids,
                      const QString &focusGroupId = {});
    // The menu of the Trash list: Restore and Delete Permanently… for the
    // chosen projects and tasks, when there are any, then Empty Trash…,
    // enabled while the trash holds something.
    void fillTrashMenu(QMenu *menu, const QStringList &projectIds, const QStringList &taskIds);
    void fillTrashMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id);
    void fillAddMenu(QMenu *menu, SidebarModel::Kind selectedKind, const QString &selectedId);

signals:
    // "Removed 'title'." and the like. The window shows the Undo bar.
    void undoOffered(const QString &text);
    // A new entity, so the sidebar can reveal it.
    void created(mirantepages::SidebarModel::Kind kind, const QString &id);
    // "Open" in a menu.
    void openTabGroupRequested(const QString &tabGroupId, const QString &itemId);
    void openInboxRequested();
    // The Inbox, with this entry selected: a click on the note of the "Add to"
    // picker on a page saved in the Inbox.
    void openInboxEntryRequested(const QString &entryId);
    // "Open" on the Favorites row.
    void openFavoritesRequested();
    void openRecentRequested();
    // "Open" on the Trash row.
    void openTrashRequested();
    // "Open" on a focus tab group or one of its items; itemId may be empty.
    void openFocusGroupRequested(const QString &focusGroupId, const QString &itemId);
    // "Show in Sidebar" on an item of a focus tab group: its home row.
    void revealRequested(const QString &id);
    // "Collapse Other Tasks" in a task's menu.
    void collapseOtherTasksRequested(const QString &taskId);
    // "Expand Tab Groups" (expanded true) or "Collapse Tab Groups" in a task's menu.
    void tabGroupsExpansionRequested(const QString &taskId, bool expanded);
    // "Expand All Children" (expanded true) or "Collapse All Children" in the
    // menu of a group, a project or the Focus heading.
    void childrenExpansionRequested(const QString &id, bool expanded);

private:
    // "Expand All Children" and "Collapse All Children" for the row id.
    void addChildrenExpansionActions(QMenu *menu, const QString &id, bool enabled);
    // Reload, Back to Saved, Copy Address or Addresses and Open in Browser,
    // for items in a sidebar menu.
    void addItemPageActions(QMenu *menu, const QStringList &ids);
    // "Add to Focus ▸" or "Move to Focus ▸", titled title, for
    // addFocusMenu() and addMoveToFocusMenu(), on items that exist.
    void addToFocusMenu(QMenu *menu, const QStringList &ids, const QString &title);

    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
