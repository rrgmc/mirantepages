// Tests TabHistory, the list of what the page area showed behind Back and
// Forward: visiting adds after the current entry and drops those after it,
// the same state is not added twice, Back and Forward skip and drop entries
// that can no longer show, and the oldest entries go past the limit.
#include "ui/TabHistory.h"

#include <QSignalSpy>
#include <QTest>

using namespace mirantepages;

namespace {

OpenTabsState state(const QString &current, const QString &item = {}) { return OpenTabsState{current, item}; }

bool always(const OpenTabsState &) { return true; }

QStringList currents(const TabHistory &history)
{
    QStringList list;
    for (const OpenTabsState &entry : history.entries())
        list << entry.current + (entry.currentItem.isEmpty() ? QString() : QLatin1Char('/') + entry.currentItem);
    return list;
}

} // namespace

class TestTabHistory : public QObject {
    Q_OBJECT

private slots:
    void startsEmpty()
    {
        TabHistory history;
        QVERIFY(!history.canGoBack());
        QVERIFY(!history.canGoForward());
        QVERIFY(!history.back(always));
        QVERIFY(!history.forward(always));
    }

    // An empty state and the current entry again add nothing; another item
    // of the same view is an entry of its own.
    void visitAddsOnlyChanges()
    {
        TabHistory history;
        QSignalSpy changed(&history, &TabHistory::changed);
        history.visit(state({}));
        history.visit(state(QStringLiteral("a"), QStringLiteral("1")));
        history.visit(state(QStringLiteral("a"), QStringLiteral("1")));
        history.visit(state(QStringLiteral("a"), QStringLiteral("2")));
        history.visit(state(QStringLiteral("inbox")));
        QCOMPARE(currents(history), (QStringList{QStringLiteral("a/1"), QStringLiteral("a/2"), QStringLiteral("inbox")}));
        QCOMPARE(history.currentIndex(), 2);
        QCOMPARE(changed.count(), 3);
        QVERIFY(history.canGoBack());
        QVERIFY(!history.canGoForward());
    }

    void backAndForward()
    {
        TabHistory history;
        history.visit(state(QStringLiteral("a")));
        history.visit(state(QStringLiteral("b")));
        history.visit(state(QStringLiteral("c")));
        QCOMPARE(history.back(always)->current, QStringLiteral("b"));
        QCOMPARE(history.back(always)->current, QStringLiteral("a"));
        QVERIFY(!history.canGoBack());
        QVERIFY(!history.back(always));
        QCOMPARE(history.currentIndex(), 0);
        QCOMPARE(history.forward(always)->current, QStringLiteral("b"));
        QVERIFY(history.canGoForward());

        // Visiting from the middle drops what came after.
        history.visit(state(QStringLiteral("d")));
        QCOMPARE(currents(history), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")}));
        QVERIFY(!history.canGoForward());
    }

    // Entries that can no longer show are skipped and dropped, both ways.
    void skipsWhatIsGone()
    {
        TabHistory history;
        for (const char *id : {"a", "gone1", "b", "gone2", "c"})
            history.visit(state(QString::fromLatin1(id)));
        const auto present = [](const OpenTabsState &entry) { return !entry.current.startsWith(QLatin1String("gone")); };
        QCOMPARE(history.back(present)->current, QStringLiteral("b"));
        QCOMPARE(currents(history), (QStringList{QStringLiteral("a"), QStringLiteral("gone1"), QStringLiteral("b"),
                                                 QStringLiteral("c")}));
        QCOMPARE(history.back(present)->current, QStringLiteral("a"));
        QCOMPARE(currents(history), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
        QCOMPARE(history.currentIndex(), 0);

        history.visit(state(QStringLiteral("gone3")));   // drops b and c
        history.back(always);                             // to a
        const std::optional<OpenTabsState> none = history.forward(present);
        QVERIFY(!none);
        QCOMPARE(currents(history), QStringList{QStringLiteral("a")});
        QCOMPARE(history.currentIndex(), 0);
    }

    // Nothing to go back to that can show: the current entry stays.
    void nothingFoundKeepsCurrent()
    {
        TabHistory history;
        history.visit(state(QStringLiteral("gone")));
        history.visit(state(QStringLiteral("a")));
        QVERIFY(!history.back([](const OpenTabsState &entry) { return entry.current != QLatin1String("gone"); }));
        QCOMPARE(currents(history), QStringList{QStringLiteral("a")});
        QCOMPARE(history.currentIndex(), 0);
        QVERIFY(!history.canGoBack());
    }

    // What a move showed in the end takes the entry's place, and merges with
    // a neighbour that is the same.
    void replaceCurrent()
    {
        TabHistory history;
        history.visit(state(QStringLiteral("a"), QStringLiteral("1")));
        history.visit(state(QStringLiteral("a"), QStringLiteral("2")));
        history.visit(state(QStringLiteral("b")));
        history.back(always);
        history.replaceCurrent(state(QStringLiteral("a"), QStringLiteral("1")));
        QCOMPARE(currents(history), (QStringList{QStringLiteral("a/1"), QStringLiteral("b")}));
        QCOMPARE(history.currentIndex(), 0);
        QVERIFY(history.canGoForward());
    }

    void keepsAtMostTheLimit()
    {
        TabHistory history;
        for (int i = 0; i < TabHistory::maxEntries + 5; ++i)
            history.visit(state(QString::number(i)));
        QCOMPARE(int(history.entries().size()), TabHistory::maxEntries);
        QCOMPARE(history.entries().front().current, QStringLiteral("5"));
        QCOMPARE(history.currentIndex(), TabHistory::maxEntries - 1);
    }

    void clearEmpties()
    {
        TabHistory history;
        history.visit(state(QStringLiteral("a")));
        history.clear();
        QVERIFY(history.entries().empty());
        QCOMPARE(history.currentIndex(), -1);
        QVERIFY(!history.canGoBack());
    }
};

QTEST_GUILESS_MAIN(TestTabHistory)
#include "tst_tab_history.moc"
