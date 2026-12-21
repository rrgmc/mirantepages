#include "ui/ItemShortcuts.h"

#include "core/Model.h"
#include "core/Sorting.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"

#include <QCollator>
#include <QCoreApplication>
#include <QSet>
#include <QShortcut>
#include <QWidget>

#include <algorithm>

namespace mirantepages {

namespace itemshortcuts {

namespace {

const char *const kItemShortcutName = "itemShortcut";

QString tr(const char *text) { return QCoreApplication::translate("ItemShortcuts", text); }

// Calls visit(group, project, task, tabGroup, item, keys) for every item with
// keys, in the sidebar's order, skipping what is in the trash.
template <typename Visit>
void forEachItemWithKeys(const Model &model, Visit visit)
{
    for (const Group *group : sorting::sortedGroups(model.groups())) {
        for (const Project *project : sorting::sortedProjects(model.projectsOfGroup(group->id))) {
            for (const Task *task : sorting::sortedTasks(model.tasksOfProject(project->id), true)) {
                for (const TabGroup &tabGroup : task->tabGroups) {
                    for (const Item &item : tabGroup.items) {
                        if (item.shortcut.isEmpty())
                            continue;
                        const QKeySequence keys = keysOf(item);
                        if (!keys.isEmpty())
                            visit(*group, *project, *task, tabGroup, item, keys);
                    }
                }
            }
        }
    }
}

// The standard keys that pages and text fields use, whose keys an item
// cannot take.
const QList<QKeySequence::StandardKey> &standardKeys()
{
    static const QList<QKeySequence::StandardKey> keys{
        QKeySequence::Copy,       QKeySequence::Cut,         QKeySequence::Paste,      QKeySequence::Undo,
        QKeySequence::Redo,       QKeySequence::SelectAll,   QKeySequence::Find,       QKeySequence::FindNext,
        QKeySequence::FindPrevious, QKeySequence::Replace,   QKeySequence::Save,       QKeySequence::SaveAs,
        QKeySequence::Print,      QKeySequence::Open,        QKeySequence::New,        QKeySequence::Close,
        QKeySequence::Quit,       QKeySequence::Refresh,     QKeySequence::Back,       QKeySequence::Forward,
        QKeySequence::ZoomIn,     QKeySequence::ZoomOut,     QKeySequence::AddTab,     QKeySequence::NextChild,
        QKeySequence::PreviousChild, QKeySequence::Bold,     QKeySequence::Italic,     QKeySequence::Underline,
        QKeySequence::Preferences, QKeySequence::HelpContents, QKeySequence::Deselect, QKeySequence::DeleteStartOfWord,
        QKeySequence::DeleteEndOfWord, QKeySequence::MoveToStartOfDocument, QKeySequence::MoveToEndOfDocument,
        QKeySequence::MoveToNextWord, QKeySequence::MoveToPreviousWord, QKeySequence::SelectNextWord,
        QKeySequence::SelectPreviousWord, QKeySequence::SelectStartOfDocument, QKeySequence::SelectEndOfDocument,
        QKeySequence::FullScreen,
    };
    return keys;
}

bool isFunctionKey(int key) { return key >= Qt::Key_F1 && key <= Qt::Key_F35; }

} // namespace

QKeySequence keysOf(const Item &item)
{
    if (item.shortcut.isEmpty())
        return {};
    const QKeySequence keys = QKeySequence::fromString(item.shortcut, QKeySequence::PortableText);
    if (keys.count() != 1 || keys[0].key() == Qt::Key_unknown)
        return {};
    return keys;
}

QString stored(const QKeySequence &keys) { return keys.isEmpty() ? QString() : keys.toString(QKeySequence::PortableText); }

QString shown(const QKeySequence &keys) { return keys.toString(QKeySequence::NativeText); }

QString refusal(const QKeySequence &keys)
{
    if (keys.count() != 1)
        return tr("Press one key combination.");
    const QKeyCombination combination = keys[0];
    const Qt::KeyboardModifiers held = combination.keyboardModifiers();
    const int key = int(combination.key());
    if (key == Qt::Key_unknown || key == 0)
        return tr("Press one key combination.");
    if (!(held & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) && !isFunctionKey(key))
        return tr("Hold a modifier key, other than Shift, with the key, so typing in a page does not open the item.");
    for (QKeySequence::StandardKey standard : standardKeys()) {
        if (QKeySequence::keyBindings(standard).contains(keys))
            return tr("%1 is a standard key of the system.").arg(shown(keys));
    }
    return {};
}

std::vector<Entry> entries(const Model &model, const KindRegistry &kinds)
{
    const QString separator = QCoreApplication::translate("Favorites", " › ");
    std::vector<Entry> list;
    QHash<QString, int> uses;   // by portable text
    forEachItemWithKeys(model, [&](const Group &group, const Project &project, const Task &task,
                                   const TabGroup &tabGroup, const Item &item, const QKeySequence &keys) {
        Entry entry;
        entry.itemId = item.id;
        entry.tabGroupId = tabGroup.id;
        entry.keys = keys;
        entry.title = displaynames::itemTitle(item, kinds.find(item.kind));
        entry.where = QStringList{group.name, project.name, task.title, displaynames::tabGroupName(tabGroup)}
                          .join(separator);
        entry.closed = task.isClosed();
        ++uses[stored(keys)];
        list.push_back(std::move(entry));
    });
    for (Entry &entry : list)
        entry.shared = uses.value(stored(entry.keys)) > 1;
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(list.begin(), list.end(), [&collator](const Entry &a, const Entry &b) {
        return collator.compare(shown(a.keys), shown(b.keys)) < 0;
    });
    return list;
}

QList<QKeySequence> allKeys(const Model &model)
{
    QList<QKeySequence> list;
    forEachItemWithKeys(model, [&](const Group &, const Project &, const Task &, const TabGroup &, const Item &,
                                   const QKeySequence &keys) {
        if (!list.contains(keys))
            list.append(keys);
    });
    return list;
}

QStringList itemsWith(const Model &model, const QKeySequence &keys)
{
    QStringList ids;
    if (keys.isEmpty())
        return ids;
    forEachItemWithKeys(model, [&](const Group &, const Project &, const Task &, const TabGroup &, const Item &item,
                                   const QKeySequence &itemKeys) {
        if (itemKeys == keys)
            ids.append(item.id);
    });
    return ids;
}

} // namespace itemshortcuts

ItemShortcutKeys::ItemShortcutKeys(const Model &model, QWidget *window)
    : QObject(window), model(model), window(window)
{
    const auto refill = [this] { follow(); };
    connect(&model, &Model::modelReset, this, refill);
    connect(&model, &Model::groupAdded, this, refill);
    connect(&model, &Model::groupRemoved, this, refill);
    connect(&model, &Model::projectAdded, this, refill);
    connect(&model, &Model::projectChanged, this, refill);
    connect(&model, &Model::projectRemoved, this, refill);
    connect(&model, &Model::taskAdded, this, refill);
    connect(&model, &Model::taskChanged, this, refill);
    connect(&model, &Model::taskRemoved, this, refill);
    refresh();
}

ItemShortcutKeys::~ItemShortcutKeys() = default;

void ItemShortcutKeys::setAppUses(std::function<bool(const QKeySequence &)> uses)
{
    appUses = std::move(uses);
    refresh();
}

QList<QKeySequence> ItemShortcutKeys::keys() const
{
    QList<QKeySequence> list;
    for (const QShortcut *shortcut : shortcuts)
        list.append(shortcut->key());
    return list;
}

bool ItemShortcutKeys::press(const QKeySequence &keys)
{
    const QStringList ids = itemshortcuts::itemsWith(model, keys);
    if (ids.isEmpty())
        return false;
    const TabGroup *tabGroup = model.tabGroupOfItem(ids.first());
    if (!tabGroup)
        return false;
    emit openRequested(tabGroup->id, ids.first());
    return true;
}

bool ItemShortcutKeys::isItemShortcut(const QObject *object)
{
    return object && object->objectName() == QLatin1String(itemshortcuts::kItemShortcutName);
}

// Most changes of a task, such as a page's title, change no keys, and asking
// the window which keys it uses walks all its children.
void ItemShortcutKeys::follow()
{
    if (itemshortcuts::allKeys(model) != itemKeys)
        refresh();
}

// One shortcut per distinct keys, made and deleted as items gain and lose
// them; the item is looked up when the keys are pressed.
void ItemShortcutKeys::refresh()
{
    itemKeys = itemshortcuts::allKeys(model);
    QSet<QString> wanted;
    for (const QKeySequence &keys : std::as_const(itemKeys)) {
        if (appUses && appUses(keys))
            continue;
        wanted.insert(itemshortcuts::stored(keys));
    }
    for (auto it = shortcuts.begin(); it != shortcuts.end();) {
        if (wanted.contains(it.key())) {
            ++it;
            continue;
        }
        delete it.value();
        it = shortcuts.erase(it);
    }
    for (const QString &text : std::as_const(wanted)) {
        if (shortcuts.contains(text))
            continue;
        const QKeySequence keys = QKeySequence::fromString(text, QKeySequence::PortableText);
        auto *shortcut = new QShortcut(keys, window);
        shortcut->setObjectName(QLatin1String(itemshortcuts::kItemShortcutName));
        shortcut->setContext(Qt::ApplicationShortcut);
        connect(shortcut, &QShortcut::activated, this, [this, keys] { press(keys); });
        shortcuts.insert(text, shortcut);
    }
}

} // namespace mirantepages
