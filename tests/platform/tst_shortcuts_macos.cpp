// Tests the macOS shortcuts: Backspace deletes, and Control+Tab and
// Command+Option+arrows go to the next and the previous tab, and
// Control+Shift+3 opens the Trash. Qt's Meta is the
// Control key on macOS, and Ctrl is Command.
#include "platform/Shortcuts.h"

#include <QTest>

using namespace mirantepages;

class TestShortcutsMacos : public QObject {
    Q_OBJECT
private slots:
    void keys()
    {
        QVERIFY(platform::backspaceDeletes());
        QVERIFY(platform::nextTabKeys().contains(QKeySequence(Qt::META | Qt::Key_Tab)));
        QVERIFY(platform::nextTabKeys().contains(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)));
        QVERIFY(platform::previousTabKeys().contains(QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab)));
        QVERIFY(platform::previousTabKeys().contains(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)));
        // Command+Shift+3 is the system's screenshot.
        QCOMPARE(platform::openTrashKey(), QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_3));
    }
};

QTEST_GUILESS_MAIN(TestShortcutsMacos)
#include "tst_shortcuts_macos.moc"
