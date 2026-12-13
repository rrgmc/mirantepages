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

} // namespace mirantepages::platform
