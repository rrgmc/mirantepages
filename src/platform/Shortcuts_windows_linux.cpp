#include "platform/Shortcuts.h"

namespace mirantepages::platform {

bool backspaceDeletes() { return false; }

QList<QKeySequence> nextTabKeys()
{
    return {QKeySequence(Qt::CTRL | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::Key_PageDown)};
}

QList<QKeySequence> previousTabKeys()
{
    // Shift+Tab arrives as Backtab on some systems.
    return {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab),
            QKeySequence(Qt::CTRL | Qt::Key_PageUp)};
}

QKeySequence defaultGlobalHotkey() { return QKeySequence(Qt::ALT | Qt::SHIFT | Qt::Key_S); }

QKeySequence openTrashKey() { return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_3); }
QKeySequence openRecentKey() { return QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_4); }
QKeySequence downloadsKey() { return QKeySequence(Qt::CTRL | Qt::Key_J); }
QKeySequence historyBackKey() { return QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Minus); }
QKeySequence lastTabKey() { return QKeySequence(Qt::CTRL | Qt::Key_QuoteLeft); }
QList<QKeySequence> historyForwardKeys()
{
    return {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Minus), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Underscore)};
}

} // namespace mirantepages::platform
