#pragma once

#include <QKeySequence>
#include <QList>

namespace mirantepages::platform {

// Whether Backspace deletes the selected rows, as Delete does: on macOS, whose
// keyboards label Backspace as Delete.
bool backspaceDeletes();

// The keys that go to the next and the previous tab: Control+Tab and
// Command+Option+arrows on macOS, Ctrl+Tab and Ctrl+Page Down/Up elsewhere.
// Implemented in Shortcuts_<system>.cpp.
QList<QKeySequence> nextTabKeys();
QList<QKeySequence> previousTabKeys();

// The global hotkey until the user changes it: Control+Shift+S on macOS, where
// Qt calls the Control key Meta and macOS 15 refuses hotkeys of only Option
// and Shift; Alt+Shift+S elsewhere. See
// docs/decisions/0034-tray-global-hotkey-and-start-at-sign-in.md.
QKeySequence defaultGlobalHotkey();

// The key that opens the Trash, after Ctrl+Shift+1 and 2 for the Inbox and
// Favorites: Control+Shift+3 on macOS, where Command+Shift+3 takes a
// screenshot; Ctrl+Shift+3 elsewhere.
QKeySequence openTrashKey();
// The key that opens Recent: Control+Shift+4 on macOS, where Command+Shift+4
// takes a screenshot of an area; Ctrl+Shift+4 elsewhere.
QKeySequence openRecentKey();
// The key that opens the Downloads window, as in Chrome: Command+Option+L on
// macOS, Ctrl+J elsewhere.
QKeySequence downloadsKey();
// The keys of History > Back and Forward, which move through what the page
// area showed, as VS Code's Go Back and Go Forward do: Control+- and
// Control+Shift+- on macOS, Ctrl+Alt+- and Ctrl+Shift+- elsewhere. A page
// keeps Alt+Left and Command+[ for its own history. Forward also takes the
// key as Shift+- arrives on some keyboards, as an underscore; the first key
// is the one menus and tooltips show.
QKeySequence historyBackKey();
// The key of History > Switch to Last Tab, by the left hand: Control+` on
// macOS, where Command+` goes to the app's next window; Ctrl+` elsewhere.
QKeySequence lastTabKey();
QList<QKeySequence> historyForwardKeys();

} // namespace mirantepages::platform
