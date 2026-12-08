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

} // namespace mirantepages::platform
