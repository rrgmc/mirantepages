// Tests the Windows and Linux shortcuts: only Delete deletes, and Ctrl+Tab and
// Ctrl+Page Down/Up go to the next and the previous tab.
#include "platform/Shortcuts.h"

#include <QTest>

using namespace mirantepages;

class TestShortcutsWindowsLinux : public QObject {
    Q_OBJECT
private slots:
    void keys()
    {
        QVERIFY(!platform::backspaceDeletes());
        QVERIFY(platform::nextTabKeys().contains(QKeySequence(Qt::CTRL | Qt::Key_Tab)));
        QVERIFY(platform::nextTabKeys().contains(QKeySequence(Qt::CTRL | Qt::Key_PageDown)));
        QVERIFY(platform::previousTabKeys().contains(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab)));
        QVERIFY(platform::previousTabKeys().contains(QKeySequence(Qt::CTRL | Qt::Key_PageUp)));
    }
};

QTEST_GUILESS_MAIN(TestShortcutsWindowsLinux)
#include "tst_shortcuts_windows_linux.moc"
