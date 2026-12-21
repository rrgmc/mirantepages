#pragma once

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

class QShortcut;
class QWidget;

namespace mirantepages {

class KindRegistry;
class Model;
struct Item;

// Keys that open items: the item's shortcut field, the Shortcuts tab of
// Favorites and the keys the window listens to. See docs/ui.md#item-shortcuts
// and decision 0104.
namespace itemshortcuts {

// The item's keys: one key combination read from its shortcut field, in
// QKeySequence::PortableText. Empty when it has none, or when the field
// holds something else, such as two combinations.
QKeySequence keysOf(const Item &item);
// The value of the shortcut field for keys: their portable text, or empty.
QString stored(const QKeySequence &keys);
// The keys as menus show them on this system, such as "Ctrl+Alt+J" or "⌥⌘J".
QString shown(const QKeySequence &keys);

// Why the keys cannot be an item's on their own, as a sentence to show; empty
// when they can. Refused: more or less than one combination, a combination
// without Ctrl, Alt or Meta unless it is a function key, and a standard key
// of the system, such as copy, paste, undo or find.
QString refusal(const QKeySequence &keys);

struct Entry {
    QString itemId;
    QString tabGroupId;
    QKeySequence keys;
    QString title;        // as the sidebar shows it
    QString where;        // "Group › Project › Task › Tab group"
    bool closed = false;  // its task is done or archived
    bool shared = false;  // another listed item has the same keys
};

// Every item of a tab group whose keys are set, except those whose task or
// project is in the trash, of every group. Sorted by the keys as shown, with
// numbers in numeric order, then in the sidebar's order.
std::vector<Entry> entries(const Model &model, const KindRegistry &kinds);
// The keys of entries(), each once.
QList<QKeySequence> allKeys(const Model &model);
// The ids of the items whose keys are these, in the sidebar's order, as
// entries() lists them. The first is the one the keys open.
QStringList itemsWith(const Model &model, const QKeySequence &keys);

} // namespace itemshortcuts

// Listens to the keys of every item with a shortcut, in every window of the
// app, also while a page has the focus (Qt::ApplicationShortcut), and asks
// for the item to open. Its shortcuts are children of the window given, named
// "itemShortcut". Keys the app uses, as appUses() says, are left to the app.
// It follows the model's changes.
class ItemShortcutKeys : public QObject {
    Q_OBJECT
public:
    ItemShortcutKeys(const Model &model, QWidget *window);
    ~ItemShortcutKeys() override;

    // Whether the app uses the keys for something of its own. Without it,
    // none.
    void setAppUses(std::function<bool(const QKeySequence &)> appUses);

    // Makes the shortcuts again, for a change of the keys the app uses.
    // Model changes call it on their own.
    void refresh();

    QList<QKeySequence> keys() const;           // listened to, for tests
    // As pressing the keys: asks for the item they open, if any. Whether
    // there was one.
    bool press(const QKeySequence &keys);
    // Whether the shortcut is one of these, for the window's search of its
    // own keys.
    static bool isItemShortcut(const QObject *object);

signals:
    void openRequested(const QString &tabGroupId, const QString &itemId);

private:
    // Makes the shortcuts again when the items' keys changed since the last
    // time, as model changes call it.
    void follow();

    const Model &model;
    QWidget *window;
    std::function<bool(const QKeySequence &)> appUses;
    QHash<QString, QShortcut *> shortcuts;   // by portable text
    QList<QKeySequence> itemKeys;             // allKeys() at the last refresh()
};

} // namespace mirantepages
