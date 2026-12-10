// Adapted from mirante-core src/ui/EntityActions.cpp.
#include "ui/EntityActions.h"

#include "bridge/BrowserOpener.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/Model.h"
#include "core/Profiles.h"
#include "core/Sorting.h"
#include "core/Store.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "ui/DestinationPicker.h"
#include "ui/DisplayNames.h"
#include "ui/GroupDialog.h"
#include "ui/ItemDialog.h"
#include "ui/ProjectDialog.h"
#include "ui/TabGroupDialog.h"
#include "ui/TaskDialog.h"

#include <QAction>
#include <QActionGroup>
#include <QClipboard>
#include <QDialog>
#include <QGuiApplication>
#include <QMenu>
#include <QMessageBox>
#include <QSet>

#include <algorithm>
#include <optional>
#include <utility>

namespace mirantepages {

namespace {

const QString webKind = QStringLiteral("web");
const QString markdownKind = QStringLiteral("markdown");

template <typename T>
std::vector<T> copies(const std::vector<const T *> &entries)
{
    std::vector<T> values;
    values.reserve(entries.size());
    for (const T *entry : entries)
        values.push_back(*entry);
    return values;
}

template <typename T>
std::vector<int> ordersOf(const std::vector<const T *> &entries, const QString &leftOut = {})
{
    std::vector<int> orders;
    for (const T *entry : entries) {
        if (entry->id != leftOut)
            orders.push_back(entry->order);
    }
    return orders;
}

// The index, among the siblings other than the moved one in sorted order, of
// the one named beforeId; their count when beforeId is not among them. moved
// is the entity when it is already among the siblings, else nullptr. A drop
// before the moved one itself keeps its place.
template <typename T, typename Before>
int indexBefore(std::vector<const T *> others, const T *moved, const QString &beforeId, Before before)
{
    if (moved && beforeId == moved->id) {
        return static_cast<int>(
            std::count_if(others.begin(), others.end(), [&](const T *other) { return before(*other, *moved); }));
    }
    std::sort(others.begin(), others.end(), [&before](const T *a, const T *b) { return before(*a, *b); });
    const auto it = std::find_if(others.begin(), others.end(), [&beforeId](const T *e) { return e->id == beforeId; });
    return static_cast<int>(it - others.begin());
}

// "1 task", "4 tasks". Spelled out so the text reads well without a translation.
QString countText(int count, const QString &one, const QString &many)
{
    return count == 1 ? one : many.arg(count);
}

QString projectsText(int count)
{
    return countText(count, EntityActions::tr("1 project"), EntityActions::tr("%1 projects"));
}

QString tasksText(int count)
{
    return countText(count, EntityActions::tr("1 task"), EntityActions::tr("%1 tasks"));
}

QString groupsText(int count)
{
    return countText(count, EntityActions::tr("1 group"), EntityActions::tr("%1 groups"));
}

QString tabGroupsText(int count)
{
    return countText(count, EntityActions::tr("1 tab group"), EntityActions::tr("%1 tab groups"));
}

QString itemsText(int count)
{
    return countText(count, EntityActions::tr("1 item"), EntityActions::tr("%1 items"));
}

QString stateName(TaskState state)
{
    switch (state) {
    case TaskState::Active:
        return EntityActions::tr("Active");
    case TaskState::Done:
        return EntityActions::tr("Done");
    case TaskState::Archived:
        return EntityActions::tr("Archived");
    }
    return {};
}

} // namespace

// The first entry of a dialog's profile choice: what the entity uses when
// it names no profile of its own.
QString groupInherited(const Model &model)
{
    return EntityActions::tr("Workspace default (%1)").arg(profiles::name(model, profiles::defaultProfile(model)));
}

QString tabGroupInherited(const Model &model, const QString &taskId)
{
    const Task *task = model.task(taskId);
    const Project *project = task ? model.project(task->projectId) : nullptr;
    const QString groupId = project ? project->groupId : QString();
    return EntityActions::tr("Same as group (%1)").arg(profiles::name(model, profiles::ofGroup(model, groupId)));
}

QString itemInherited(const Model &model, const QString &tabGroupId)
{
    return EntityActions::tr("Same as tab group (%1)")
        .arg(profiles::name(model, profiles::ofTabGroup(model, tabGroupId)));
}

struct EntityActions::Private
{
    // The removal that Undo can still put back.
    struct Removal {
        enum class What { None, TabGroups, Items, Entries };
        // A tab group removed, with the task it was in and its index there.
        struct RemovedTabGroup {
            QString taskId;
            int index = -1;
            TabGroup tabGroup;
        };
        // An item removed, with the tab group it was in and its index there.
        struct RemovedItem {
            QString tabGroupId;
            int index = -1;
            Item item;
        };
        What what = What::None;
        std::vector<RemovedTabGroup> tabGroups;   // in the order removed
        std::vector<RemovedItem> items;           // in the order removed
        std::vector<InboxEntry> entries;
    };

    EntityActions *q;
    Model &model;
    DeviceSettings &settings;
    const KindRegistry &kinds;
    QWidget *dialogParent = nullptr;
    QString workspaceDir;
    std::function<bool(QDialog &)> exec;
    std::function<bool(const QString &)> confirm;
    std::function<Qt::KeyboardModifiers()> modifiers;
    std::function<void(const QString &)> inform;
    std::function<void()> savePending;
    const Store *store = nullptr;
    BrowserOpener *opener = nullptr;
    ItemIcons *itemIcons = nullptr;
    std::function<ItemView *(const QString &)> itemView;
    Removal removal;

    Private(EntityActions *q, Model &model, DeviceSettings &settings, const KindRegistry &kinds,
            QWidget *dialogParent)
        : q(q)
        , model(model)
        , settings(settings)
        , kinds(kinds)
        , dialogParent(dialogParent)
    {
    }

    bool shiftHeld() const { return modifiers && (modifiers() & Qt::ShiftModifier); }

    QString itemTitle(const Item &item) const { return displaynames::itemTitle(item, kinds.find(item.kind)); }

    void offerUndo(Removal value, const QString &text)
    {
        removal = std::move(value);
        emit q->undoOffered(text);
    }

    // The entries that exist, in the order given, each once.
    std::vector<const InboxEntry *> entries(const QStringList &ids) const
    {
        std::vector<const InboxEntry *> result;
        QSet<QString> seen;
        for (const QString &id : ids) {
            const InboxEntry *entry = model.inboxEntry(id);
            if (entry && !seen.contains(id)) {
                seen.insert(id);
                result.push_back(entry);
            }
        }
        return result;
    }

    // The entries' items, each with an id no other item has.
    std::vector<Item> itemsOf(const std::vector<const InboxEntry *> &list) const
    {
        std::vector<Item> items;
        QSet<QString> used;
        for (const InboxEntry *entry : list) {
            Item item = entry->item;
            if (item.id.isEmpty() || used.contains(item.id) || model.item(item.id))
                item.id = edits::newId();
            used.insert(item.id);
            items.push_back(item);
        }
        return items;
    }

    // Deletes the entries once their items are written to a task.
    void removeEntries(const std::vector<const InboxEntry *> &list)
    {
        QStringList ids;
        for (const InboxEntry *entry : list)
            ids << entry->id;
        for (const QString &id : std::as_const(ids))
            model.removeInboxEntry(id);
    }

    void addRecent(const QString &tabGroupId) { settings.addRecentDestination(workspaceDir, tabGroupId); }

    // A task that can take a tab group or an item from the destination
    // picker: known, active, and not in the trash.
    bool isDestination(const Task *task) const
    {
        return task && !task->isClosed() && !model.taskInTrash(task->id);
    }

    // Writes the item dialog's change to the workspace's host icons: the
    // entries that differ between before and after, over the workspace as
    // it is now. When the workspace file cannot be changed, informs the user
    // and says false, so the caller keeps the chosen icon on the item.
    bool applyHostIcons(const QJsonObject &before, const QJsonObject &after)
    {
        if (before == after)
            return true;
        if (store && !store->canChange(store::workspaceFileName())) {
            inform(EntityActions::tr("The workspace file cannot be changed now, so the icon was kept for this item "
                                     "only."));
            return false;
        }
        WorkspaceInfo workspace = model.workspace();
        for (auto it = before.begin(); it != before.end(); ++it) {
            if (!after.contains(it.key()))
                workspace.hostIcons.remove(it.key());
        }
        for (auto it = after.begin(); it != after.end(); ++it) {
            if (before.value(it.key()) != it.value())
                workspace.hostIcons.insert(it.key(), it.value());
        }
        model.setWorkspace(workspace);
        return true;
    }

    // Whether the store would write a change to each task and Inbox entry.
    // When one cannot be changed, informs the user and says false, so a
    // command that changes two files changes neither. See Store::canChange().
    bool canChange(const std::vector<const Task *> &tasks, const std::vector<const InboxEntry *> &list = {}) const
    {
        if (!store)
            return true;
        const QString why = EntityActions::tr("its file could not be read or was written by a newer version.");
        for (const Task *task : tasks) {
            if (task && !store->canChange(store::taskPath(task->id))) {
                inform(EntityActions::tr("Task %1 cannot be changed: %2").arg(task->title, why));
                return false;
            }
        }
        for (const InboxEntry *entry : list) {
            if (!store->canChange(store::inboxPath(entry->id))) {
                inform(EntityActions::tr("The Inbox entry %1 cannot be changed: %2").arg(itemTitle(entry->item), why));
                return false;
            }
        }
        return true;
    }

    // The index of beforeId among the tab group's items; -1, the end, when
    // it is not one of them.
    static int indexOfItem(const TabGroup &tabGroup, const QString &beforeId)
    {
        for (std::size_t i = 0; i < tabGroup.items.size(); ++i) {
            if (tabGroup.items[i].id == beforeId)
                return static_cast<int>(i);
        }
        return -1;
    }

    // The first kind that accepts the address, in the order added.
    const ItemKind *kindFor(const QUrl &url) const
    {
        if (!url.isValid() || url.isEmpty())
            return nullptr;
        for (const ItemKind *kind : kinds.all()) {
            if (kind->acceptsUrl(url))
                return kind;
        }
        return nullptr;
    }

    // The saved addresses of the tab group's items, in order.
    QList<QUrl> addresses(const TabGroup &tabGroup) const
    {
        QList<QUrl> urls;
        for (const Item &item : tabGroup.items) {
            const ItemKind *kind = kinds.find(item.kind);
            const QString address = kind ? kind->address(item.config) : QString();
            if (!address.isEmpty())
                urls << QUrl(address);
        }
        return urls;
    }

    // The saved address of an item; empty when it has none.
    QUrl itemAddress(const QString &id) const
    {
        const Item *item = model.item(id);
        const ItemKind *kind = item ? kinds.find(item->kind) : nullptr;
        const QString address = kind ? kind->address(item->config) : QString();
        return address.isEmpty() ? QUrl() : QUrl(address);
    }

    QList<QUrl> itemAddresses(const QStringList &ids) const
    {
        QList<QUrl> urls;
        for (const QString &id : ids) {
            if (const QUrl url = itemAddress(id); !url.isEmpty())
                urls << url;
        }
        return urls;
    }

    // The page views of items in open tab groups.
    QList<ItemView *> itemViews(const QStringList &ids) const
    {
        QList<ItemView *> views;
        if (!itemView)
            return views;
        for (const QString &id : ids) {
            if (ItemView *view = itemView(id))
                views << view;
        }
        return views;
    }

    // Runs the tab group dialog for a new tab group, named name, and adds it
    // last in the task.
    QString newTabGroup(const QString &taskId, const QString &name)
    {
        if (!model.task(taskId))
            return {};
        TabGroupDialog dialog(edits::newTabGroup(name), model.profiles(), tabGroupInherited(model, taskId),
                              dialogParent);
        if (!exec(dialog))
            return {};
        const Task *task = model.task(taskId);
        if (!task)
            return {};
        const TabGroup value = dialog.value();
        model.setTask(edits::insertTabGroup(*task, value, -1));
        emit q->created(SidebarModel::Kind::TabGroup, value.id);
        return value.id;
    }

    // Runs the destination picker and says whether a destination was chosen.
    bool pick(DestinationPicker &picker, QString *chosenId, bool *newTabGroup)
    {
        if (!exec(picker))
            return false;
        *chosenId = picker.chosenId();
        *newTabGroup = picker.wantsNewTabGroup();
        return !chosenId->isEmpty();
    }
};

EntityActions::EntityActions(Model &model, DeviceSettings &settings, const KindRegistry &kinds, QWidget *dialogParent)
    : d(std::make_unique<Private>(this, model, settings, kinds, dialogParent))
{
    d->exec = [](QDialog &dialog) { return dialog.exec() == QDialog::Accepted; };
    d->confirm = [this](const QString &question) {
        return QMessageBox::question(d->dialogParent, QGuiApplication::applicationDisplayName(), question)
            == QMessageBox::Yes;
    };
    d->modifiers = [] { return QGuiApplication::queryKeyboardModifiers(); };
    d->inform = [this](const QString &text) {
        QMessageBox::information(d->dialogParent, QGuiApplication::applicationDisplayName(), text);
    };
}

EntityActions::~EntityActions() = default;

void EntityActions::setWorkspaceDir(const QString &dir) { d->workspaceDir = dir; }

void EntityActions::setExec(std::function<bool(QDialog &dialog)> exec) { d->exec = std::move(exec); }

void EntityActions::setConfirm(std::function<bool(const QString &question)> confirm)
{
    d->confirm = std::move(confirm);
}

void EntityActions::setModifiers(std::function<Qt::KeyboardModifiers()> modifiers)
{
    d->modifiers = std::move(modifiers);
}

void EntityActions::setInform(std::function<void(const QString &text)> inform) { d->inform = std::move(inform); }

void EntityActions::setSavePending(std::function<void()> savePending) { d->savePending = std::move(savePending); }

void EntityActions::setStore(const Store *store) { d->store = store; }

// Creating.

QString EntityActions::newGroup()
{
    GroupDialog dialog(edits::newGroup(QString()), d->model.profiles(), groupInherited(d->model), d->dialogParent);
    if (!d->exec(dialog))
        return {};
    Group group = dialog.value();
    group.order = edits::nextOrder(ordersOf(d->model.groups(), group.id));
    d->model.setGroup(group);
    emit created(SidebarModel::Kind::Group, group.id);
    return group.id;
}

QString EntityActions::newProject(const QString &groupId)
{
    if (!d->model.group(groupId))
        return {};
    ProjectDialog dialog(edits::newProject(groupId, QString()), d->model, d->dialogParent);
    if (!d->exec(dialog))
        return {};
    Project project = dialog.value();
    // The dialog may have chosen another group.
    if (!d->model.group(project.groupId))
        return {};
    project.order = edits::nextOrder(ordersOf(d->model.projectsOfGroup(project.groupId), project.id));
    d->model.setProject(project);
    emit created(SidebarModel::Kind::Project, project.id);
    return project.id;
}

QString EntityActions::newTask(const QString &projectId)
{
    if (!d->model.project(projectId))
        return {};
    TaskDialog dialog(edits::newTask(projectId, QString()), d->model, d->dialogParent);
    if (!d->exec(dialog))
        return {};
    Task task = dialog.value();
    // The dialog may have chosen another project.
    if (!d->model.project(task.projectId))
        return {};
    task.order = edits::nextOrder(ordersOf(d->model.tasksOfProject(task.projectId), task.id));
    d->model.setTask(task);
    emit created(SidebarModel::Kind::Task, task.id);
    return task.id;
}

QString EntityActions::newTabGroup(const QString &taskId) { return d->newTabGroup(taskId, QString()); }

QString EntityActions::newItem(const QString &tabGroupId, const QString &kindId)
{
    const ItemKind *kind = d->kinds.find(kindId);
    if (!kind || !d->model.tabGroup(tabGroupId))
        return {};
    const QJsonObject config = kind->newConfig();
    Item item;
    if (kindId == markdownKind) {
        item = edits::newItem(kindId, kind->defaultTitle(config), config);
    } else {
        ItemDialog dialog(edits::newItem(kindId, QString(), config), d->kinds, true, d->model.profiles(),
                          itemInherited(d->model, tabGroupId), d->dialogParent);
        const QJsonObject hostIcons = d->model.workspace().hostIcons;
        if (d->itemIcons)
            dialog.setItemIcons(d->itemIcons, hostIcons);
        if (!d->exec(dialog))
            return {};
        item = dialog.value();
        if (!d->applyHostIcons(hostIcons, dialog.hostIcons()))
            item.icon = dialog.iconChoice();
    }
    const Task *task = d->model.taskOfTabGroup(tabGroupId);
    if (!task)
        return {};
    d->model.setTask(edits::insertItem(*task, tabGroupId, item, -1));
    emit created(SidebarModel::Kind::Item, item.id);
    return item.id;
}

// Editing.

void EntityActions::editGroup(const QString &id)
{
    const Group *group = d->model.group(id);
    if (!group)
        return;
    const Group before = *group;
    GroupDialog dialog(before, d->model.profiles(), groupInherited(d->model), d->dialogParent);
    if (!d->exec(dialog))
        return;
    group = d->model.group(id);
    if (!group)
        return;
    // The fields edited in the dialog over the group as it is now, which a
    // reload may have changed while the dialog was open.
    const Group value = dialog.value();
    Group changed = *group;
    if (value.name != before.name)
        changed.name = value.name;
    if (value.colour != before.colour)
        changed.colour = value.colour;
    if (value.profile != before.profile)
        changed.profile = value.profile;
    d->model.setGroup(changed);
}

void EntityActions::editProject(const QString &id)
{
    const Project *project = d->model.project(id);
    if (!project)
        return;
    ProjectDialog dialog(*project, d->model, d->dialogParent);
    if (!d->exec(dialog))
        return;
    project = d->model.project(id);
    Project value = dialog.value();
    if (!project || !d->model.group(value.groupId))
        return;
    // Another group: last there.
    if (value.groupId != project->groupId)
        value.order = edits::nextOrder(ordersOf(d->model.projectsOfGroup(value.groupId), id));
    d->model.setProject(value);
}

void EntityActions::editTask(const QString &id)
{
    const Task *task = d->model.task(id);
    if (!task)
        return;
    TaskDialog dialog(*task, d->model, d->dialogParent);
    if (!d->exec(dialog))
        return;
    task = d->model.task(id);
    const Task value = dialog.value();
    if (!task || !d->model.project(value.projectId))
        return;
    // The edited fields over the task as it is now, whose tab groups may have
    // changed while the dialog was open.
    Task changed = *task;
    changed.title = value.title;
    changed.state = value.state;
    changed.colour = value.colour;
    if (value.projectId != task->projectId) {
        changed.projectId = value.projectId;
        changed.order = edits::nextOrder(ordersOf(d->model.tasksOfProject(value.projectId), id));
    }
    d->model.setTask(changed);
}

void EntityActions::editTabGroup(const QString &id)
{
    const TabGroup *tabGroup = d->model.tabGroup(id);
    if (!tabGroup)
        return;
    const TabGroup before = *tabGroup;
    const Task *owner = d->model.taskOfTabGroup(id);
    TabGroupDialog dialog(before, d->model.profiles(), tabGroupInherited(d->model, owner ? owner->id : QString()),
                          d->dialogParent);
    if (!d->exec(dialog))
        return;
    tabGroup = d->model.tabGroup(id);
    const Task *task = d->model.taskOfTabGroup(id);
    if (!tabGroup || !task)
        return;
    // The edited fields over the tab group as it is now, whose items may have
    // changed while the dialog was open.
    const TabGroup value = dialog.value();
    TabGroup changed = *tabGroup;
    changed.name = value.name;
    changed.colour = value.colour;
    if (value.profile != before.profile)
        changed.profile = value.profile;
    d->model.setTabGroup(task->id, changed);
}

void EntityActions::editItem(const QString &id)
{
    const Item *item = d->model.item(id);
    if (!item)
        return;
    const Item before = *item;
    const TabGroup *owner = d->model.tabGroupOfItem(id);
    ItemDialog dialog(before, d->kinds, false, d->model.profiles(),
                      itemInherited(d->model, owner ? owner->id : QString()), d->dialogParent);
    const QJsonObject hostIcons = d->model.workspace().hostIcons;
    if (d->itemIcons)
        dialog.setItemIcons(d->itemIcons, hostIcons);
    if (!d->exec(dialog))
        return;
    // The host's icon stands on its own, so it is kept even if the item
    // went while the dialog was open.
    Item value = dialog.value();
    if (!d->applyHostIcons(hostIcons, dialog.hostIcons()))
        value.icon = dialog.iconChoice();
    item = d->model.item(id);
    const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
    if (!item || !tabGroup)
        return;
    // The fields edited in the dialog over the item as it is now, which a
    // reload may have changed while the dialog was open: the title, and the
    // configuration keys the typed address changed.
    Item changed = *item;
    if (value.title != before.title || value.titleFromPage != before.titleFromPage) {
        changed.title = value.title;
        changed.titleFromPage = value.titleFromPage;
    }
    for (auto it = value.config.begin(); it != value.config.end(); ++it) {
        if (before.config.value(it.key()) != it.value())
            changed.config.insert(it.key(), it.value());
    }
    if (value.profile != before.profile)
        changed.profile = value.profile;
    if (value.icon != before.icon)
        changed.icon = value.icon;
    d->model.setItem(tabGroup->id, changed);
}

void EntityActions::setState(const QString &taskId, TaskState state)
{
    const Task *task = d->model.task(taskId);
    if (!task || task->state == state)
        return;
    Task changed = *task;
    changed.state = state;
    d->model.setTask(changed);
}

void EntityActions::editRow(SidebarModel::Kind kind, const QString &id)
{
    switch (kind) {
    case SidebarModel::Kind::Group:
        editGroup(id);
        break;
    case SidebarModel::Kind::Project:
        editProject(id);
        break;
    case SidebarModel::Kind::Task:
        editTask(id);
        break;
    case SidebarModel::Kind::TabGroup:
        editTabGroup(id);
        break;
    case SidebarModel::Kind::Item:
        editItem(id);
        break;
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    }
}

// Moving.

void EntityActions::moveGroup(const QString &id, const QString &beforeId)
{
    const Group *group = d->model.group(id);
    if (!group)
        return;
    std::vector<const Group *> others;
    for (const Group *other : d->model.groups()) {
        if (other->id != id)
            others.push_back(other);
    }
    const int index = indexBefore(others, group, beforeId, sorting::groupBefore);
    for (const Group &changed : edits::moveGroup(copies(d->model.groups()), id, index))
        d->model.setGroup(changed);
}

void EntityActions::moveProject(const QString &id, const QString &groupId, const QString &beforeId)
{
    const Project *project = d->model.project(id);
    if (!project || !d->model.group(groupId))
        return;
    std::vector<const Project *> others;
    for (const Project *other : d->model.projectsOfGroup(groupId)) {
        if (other->id != id)
            others.push_back(other);
    }
    const bool sameGroup = project->groupId == groupId;
    const int index = indexBefore(others, sameGroup ? project : nullptr, beforeId, sorting::projectBefore);
    std::vector<Project> siblings = copies(others);
    Project moved = *project;
    moved.groupId = groupId;
    siblings.push_back(moved);
    for (const Project &changed : edits::moveProject(std::move(siblings), id, index))
        d->model.setProject(changed);
}

void EntityActions::moveTask(const QString &id, const QString &projectId, const QString &beforeId)
{
    const Task *task = d->model.task(id);
    if (!task || !d->model.project(projectId))
        return;
    std::vector<const Task *> others;
    for (const Task *other : d->model.tasksOfProject(projectId)) {
        if (other->id != id)
            others.push_back(other);
    }
    const bool sameProject = task->projectId == projectId;
    const int index = indexBefore(others, sameProject ? task : nullptr, beforeId, sorting::taskBefore);
    std::vector<Task> siblings = copies(others);
    Task moved = *task;
    moved.projectId = projectId;
    siblings.push_back(moved);
    for (const Task &changed : edits::moveTask(std::move(siblings), id, index))
        d->model.setTask(changed);
}

void EntityActions::moveTabGroup(const QString &id, const QString &taskId, const QString &beforeId)
{
    const Task *from = d->model.taskOfTabGroup(id);
    const Task *to = d->model.task(taskId);
    if (!from || !to || (from != to && !d->canChange({from, to})))
        return;
    // The index among the destination's tab groups without the moved one.
    int index = -1;
    int position = 0;
    for (const TabGroup &tabGroup : to->tabGroups) {
        if (tabGroup.id == beforeId) {
            index = position;
            break;
        }
        if (tabGroup.id != id)
            ++position;
    }
    d->model.moveTabGroup(id, taskId, index);
}

void EntityActions::moveItem(const QString &id, const QString &tabGroupId, const QString &beforeId)
{
    const TabGroup *to = d->model.tabGroup(tabGroupId);
    if (!d->model.item(id) || !to)
        return;
    const Task *fromTask = d->model.taskOfTabGroup(d->model.tabGroupOfItem(id)->id);
    const Task *toTask = d->model.taskOfTabGroup(tabGroupId);
    if (fromTask != toTask && !d->canChange({fromTask, toTask}))
        return;
    int index = -1;
    int position = 0;
    for (const Item &item : to->items) {
        if (item.id == beforeId) {
            index = position;
            break;
        }
        if (item.id != id)
            ++position;
    }
    d->model.moveItem(id, tabGroupId, index);
}

void EntityActions::moveRow(SidebarModel::Kind kind, const QString &id, const QString &parentId,
                            const QString &beforeId)
{
    if (id == parentId)
        return;
    switch (kind) {
    case SidebarModel::Kind::Group:
        moveGroup(id, beforeId);
        break;
    case SidebarModel::Kind::Project:
        moveProject(id, parentId, beforeId);
        break;
    case SidebarModel::Kind::Task:
        moveTask(id, parentId, beforeId);
        break;
    case SidebarModel::Kind::TabGroup:
        moveTabGroup(id, parentId, beforeId);
        break;
    case SidebarModel::Kind::Item:
        moveItem(id, parentId, beforeId);
        break;
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    }
}

void EntityActions::moveTabGroupTo(const QString &id) { moveTabGroupsTo({id}); }

void EntityActions::moveTabGroupsTo(const QStringList &ids)
{
    // The tasks the tab groups are in; the picker leaves the task out when
    // they all are in one.
    QSet<QString> from;
    for (const QString &id : ids) {
        if (const Task *task = d->model.taskOfTabGroup(id))
            from.insert(task->id);
    }
    if (from.isEmpty())
        return;
    DestinationPicker picker(d->model, DestinationPicker::Mode::Task, {}, d->dialogParent);
    if (from.size() == 1)
        picker.setExcluded(*from.begin());
    QString taskId;
    bool newTabGroup = false;
    // The task chosen may have closed or gone to the trash while the picker was open.
    if (!d->pick(picker, &taskId, &newTabGroup))
        return;
    const Task *to = d->model.task(taskId);
    if (!d->isDestination(to))
        return;
    // Every task is checked once, before any tab group moves.
    std::vector<const Task *> tasks{to};
    for (const QString &id : ids) {
        const Task *source = d->model.taskOfTabGroup(id);
        if (source && std::find(tasks.begin(), tasks.end(), source) == tasks.end())
            tasks.push_back(source);
    }
    if (!d->canChange(tasks))
        return;
    for (const QString &id : ids)
        moveTabGroup(id, taskId, QString());
}

void EntityActions::moveItemTo(const QString &id) { moveItemsTo({id}); }

void EntityActions::moveItemsTo(const QStringList &ids)
{
    // The tab groups the items are in; the picker leaves the tab group out
    // when they all are in one.
    QSet<QString> from;
    for (const QString &id : ids) {
        if (const TabGroup *tabGroup = d->model.tabGroupOfItem(id))
            from.insert(tabGroup->id);
    }
    if (from.isEmpty())
        return;
    DestinationPicker picker(d->model, DestinationPicker::Mode::TabGroup,
                             d->settings.recentDestinations(d->workspaceDir), d->dialogParent);
    if (from.size() == 1)
        picker.setExcluded(*from.begin());
    QString chosenId;
    bool newTabGroup = false;
    if (!d->pick(picker, &chosenId, &newTabGroup))
        return;
    // The destination may have gone, closed or gone to the trash while the
    // picker was open. Every task is checked once, before a new tab group is
    // made and before any item moves.
    const Task *task = newTabGroup ? d->model.task(chosenId) : d->model.taskOfTabGroup(chosenId);
    if (!d->isDestination(task))
        return;
    std::vector<const Task *> tasks{task};
    for (const QString &id : ids) {
        const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
        const Task *source = tabGroup ? d->model.taskOfTabGroup(tabGroup->id) : nullptr;
        if (source && std::find(tasks.begin(), tasks.end(), source) == tasks.end())
            tasks.push_back(source);
    }
    if (!d->canChange(tasks))
        return;
    const QString destination = newTabGroup ? this->newTabGroup(chosenId) : chosenId;
    if (destination.isEmpty() || !d->model.tabGroup(destination))
        return;
    bool moved = false;
    for (const QString &each : ids) {
        if (!d->model.item(each))
            continue;
        moveItem(each, destination, QString());
        // moveItem() may have refused it.
        moved = moved || d->model.tabGroupOfItem(each) == d->model.tabGroup(destination);
    }
    if (moved)
        d->addRecent(destination);
}

// The trash.

void EntityActions::trashProject(const QString &id)
{
    const Project *project = d->model.project(id);
    if (!project || project->isTrashed())
        return;
    Project changed = *project;
    changed.trashedAt = edits::nowUtc();
    d->model.setProject(changed);
}

void EntityActions::trashTask(const QString &id)
{
    const Task *task = d->model.task(id);
    if (!task || task->isTrashed())
        return;
    Task changed = *task;
    changed.trashedAt = edits::nowUtc();
    d->model.setTask(changed);
}

void EntityActions::restoreProject(const QString &id)
{
    const Project *project = d->model.project(id);
    if (!project || !project->isTrashed())
        return;
    Project changed = *project;
    changed.trashedAt.clear();
    d->model.setProject(changed);
}

// The project first, so the task never shows under a project in the trash.
void EntityActions::restoreTask(const QString &id)
{
    const Task *task = d->model.task(id);
    if (!task)
        return;
    restoreProject(task->projectId);
    task = d->model.task(id);
    if (!task || !task->isTrashed())
        return;
    Task changed = *task;
    changed.trashedAt.clear();
    d->model.setTask(changed);
}

int EntityActions::trashedProjectCount() const
{
    const auto projects = d->model.projects();
    return static_cast<int>(
        std::count_if(projects.begin(), projects.end(), [](const Project *p) { return p->isTrashed(); }));
}

int EntityActions::trashedTaskCount() const
{
    const auto tasks = d->model.tasks();
    return static_cast<int>(std::count_if(tasks.begin(), tasks.end(),
                                          [this](const Task *t) { return d->model.taskInTrash(t->id); }));
}

void EntityActions::emptyTrash()
{
    const int projectCount = trashedProjectCount();
    const int taskCount = trashedTaskCount();
    if (projectCount == 0 && taskCount == 0)
        return;
    QString what;
    if (projectCount == 0)
        what = tasksText(taskCount);
    else if (taskCount == 0)
        what = projectsText(projectCount);
    else
        what = tr("%1 and %2").arg(projectsText(projectCount), tasksText(taskCount));
    if (!d->confirm(tr("Permanently delete %1 in the trash?").arg(what)))
        return;

    // The ids first, since each removal changes the model. A project takes
    // its tasks with it.
    QStringList projectIds;
    QStringList taskIds;
    for (const Project *project : d->model.projects()) {
        if (project->isTrashed())
            projectIds << project->id;
    }
    for (const Task *task : d->model.tasks()) {
        if (task->isTrashed() && !projectIds.contains(task->projectId))
            taskIds << task->id;
    }
    for (const QString &id : std::as_const(taskIds))
        d->model.removeTask(id);
    for (const QString &id : std::as_const(projectIds))
        d->model.removeProject(id);
}

// Deleting.

void EntityActions::removeGroup(const QString &id)
{
    const Group *group = d->model.group(id);
    if (!group)
        return;
    const auto projects = d->model.projectsOfGroup(id);
    int taskCount = 0;
    for (const Project *project : projects)
        taskCount += static_cast<int>(d->model.tasksOfProject(project->id).size());
    const int projectCount = static_cast<int>(projects.size());

    QString question;
    if (projectCount == 0)
        question = tr("Delete group %1?").arg(group->name);
    else if (taskCount == 0)
        question = tr("Delete group %1 and its %2?").arg(group->name, projectsText(projectCount));
    else
        question = tr("Delete group %1, its %2 and %3?").arg(group->name, projectsText(projectCount),
                                                             tasksText(taskCount));
    if (d->confirm(question))
        d->model.removeGroup(id);
}

void EntityActions::removeProject(const QString &id)
{
    const Project *project = d->model.project(id);
    if (!project)
        return;
    const int taskCount = static_cast<int>(d->model.tasksOfProject(id).size());
    const QString question = taskCount == 0
        ? tr("Delete project %1?").arg(project->name)
        : tr("Delete project %1 and its %2?").arg(project->name, tasksText(taskCount));
    if (d->confirm(question))
        d->model.removeProject(id);
}

void EntityActions::removeTask(const QString &id)
{
    const Task *task = d->model.task(id);
    if (!task)
        return;
    const int tabGroupCount = static_cast<int>(task->tabGroups.size());
    const QString question = tabGroupCount == 0
        ? tr("Delete task %1?").arg(task->title)
        : tr("Delete task %1 and its %2?")
              .arg(task->title, countText(tabGroupCount, tr("1 tab group"), tr("%1 tab groups")));
    if (d->confirm(question))
        d->model.removeTask(id);
}

void EntityActions::removeGroups(const QStringList &ids)
{
    QStringList existing;
    int projectCount = 0;
    int taskCount = 0;
    for (const QString &id : ids) {
        if (existing.contains(id) || !d->model.group(id))
            continue;
        existing << id;
        for (const Project *project : d->model.projectsOfGroup(id)) {
            ++projectCount;
            taskCount += static_cast<int>(d->model.tasksOfProject(project->id).size());
        }
    }
    if (existing.size() <= 1) {
        if (!existing.isEmpty())
            removeGroup(existing.first());
        return;
    }
    const QString groups = groupsText(static_cast<int>(existing.size()));
    QString question;
    if (projectCount == 0)
        question = tr("Delete %1?").arg(groups);
    else if (taskCount == 0)
        question = tr("Delete %1 and their %2?").arg(groups, projectsText(projectCount));
    else
        question = tr("Delete %1, their %2 and %3?").arg(groups, projectsText(projectCount), tasksText(taskCount));
    if (!d->confirm(question))
        return;
    for (const QString &id : std::as_const(existing))
        d->model.removeGroup(id);
}

void EntityActions::removeProjects(const QStringList &ids)
{
    QStringList existing;
    int taskCount = 0;
    for (const QString &id : ids) {
        if (existing.contains(id) || !d->model.project(id))
            continue;
        existing << id;
        taskCount += static_cast<int>(d->model.tasksOfProject(id).size());
    }
    if (existing.size() <= 1) {
        if (!existing.isEmpty())
            removeProject(existing.first());
        return;
    }
    const QString projects = projectsText(static_cast<int>(existing.size()));
    const QString question = taskCount == 0 ? tr("Delete %1?").arg(projects)
                                            : tr("Delete %1 and their %2?").arg(projects, tasksText(taskCount));
    if (!d->confirm(question))
        return;
    for (const QString &id : std::as_const(existing))
        d->model.removeProject(id);
}

void EntityActions::removeTasks(const QStringList &ids)
{
    QStringList existing;
    int tabGroupCount = 0;
    for (const QString &id : ids) {
        const Task *task = d->model.task(id);
        if (existing.contains(id) || !task)
            continue;
        existing << id;
        tabGroupCount += static_cast<int>(task->tabGroups.size());
    }
    if (existing.size() <= 1) {
        if (!existing.isEmpty())
            removeTask(existing.first());
        return;
    }
    const QString tasks = tasksText(static_cast<int>(existing.size()));
    const QString question = tabGroupCount == 0
        ? tr("Delete %1?").arg(tasks)
        : tr("Delete %1 and their %2?").arg(tasks, tabGroupsText(tabGroupCount));
    if (!d->confirm(question))
        return;
    for (const QString &id : std::as_const(existing))
        d->model.removeTask(id);
}

void EntityActions::removeTabGroup(const QString &id) { removeTabGroups({id}); }

void EntityActions::removeTabGroups(const QStringList &ids)
{
    // The tab groups that exist in a task, each once.
    QStringList existing;
    int itemCount = 0;
    for (const QString &id : ids) {
        const TabGroup *tabGroup = d->model.tabGroup(id);
        if (existing.contains(id) || !tabGroup || !d->model.taskOfTabGroup(id))
            continue;
        existing << id;
        itemCount += static_cast<int>(tabGroup->items.size());
    }
    if (existing.isEmpty())
        return;
    const int count = static_cast<int>(existing.size());
    const QString what = count == 1 ? displaynames::tabGroupName(*d->model.tabGroup(existing.first()))
                                    : tabGroupsText(count);
    if (!d->shiftHeld()) {
        QString question;
        if (count == 1)
            question = itemCount == 0 ? tr("Remove tab group %1?").arg(what)
                                      : tr("Remove tab group %1 and its %2?").arg(what, itemsText(itemCount));
        else
            question = itemCount == 0 ? tr("Remove %1?").arg(what)
                                      : tr("Remove %1 and their %2?").arg(what, itemsText(itemCount));
        if (!d->confirm(question))
            return;
    }
    // Saved first, so Undo brings the items back with their edits.
    if (d->savePending)
        d->savePending();
    // Looked up again: the question and the save let the model change. Each
    // index is taken before any of the tab groups goes.
    Private::Removal removal;
    removal.what = Private::Removal::What::TabGroups;
    for (const QString &id : std::as_const(existing)) {
        const TabGroup *tabGroup = d->model.tabGroup(id);
        const Task *task = d->model.taskOfTabGroup(id);
        if (!tabGroup || !task)
            continue;
        Private::Removal::RemovedTabGroup removed{task->id, -1, *tabGroup};
        for (std::size_t i = 0; i < task->tabGroups.size(); ++i) {
            if (task->tabGroups[i].id == id) {
                removed.index = static_cast<int>(i);
                break;
            }
        }
        removal.tabGroups.push_back(std::move(removed));
    }
    if (removal.tabGroups.empty())
        return;
    for (const auto &removed : removal.tabGroups)
        d->model.removeTabGroup(removed.tabGroup.id);
    const QString text = removal.tabGroups.size() == 1
        ? tr("Removed '%1'.").arg(displaynames::tabGroupName(removal.tabGroups.front().tabGroup))
        : tr("Removed %1.").arg(tabGroupsText(static_cast<int>(removal.tabGroups.size())));
    d->offerUndo(std::move(removal), text);
}

void EntityActions::removeItem(const QString &id) { removeItems({id}); }

void EntityActions::removeItems(const QStringList &ids)
{
    // The items that exist, each once.
    QStringList existing;
    for (const QString &id : ids) {
        if (!existing.contains(id) && d->model.item(id) && d->model.tabGroupOfItem(id))
            existing << id;
    }
    if (existing.isEmpty())
        return;
    const QString title = d->itemTitle(*d->model.item(existing.first()));
    const int count = static_cast<int>(existing.size());
    const QString question = count == 1 ? tr("Remove %1?").arg(title)
                                        : tr("Remove %1?").arg(countText(count, tr("1 item"), tr("%1 items")));
    if (!d->shiftHeld() && !d->confirm(question))
        return;
    // Saved first, so Undo brings the items back with their edits.
    if (d->savePending)
        d->savePending();
    // Looked up again: the question and the save let the model change.
    Private::Removal removal;
    removal.what = Private::Removal::What::Items;
    for (const QString &id : std::as_const(existing)) {
        const Item *item = d->model.item(id);
        const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
        if (!item || !tabGroup)
            continue;
        Private::Removal::RemovedItem removed{tabGroup->id, -1, *item};
        for (std::size_t i = 0; i < tabGroup->items.size(); ++i) {
            if (tabGroup->items[i].id == id) {
                removed.index = static_cast<int>(i);
                break;
            }
        }
        removal.items.push_back(std::move(removed));
    }
    if (removal.items.empty())
        return;
    for (const auto &removed : removal.items)
        d->model.removeItem(removed.item.id);
    const QString text = removal.items.size() == 1
        ? tr("Removed '%1'.").arg(d->itemTitle(removal.items.front().item))
        : tr("Removed %1.").arg(countText(static_cast<int>(removal.items.size()), tr("1 item"), tr("%1 items")));
    d->offerUndo(std::move(removal), text);
}

void EntityActions::removeRow(SidebarModel::Kind kind, const QString &id)
{
    switch (kind) {
    case SidebarModel::Kind::Group:
        removeGroup(id);
        break;
    case SidebarModel::Kind::Project:
        if (d->shiftHeld())
            removeProject(id);
        else
            trashProject(id);
        break;
    case SidebarModel::Kind::Task:
        if (d->shiftHeld())
            removeTask(id);
        else
            trashTask(id);
        break;
    case SidebarModel::Kind::TabGroup:
        removeTabGroup(id);
        break;
    case SidebarModel::Kind::Item:
        removeItem(id);
        break;
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    }
}

void EntityActions::removeRows(SidebarModel::Kind kind, const QStringList &ids)
{
    if (ids.size() == 1) {
        removeRow(kind, ids.first());
        return;
    }
    switch (kind) {
    case SidebarModel::Kind::Group:
        removeGroups(ids);
        break;
    case SidebarModel::Kind::Project:
        if (d->shiftHeld()) {
            removeProjects(ids);
        } else {
            for (const QString &id : ids)
                trashProject(id);
        }
        break;
    case SidebarModel::Kind::Task:
        if (d->shiftHeld()) {
            removeTasks(ids);
        } else {
            for (const QString &id : ids)
                trashTask(id);
        }
        break;
    case SidebarModel::Kind::TabGroup:
        removeTabGroups(ids);
        break;
    case SidebarModel::Kind::Item:
        removeItems(ids);
        break;
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    }
}

// The Inbox.

void EntityActions::fileEntries(const QStringList &entryIds, const QString &tabGroupId, const QString &beforeId)
{
    const TabGroup *tabGroup = d->model.tabGroup(tabGroupId);
    const Task *task = d->model.taskOfTabGroup(tabGroupId);
    const std::vector<const InboxEntry *> list = d->entries(entryIds);
    if (!tabGroup || !task || list.empty() || !d->canChange({task}, list))
        return;
    int index = -1;
    for (std::size_t i = 0; i < tabGroup->items.size(); ++i) {
        if (tabGroup->items[i].id == beforeId) {
            index = static_cast<int>(i);
            break;
        }
    }
    Task changed = *task;
    for (const Item &item : d->itemsOf(list)) {
        changed = edits::insertItem(std::move(changed), tabGroupId, item, index);
        if (index >= 0)
            ++index;
    }
    // The task first, so its file is written before the entries' files are
    // deleted.
    d->model.setTask(changed);
    d->removeEntries(list);
    d->addRecent(tabGroupId);
}

void EntityActions::fileEntriesTo(const QStringList &entryIds)
{
    const std::vector<const InboxEntry *> list = d->entries(entryIds);
    if (list.empty())
        return;
    const QString suggested = edits::suggestedName(list);
    DestinationPicker picker(d->model, DestinationPicker::Mode::TabGroup,
                             d->settings.recentDestinations(d->workspaceDir), d->dialogParent);
    QString chosenId;
    bool newTabGroup = false;
    if (!d->pick(picker, &chosenId, &newTabGroup))
        return;
    // The destination may have gone, closed or gone to the trash while the
    // picker was open. The files are checked before a new tab group is made.
    const Task *task = newTabGroup ? d->model.task(chosenId) : d->model.taskOfTabGroup(chosenId);
    if (!d->isDestination(task) || !d->canChange({task}, d->entries(entryIds)))
        return;
    // A new tab group is offered the entries' suggested name.
    const QString destination = newTabGroup ? d->newTabGroup(chosenId, suggested) : chosenId;
    if (!destination.isEmpty())
        fileEntries(entryIds, destination);
}

QString EntityActions::newTabGroupFromEntries(const QStringList &entryIds)
{
    if (d->entries(entryIds).empty())
        return {};
    DestinationPicker picker(d->model, DestinationPicker::Mode::Task, {}, d->dialogParent);
    QString taskId;
    bool newTabGroup = false;
    if (!d->pick(picker, &taskId, &newTabGroup) || !d->isDestination(d->model.task(taskId))
        || !d->canChange({d->model.task(taskId)}, d->entries(entryIds)))
        return {};
    TabGroupDialog dialog(edits::newTabGroup(edits::suggestedName(d->entries(entryIds))), d->model.profiles(),
                          tabGroupInherited(d->model, taskId), d->dialogParent);
    if (!d->exec(dialog))
        return {};
    // Looked up again: the dialogs let the model change.
    const Task *task = d->model.task(taskId);
    const std::vector<const InboxEntry *> list = d->entries(entryIds);
    if (!d->isDestination(task) || list.empty() || !d->canChange({task}, list))
        return {};
    TabGroup tabGroup = dialog.value();
    tabGroup.items = d->itemsOf(list);
    d->model.setTask(edits::insertTabGroup(*task, tabGroup, -1));
    d->removeEntries(list);
    d->addRecent(tabGroup.id);
    emit created(SidebarModel::Kind::TabGroup, tabGroup.id);
    return tabGroup.id;
}

void EntityActions::removeEntries(const QStringList &entryIds)
{
    const std::vector<const InboxEntry *> list = d->entries(entryIds);
    if (list.empty())
        return;
    Private::Removal removal;
    removal.what = Private::Removal::What::Entries;
    for (const InboxEntry *entry : list)
        removal.entries.push_back(*entry);
    const QString text = list.size() == 1
        ? tr("Removed '%1'.").arg(d->itemTitle(list.front()->item))
        : tr("Removed %1 entries.").arg(static_cast<int>(list.size()));
    d->removeEntries(list);
    d->offerUndo(std::move(removal), text);
}

void EntityActions::undo()
{
    using What = Private::Removal::What;
    const Private::Removal removal = std::exchange(d->removal, Private::Removal());
    switch (removal.what) {
    case What::None:
        break;
    case What::TabGroups: {
        // As for items below: each index was taken before any went, so they
        // go back the lowest first.
        std::vector<Private::Removal::RemovedTabGroup> tabGroups = removal.tabGroups;
        std::stable_sort(tabGroups.begin(), tabGroups.end(),
                         [](const auto &a, const auto &b) { return a.index < b.index; });
        for (const auto &removed : tabGroups) {
            const Task *task = d->model.task(removed.taskId);
            if (task && !d->model.tabGroup(removed.tabGroup.id))
                d->model.setTask(edits::insertTabGroup(*task, removed.tabGroup, removed.index));
        }
        break;
    }
    case What::Items: {
        // Each index was taken before any of the items went, so they go
        // back in the order of their indices, the lowest first.
        std::vector<Private::Removal::RemovedItem> items = removal.items;
        std::stable_sort(items.begin(), items.end(),
                         [](const auto &a, const auto &b) { return a.index < b.index; });
        for (const auto &removed : items) {
            const Task *task = d->model.taskOfTabGroup(removed.tabGroupId);
            if (task && !d->model.item(removed.item.id))
                d->model.setTask(edits::insertItem(*task, removed.tabGroupId, removed.item, removed.index));
        }
        break;
    }
    case What::Entries:
        for (const InboxEntry &entry : removal.entries) {
            if (!d->model.inboxEntry(entry.id))
                d->model.setInboxEntry(entry);
        }
        break;
    }
}

// Menus.

namespace {

// The State submenu of one task or several. A state is checked when every
// task is in it.
void addStateMenu(QMenu *menu, EntityActions *actions, const Model &model, const QStringList &taskIds)
{
    std::optional<TaskState> shared;
    bool same = true;
    for (const QString &id : taskIds) {
        const Task *task = model.task(id);
        if (!task)
            continue;
        if (shared && *shared != task->state)
            same = false;
        shared = task->state;
    }
    QMenu *sub = menu->addMenu(EntityActions::tr("State"));
    auto *group = new QActionGroup(sub);
    for (TaskState state : {TaskState::Active, TaskState::Done, TaskState::Archived}) {
        QAction *action = sub->addAction(stateName(state), actions, [actions, taskIds, state] {
            for (const QString &id : taskIds)
                actions->setState(id, state);
        });
        action->setCheckable(true);
        action->setChecked(same && shared == state);
        group->addAction(action);
    }
}

} // namespace

void EntityActions::fillMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id)
{
    if (!menu)
        return;
    const Model &model = d->model;
    switch (kind) {
    case SidebarModel::Kind::Inbox:
        menu->addAction(tr("Open"), this, [this] { emit openInboxRequested(); });
        break;
    case SidebarModel::Kind::Trash:
        break;
    case SidebarModel::Kind::Group:
        if (!model.group(id))
            return;
        menu->addAction(tr("New Project…"), this, [this, id] { newProject(id); });
        menu->addSeparator();
        menu->addAction(tr("Edit Group…"), this, [this, id] { editGroup(id); });
        menu->addSeparator();
        menu->addAction(tr("Delete Group…"), this, [this, id] { removeGroup(id); });
        break;
    case SidebarModel::Kind::Project: {
        const Project *project = model.project(id);
        if (!project)
            return;
        menu->addAction(tr("New Task…"), this, [this, id] { newTask(id); });
        menu->addSeparator();
        menu->addAction(tr("Edit Project…"), this, [this, id] { editProject(id); });
        QMenu *groups = menu->addMenu(tr("Move to Group"));
        for (const Group *group : sorting::sortedGroups(model.groups())) {
            if (group->id == project->groupId)
                continue;
            const QString groupId = group->id;
            groups->addAction(group->name, this, [this, id, groupId] { moveProject(id, groupId, QString()); });
        }
        groups->menuAction()->setEnabled(!groups->isEmpty());
        menu->addSeparator();
        // Shift held when the command runs deletes for good, after a confirmation.
        menu->addAction(tr("Delete Project…"), this, [this, id] { removeRow(SidebarModel::Kind::Project, id); });
        break;
    }
    case SidebarModel::Kind::Task: {
        const Task *task = model.task(id);
        if (!task)
            return;
        menu->addAction(tr("New Tab Group…"), this, [this, id] { newTabGroup(id); });
        menu->addSeparator();
        menu->addAction(tr("Collapse Other Tasks"), this, [this, id] { emit collapseOtherTasksRequested(id); });
        menu->addAction(tr("Expand Tab Groups"), this, [this, id] { emit tabGroupsExpansionRequested(id, true); })
            ->setEnabled(!task->tabGroups.empty());
        menu->addAction(tr("Collapse Tab Groups"), this, [this, id] { emit tabGroupsExpansionRequested(id, false); })
            ->setEnabled(!task->tabGroups.empty());
        menu->addSeparator();
        menu->addAction(tr("Edit Task…"), this, [this, id] { editTask(id); });
        addStateMenu(menu, this, model, {id});
        menu->addSeparator();
        menu->addAction(tr("Delete Task…"), this, [this, id] { removeRow(SidebarModel::Kind::Task, id); });
        break;
    }
    case SidebarModel::Kind::TabGroup:
        if (!model.tabGroup(id))
            return;
        menu->addAction(tr("Open"), this, [this, id] { emit openTabGroupRequested(id, QString()); });
        if (d->opener)
            menu->addAction(d->opener->actionText(), this, [this, id] { openInBrowser(id); });
        menu->addAction(tr("Copy All Addresses"), this, [this, id] { copyAllAddresses(id); });
        menu->addSeparator();
        menu->addAction(tr("New Web Page…"), this, [this, id] { newItem(id, webKind); });
        menu->addAction(tr("New Markdown Note"), this, [this, id] { newItem(id, markdownKind); });
        menu->addSeparator();
        menu->addAction(tr("Edit Tab Group…"), this, [this, id] { editTabGroup(id); });
        menu->addAction(tr("Move to Task…"), this, [this, id] { moveTabGroupTo(id); });
        menu->addSeparator();
        menu->addAction(tr("Remove Tab Group…"), this, [this, id] { removeTabGroup(id); });
        break;
    case SidebarModel::Kind::Item: {
        const TabGroup *tabGroup = model.tabGroupOfItem(id);
        if (!tabGroup)
            return;
        const QString tabGroupId = tabGroup->id;
        menu->addAction(tr("Open"), this, [this, tabGroupId, id] { emit openTabGroupRequested(tabGroupId, id); });
        menu->addSeparator();
        addItemPageActions(menu, {id});
        menu->addSeparator();
        menu->addAction(tr("Edit Item…"), this, [this, id] { editItem(id); });
        menu->addAction(tr("Move to…"), this, [this, id] { moveItemTo(id); });
        menu->addSeparator();
        menu->addAction(tr("Remove Item…"), this, [this, id] { removeItem(id); });
        break;
    }
    }
}

void EntityActions::addItemPageActions(QMenu *menu, const QStringList &ids)
{
    // Reload, Back to Saved while a page is away from its saved address,
    // and Rename to Page Title while a page's title differs, as in the
    // tab's menu.
    const QList<ItemView *> views = d->itemViews(ids);
    const bool heavy = std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isHeavy(); });
    if (heavy) {
        const bool away =
            std::any_of(views.begin(), views.end(), [](ItemView *view) { return view->isAwayFromSaved(); });
        menu->addAction(tr("Reload"), this, [this, ids] { reloadItems(ids); });
        menu->addAction(tr("Back to Saved"), this, [this, ids] { backToSavedItems(ids); })->setEnabled(away);
        const QHash<QString, QString> titles = pageTitles(ids);
        menu->addAction(ids.size() == 1 ? tr("Rename to Page Title") : tr("Rename to Page Titles"), this,
                        [this, titles] { renameToPageTitles(titles); })
            ->setEnabled(!titles.isEmpty());
        menu->addSeparator();
    }
    const bool hasAddress = !d->itemAddresses(ids).isEmpty();
    menu->addAction(ids.size() == 1 ? tr("Copy Address") : tr("Copy Addresses"), this,
                    [this, ids] { copyItemAddresses(ids); })
        ->setEnabled(hasAddress);
    if (d->opener)
        menu->addAction(d->opener->actionText(), this, [this, ids] { openItemsInBrowser(ids); })
            ->setEnabled(hasAddress);
}

void EntityActions::fillRowsMenu(QMenu *menu, SidebarModel::Kind kind, const QStringList &ids)
{
    if (!menu || ids.isEmpty())
        return;
    if (ids.size() == 1) {
        fillMenu(menu, kind, ids.first());
        return;
    }
    const Model &model = d->model;
    const int count = static_cast<int>(ids.size());
    switch (kind) {
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    case SidebarModel::Kind::Group:
        menu->addAction(tr("Delete %1 Groups…").arg(count), this, [this, ids] { removeGroups(ids); });
        break;
    case SidebarModel::Kind::Project: {
        // The groups that some of the projects are not in already.
        QSet<QString> in;
        for (const QString &id : ids) {
            if (const Project *project = model.project(id))
                in.insert(project->groupId);
        }
        QMenu *groups = menu->addMenu(tr("Move to Group"));
        for (const Group *group : sorting::sortedGroups(model.groups())) {
            if (in.size() == 1 && in.contains(group->id))
                continue;
            const QString groupId = group->id;
            groups->addAction(group->name, this, [this, ids, groupId] {
                for (const QString &id : ids)
                    moveProject(id, groupId, QString());
            });
        }
        groups->menuAction()->setEnabled(!groups->isEmpty());
        menu->addSeparator();
        // Shift held when the command runs deletes for good, after a confirmation.
        menu->addAction(tr("Delete %1 Projects…").arg(count), this,
                        [this, ids] { removeRows(SidebarModel::Kind::Project, ids); });
        break;
    }
    case SidebarModel::Kind::Task:
        addStateMenu(menu, this, model, ids);
        menu->addSeparator();
        menu->addAction(tr("Delete %1 Tasks…").arg(count), this,
                        [this, ids] { removeRows(SidebarModel::Kind::Task, ids); });
        break;
    case SidebarModel::Kind::TabGroup:
        if (d->opener) {
            menu->addAction(d->opener->actionText(), this, [this, ids] {
                for (const QString &id : ids)
                    openInBrowser(id);
            });
        }
        menu->addAction(tr("Copy All Addresses"), this, [this, ids] { copyAllAddressesOf(ids); });
        menu->addSeparator();
        menu->addAction(tr("Move to Task…"), this, [this, ids] { moveTabGroupsTo(ids); });
        menu->addSeparator();
        menu->addAction(tr("Remove %1 Tab Groups…").arg(count), this, [this, ids] { removeTabGroups(ids); });
        break;
    case SidebarModel::Kind::Item:
        addItemPageActions(menu, ids);
        menu->addSeparator();
        menu->addAction(tr("Move to…"), this, [this, ids] { moveItemsTo(ids); });
        menu->addSeparator();
        menu->addAction(tr("Remove %1 Items…").arg(count), this, [this, ids] { removeItems(ids); });
        break;
    }
}

void EntityActions::fillTrashMenu(QMenu *menu, SidebarModel::Kind kind, const QString &id)
{
    if (!menu)
        return;
    if (kind == SidebarModel::Kind::Project && d->model.project(id)) {
        menu->addAction(tr("Restore"), this, [this, id] { restoreProject(id); });
        menu->addSeparator();
        menu->addAction(tr("Delete Permanently…"), this, [this, id] { removeProject(id); });
    } else if (kind == SidebarModel::Kind::Task && d->model.task(id)) {
        menu->addAction(tr("Restore"), this, [this, id] { restoreTask(id); });
        menu->addSeparator();
        menu->addAction(tr("Delete Permanently…"), this, [this, id] { removeTask(id); });
    }
}

void EntityActions::fillAddMenu(QMenu *menu, SidebarModel::Kind selectedKind, const QString &selectedId)
{
    if (!menu)
        return;
    const Model &model = d->model;
    // The group, project and task at or above the selected row.
    const Task *task = nullptr;
    const Project *project = nullptr;
    const Group *group = nullptr;
    switch (selectedKind) {
    case SidebarModel::Kind::Item:
        if (const TabGroup *tabGroup = model.tabGroupOfItem(selectedId))
            task = model.taskOfTabGroup(tabGroup->id);
        break;
    case SidebarModel::Kind::TabGroup:
        task = model.taskOfTabGroup(selectedId);
        break;
    case SidebarModel::Kind::Task:
        task = model.task(selectedId);
        break;
    case SidebarModel::Kind::Project:
        project = model.project(selectedId);
        break;
    case SidebarModel::Kind::Group:
        group = model.group(selectedId);
        break;
    case SidebarModel::Kind::Inbox:
    case SidebarModel::Kind::Trash:
        break;
    }
    if (task)
        project = model.project(task->projectId);
    if (project)
        group = model.group(project->groupId);

    const QString groupId = group ? group->id : QString();
    const QString projectId = project ? project->id : QString();
    const QString taskId = task ? task->id : QString();
    menu->addAction(tr("New Group…"), this, [this] { newGroup(); });
    menu->addAction(tr("New Project…"), this, [this, groupId] { newProject(groupId); })->setEnabled(group != nullptr);
    menu->addAction(tr("New Task…"), this, [this, projectId] { newTask(projectId); })->setEnabled(project != nullptr);
    menu->addAction(tr("New Tab Group…"), this, [this, taskId] { newTabGroup(taskId); })->setEnabled(task != nullptr);
}

void EntityActions::setBrowserOpener(BrowserOpener *opener) { d->opener = opener; }

void EntityActions::setItemIcons(ItemIcons *icons) { d->itemIcons = icons; }

void EntityActions::setItemViews(std::function<ItemView *(const QString &itemId)> viewOf)
{
    d->itemView = std::move(viewOf);
}

// The tabs of an open tab group.

QString EntityActions::addItem(const QString &tabGroupId, Item item, const QString &beforeId)
{
    const TabGroup *tabGroup = d->model.tabGroup(tabGroupId);
    const Task *task = d->model.taskOfTabGroup(tabGroupId);
    if (!tabGroup || !task)
        return {};
    if (item.id.isEmpty())
        item.id = edits::newId();
    if (d->model.item(item.id) || !d->canChange({task}))
        return {};
    if (item.addedAt.isEmpty())
        item.addedAt = edits::nowUtc();
    d->model.setTask(edits::insertItem(*task, tabGroupId, item, d->indexOfItem(*tabGroup, beforeId)));
    return item.id;
}

// The title given is the page's own, as Keep passes it, so the item follows
// the page's title in both cases.
QString EntityActions::addPage(const QString &tabGroupId, const QUrl &url, const QString &title,
                               const QString &beforeId, const QString &id)
{
    const ItemKind *kind = d->kindFor(url);
    if (!kind)
        return {};
    const QJsonObject config = kind->configFromUrl(url);
    Item item = edits::newItem(kind->id(), title.isEmpty() ? kind->defaultTitle(config) : title, config);
    item.titleFromPage = true;
    if (!id.isEmpty())
        item.id = id;
    return addItem(tabGroupId, item, beforeId);
}

QStringList EntityActions::addPagesTo(const QList<QUrl> &urls, const QString &preferredTabGroupId)
{
    QList<QUrl> accepted;
    for (const QUrl &url : urls) {
        if (d->kindFor(url))
            accepted << url;
    }
    if (accepted.isEmpty())
        return {};
    DestinationPicker picker(d->model, DestinationPicker::Mode::TabGroup,
                             d->settings.recentDestinations(d->workspaceDir), d->dialogParent);
    picker.setWindowTitle(tr("Add to"));
    if (!preferredTabGroupId.isEmpty())
        picker.choose(preferredTabGroupId);
    QString chosenId;
    bool newTabGroup = false;
    if (!d->pick(picker, &chosenId, &newTabGroup))
        return {};
    // The destination may have gone, closed or gone to the trash while the
    // picker was open. The file is checked before a new tab group is made.
    const Task *task = newTabGroup ? d->model.task(chosenId) : d->model.taskOfTabGroup(chosenId);
    if (!d->isDestination(task) || !d->canChange({task}))
        return {};
    const QString tabGroupId = newTabGroup ? d->newTabGroup(chosenId, QString()) : chosenId;
    if (tabGroupId.isEmpty())
        return {};
    QStringList added;
    for (const QUrl &url : std::as_const(accepted)) {
        const QString id = addPage(tabGroupId, url);
        if (!id.isEmpty())
            added << id;
    }
    if (!added.isEmpty())
        d->addRecent(tabGroupId);
    return added;
}

QString EntityActions::addBlankPage(const QString &tabGroupId, const QString &beforeId)
{
    const ItemKind *kind = d->kinds.find(webKind);
    if (!kind)
        return {};
    Item item = edits::newItem(webKind, tr("New Page"), kind->newConfig());
    item.titleFromPage = true;
    return addItem(tabGroupId, item, beforeId);
}

QString EntityActions::duplicateItem(const QString &id)
{
    const Item *item = d->model.item(id);
    const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
    if (!item || !tabGroup)
        return {};
    // Right after the item: before the one that follows it.
    QString beforeId;
    for (std::size_t i = 0; i + 1 < tabGroup->items.size(); ++i) {
        if (tabGroup->items[i].id == id) {
            beforeId = tabGroup->items[i + 1].id;
            break;
        }
    }
    Item copy = *item;
    copy.id = edits::newId();
    copy.addedAt = edits::nowUtc();
    return addItem(tabGroup->id, copy, beforeId);
}

void EntityActions::setItemConfig(const QString &id, const QJsonObject &config)
{
    const Item *item = d->model.item(id);
    const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
    if (!item || !tabGroup || item->config == config || !d->canChange({d->model.taskOfTabGroup(tabGroup->id)}))
        return;
    Item changed = *item;
    changed.config = config;
    d->model.setItem(tabGroup->id, changed);
}

// Pages report their titles on their own, so a task file that cannot be
// changed keeps the title without telling the user each time.
void EntityActions::setTitleFromPage(const QString &id, const QString &title)
{
    const Item *item = d->model.item(id);
    const TabGroup *tabGroup = d->model.tabGroupOfItem(id);
    if (!item || !tabGroup || !item->titleFromPage || title.isEmpty() || item->title == title)
        return;
    const Task *task = d->model.taskOfTabGroup(tabGroup->id);
    if (d->store && task && !d->store->canChange(store::taskPath(task->id)))
        return;
    Item changed = *item;
    changed.title = title;
    d->model.setItem(tabGroup->id, changed);
}

void EntityActions::renameToPageTitles(const QHash<QString, QString> &titles)
{
    std::vector<std::pair<QString, Item>> changes;
    std::vector<const Task *> tasks;
    for (auto it = titles.begin(); it != titles.end(); ++it) {
        const Item *item = d->model.item(it.key());
        const TabGroup *tabGroup = d->model.tabGroupOfItem(it.key());
        if (!item || !tabGroup || it.value().isEmpty() || item->title == it.value())
            continue;
        Item changed = *item;
        changed.title = it.value();
        changes.emplace_back(tabGroup->id, changed);
        tasks.push_back(d->model.taskOfTabGroup(tabGroup->id));
    }
    if (changes.empty() || !d->canChange(tasks))
        return;
    for (const auto &[tabGroupId, item] : changes)
        d->model.setItem(tabGroupId, item);
}

QHash<QString, QString> EntityActions::pageTitles(const QStringList &ids) const
{
    QHash<QString, QString> titles;
    if (!d->itemView)
        return titles;
    for (const QString &id : ids) {
        const Item *item = d->model.item(id);
        const ItemView *view = item ? d->itemView(id) : nullptr;
        const QString title = view ? view->pageTitle() : QString();
        if (!title.isEmpty() && title != item->title)
            titles.insert(id, title);
    }
    return titles;
}

void EntityActions::openInBrowser(const QString &tabGroupId)
{
    const TabGroup *tabGroup = d->model.tabGroup(tabGroupId);
    if (!d->opener || !tabGroup)
        return;
    d->opener->open(d->addresses(*tabGroup), displaynames::tabGroupName(*tabGroup), tabGroup->colour);
}

void EntityActions::copyAllAddresses(const QString &tabGroupId) { copyAllAddressesOf({tabGroupId}); }

void EntityActions::copyAllAddressesOf(const QStringList &tabGroupIds)
{
    QStringList lines;
    for (const QString &id : tabGroupIds) {
        if (const TabGroup *tabGroup = d->model.tabGroup(id)) {
            for (const QUrl &url : d->addresses(*tabGroup))
                lines << url.toString();
        }
    }
    if (!lines.isEmpty())
        QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

void EntityActions::reloadItems(const QStringList &ids)
{
    for (ItemView *view : d->itemViews(ids))
        view->reload();
}

void EntityActions::backToSavedItems(const QStringList &ids)
{
    for (ItemView *view : d->itemViews(ids))
        view->backToSaved();
}

void EntityActions::copyItemAddresses(const QStringList &ids)
{
    QStringList lines;
    for (const QUrl &url : d->itemAddresses(ids))
        lines << url.toString();
    if (!lines.isEmpty())
        QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
}

void EntityActions::openItemsInBrowser(const QStringList &ids)
{
    const QList<QUrl> urls = d->itemAddresses(ids);
    if (d->opener && !urls.isEmpty())
        d->opener->open(urls);
}

} // namespace mirantepages
