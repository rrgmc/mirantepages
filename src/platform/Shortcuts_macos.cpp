#include "platform/Shortcuts.h"

namespace mirantepages::platform {

bool backspaceDeletes() { return true; }

// Qt's Meta is the Control key on macOS, and Ctrl is Command.
QList<QKeySequence> nextTabKeys()
{
    return {QKeySequence(Qt::META | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)};
}

QList<QKeySequence> previousTabKeys()
{
    return {QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab), QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Backtab),
            QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)};
}

QKeySequence defaultGlobalHotkey() { return QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_S); }

QKeySequence openTrashKey() { return QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_3); }
QKeySequence openRecentKey() { return QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_4); }
QKeySequence downloadsKey() { return QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_L); }
QKeySequence historyBackKey() { return QKeySequence(Qt::META | Qt::Key_Minus); }
QKeySequence lastTabKey() { return QKeySequence(Qt::META | Qt::Key_QuoteLeft); }
QList<QKeySequence> historyForwardKeys()
{
    return {QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Minus), QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Underscore)};
}

} // namespace mirantepages::platform
