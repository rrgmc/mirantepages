// Tests InboxView on a model built by hand: the columns and their text, the
// order, selecting several entries, the selection kept across model changes,
// the three commands with their keys and their enabled state, the drag data
// of the selection, and DragData's formats with damaged data.
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/DragData.h"
#include "ui/InboxView.h"

#include <QAction>
#include <QDateTime>
#include <QHeaderView>
#include <QLocale>
#include <QMimeData>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>

#include <memory>

using namespace mirantepages;

namespace {

const QString firstId = QStringLiteral("f0000000-0000-4000-8000-000000000001");
const QString secondId = QStringLiteral("f0000000-0000-4000-8000-000000000002");
const QString thirdId = QStringLiteral("f0000000-0000-4000-8000-000000000003");
const QString newId = QStringLiteral("f0000000-0000-4000-8000-000000000004");

InboxEntry entry(const QString &id, const QString &title, const QString &url, const QString &addedAt,
                 const QString &suggestedName = {})
{
    InboxEntry entry;
    entry.id = id;
    entry.item.id = id;   // any id; the item is not looked up by it here
    entry.item.kind = QStringLiteral("web");
    entry.item.title = title;
    entry.item.config = {{QStringLiteral("url"), url}};
    entry.item.addedAt = addedAt;
    entry.suggestedName = suggestedName;
    return entry;
}

// Arrival order: second, then first, then third.
ModelData modelData()
{
    ModelData data;
    data.workspace.id = QStringLiteral("workspace");
    data.workspace.name = QStringLiteral("Test");
    data.inbox = {
        entry(firstId, QStringLiteral("MR !13500"), QStringLiteral("https://gitlab.com/mr/13500"),
              QStringLiteral("2026-12-02T10:00:00Z"), QStringLiteral("Review")),
        entry(secondId, QStringLiteral("Login bug"), QStringLiteral("https://jira.example.com/BUG-1"),
              QStringLiteral("2026-12-01T09:30:00Z")),
        entry(thirdId, QString(), QStringLiteral("https://example.com/untitled"),
              QStringLiteral("2026-12-03T18:45:00Z"), QStringLiteral("Review")),
    };
    return data;
}

QString localDateTime(const QString &iso)
{
    return QLocale().toString(QDateTime::fromString(iso, Qt::ISODate).toLocalTime(), QLocale::ShortFormat);
}

QTreeWidget *listOf(const InboxView &view) { return view.findChild<QTreeWidget *>(QStringLiteral("inboxList")); }

QAction *actionOf(const InboxView &view, const QString &name) { return view.findChild<QAction *>(name); }

QStringList rowIds(const InboxView &view)
{
    QStringList ids;
    QTreeWidget *list = listOf(view);
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        ids << list->topLevelItem(i)->data(0, Qt::UserRole).toString();
    return ids;
}

} // namespace

class TestInboxView : public QObject {
    Q_OBJECT

private:
    Model model;
    KindRegistry kinds;

private slots:
    void initTestCase() { registerKinds(kinds); }

    void init() { model.reset(modelData()); }

    void columns()
    {
        InboxView view(model, kinds);
        QTreeWidget *list = listOf(view);
        QVERIFY(list);
        QCOMPARE(list->columnCount(), 4);
        QTreeWidgetItem *header = list->headerItem();
        QCOMPARE(header->text(0), QStringLiteral("Title"));
        QCOMPARE(header->text(1), QStringLiteral("Address"));
        QCOMPARE(header->text(2), QStringLiteral("Arrived"));
        QCOMPARE(header->text(3), QStringLiteral("From"));
    }

    void rowsInArrivalOrder()
    {
        InboxView view(model, kinds);
        QCOMPARE(view.rowCount(), 3);
        QCOMPARE(rowIds(view), (QStringList{secondId, firstId, thirdId}));

        QTreeWidget *list = listOf(view);
        const QTreeWidgetItem *mr = list->topLevelItem(1);
        QCOMPARE(mr->text(0), QStringLiteral("MR !13500"));
        QCOMPARE(mr->text(1), QStringLiteral("https://gitlab.com/mr/13500"));
        QCOMPARE(mr->text(2), localDateTime(QStringLiteral("2026-12-02T10:00:00Z")));
        QCOMPARE(mr->toolTip(2), QStringLiteral("2026-12-02T10:00:00Z"));
        QCOMPARE(mr->text(3), QStringLiteral("Review"));
        QVERIFY(!mr->icon(0).isNull());

        // A date and a time, not only a date.
        QVERIFY(mr->text(2).contains(QLatin1Char(':')));

        QCOMPARE(list->topLevelItem(0)->text(3), QString());
        // An entry without a title shows its address, as everywhere else.
        QCOMPARE(list->topLevelItem(2)->text(0), QStringLiteral("https://example.com/untitled"));
    }

    void badDateShownAsStored()
    {
        ModelData data = modelData();
        data.inbox.front().item.addedAt = QStringLiteral("yesterday");
        model.reset(data);
        InboxView view(model, kinds);
        const int row = int(rowIds(view).indexOf(firstId));
        QCOMPARE(listOf(view)->topLevelItem(row)->text(2), QStringLiteral("yesterday"));
    }

    void severalSelectedInListOrder()
    {
        InboxView view(model, kinds);
        QCOMPARE(listOf(view)->selectionMode(), QAbstractItemView::ExtendedSelection);
        QVERIFY(view.selectedIds().isEmpty());
        view.setSelectedIds({thirdId, secondId, QStringLiteral("unknown")});
        QCOMPARE(view.selectedIds(), (QStringList{secondId, thirdId}));
        view.setSelectedIds({firstId});
        QCOMPARE(view.selectedIds(), (QStringList{firstId}));
        view.setSelectedIds({});
        QVERIFY(view.selectedIds().isEmpty());
    }

    void selectionKeptAcrossChanges()
    {
        InboxView view(model, kinds);
        view.setSelectedIds({firstId, thirdId});

        // An entry that arrives.
        model.setInboxEntry(entry(newId, QStringLiteral("New"), QStringLiteral("https://example.com/new"),
                                  QStringLiteral("2026-12-04T08:00:00Z")));
        QCOMPARE(view.rowCount(), 4);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));

        // A selected entry that changes.
        InboxEntry changed = *model.inboxEntry(firstId);
        changed.item.title = QStringLiteral("MR !13500 (merged)");
        model.setInboxEntry(changed);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));
        QCOMPARE(listOf(view)->topLevelItem(1)->text(0), QStringLiteral("MR !13500 (merged)"));

        // An entry that is not selected leaves.
        model.removeInboxEntry(secondId);
        QCOMPARE(view.selectedIds(), (QStringList{firstId, thirdId}));

        // A selected entry leaves; the others stay selected.
        model.removeInboxEntry(firstId);
        QCOMPARE(view.selectedIds(), (QStringList{thirdId}));

        // A reset, as after a reload.
        ModelData data = modelData();
        model.reset(data);
        QCOMPARE(view.selectedIds(), (QStringList{thirdId}));
    }

    void commandsEnabledWithSelection()
    {
        InboxView view(model, kinds);
        const QStringList names{QStringLiteral("inboxMove"), QStringLiteral("inboxNewTabGroup"),
                                QStringLiteral("inboxDelete")};
        for (const QString &name : names) {
            QAction *action = actionOf(view, name);
            QVERIFY2(action, qPrintable(name));
            QVERIFY2(!action->isEnabled(), qPrintable(name));
        }
        view.setSelectedIds({secondId});
        for (const QString &name : names)
            QVERIFY2(actionOf(view, name)->isEnabled(), qPrintable(name));
        model.removeInboxEntry(secondId);
        for (const QString &name : names)
            QVERIFY2(!actionOf(view, name)->isEnabled(), qPrintable(name));
    }

    void commandTexts()
    {
        InboxView view(model, kinds);
        QCOMPARE(actionOf(view, QStringLiteral("inboxMove"))->text(), QStringLiteral("Move to…"));
        QCOMPARE(actionOf(view, QStringLiteral("inboxNewTabGroup"))->text(),
                 QStringLiteral("New Tab Group from Selection…"));
        QCOMPARE(actionOf(view, QStringLiteral("inboxDelete"))->text(), QStringLiteral("Delete"));
    }

    void threeSignals()
    {
        InboxView view(model, kinds);
        QSignalSpy move(&view, &InboxView::moveRequested);
        QSignalSpy newTabGroup(&view, &InboxView::newTabGroupRequested);
        QSignalSpy remove(&view, &InboxView::removeRequested);

        // Nothing selected: nothing asked.
        actionOf(view, QStringLiteral("inboxMove"))->trigger();
        QCOMPARE(move.count(), 0);

        view.setSelectedIds({thirdId, secondId});
        const QStringList expected{secondId, thirdId};
        actionOf(view, QStringLiteral("inboxMove"))->trigger();
        actionOf(view, QStringLiteral("inboxNewTabGroup"))->trigger();
        actionOf(view, QStringLiteral("inboxDelete"))->trigger();
        QCOMPARE(move.count(), 1);
        QCOMPARE(move.front().front().toStringList(), expected);
        QCOMPARE(newTabGroup.count(), 1);
        QCOMPARE(newTabGroup.front().front().toStringList(), expected);
        QCOMPARE(remove.count(), 1);
        QCOMPARE(remove.front().front().toStringList(), expected);
    }

    void keys()
    {
        InboxView view(model, kinds);
        QAction *move = actionOf(view, QStringLiteral("inboxMove"));
        QAction *remove = actionOf(view, QStringLiteral("inboxDelete"));
        QVERIFY(move->shortcuts().contains(QKeySequence(Qt::Key_M)));
        QVERIFY(remove->shortcuts().contains(QKeySequence(Qt::Key_Delete)));
#ifdef Q_OS_MACOS
        QVERIFY(remove->shortcuts().contains(QKeySequence(Qt::Key_Backspace)));
#endif
        QCOMPARE(move->shortcutContext(), Qt::WidgetWithChildrenShortcut);

        view.show();
        view.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&view));
        QTreeWidget *list = listOf(view);
        list->setFocus();
        view.setSelectedIds({firstId});

        QSignalSpy moveSpy(&view, &InboxView::moveRequested);
        QSignalSpy removeSpy(&view, &InboxView::removeRequested);
        QTest::keyClick(list, Qt::Key_M);
        QCOMPARE(moveSpy.count(), 1);
        QCOMPARE(moveSpy.front().front().toStringList(), QStringList{firstId});
        QTest::keyClick(list, Qt::Key_Delete);
        QCOMPARE(removeSpy.count(), 1);
        QCOMPARE(removeSpy.front().front().toStringList(), QStringList{firstId});
    }

    void dragDataOfSelection()
    {
        InboxView view(model, kinds);
        QTreeWidget *list = listOf(view);
        QVERIFY(list->dragEnabled());
        QCOMPARE(list->dragDropMode(), QAbstractItemView::DragOnly);
        QVERIFY(list->model()->mimeTypes().contains(dragdata::inboxMimeType()));

        view.setSelectedIds({thirdId, firstId});
        const QModelIndexList indexes = list->selectionModel()->selectedIndexes();
        QVERIFY(!indexes.isEmpty());
        std::unique_ptr<QMimeData> data(list->model()->mimeData(indexes));
        QVERIFY(data);
        QVERIFY(data->hasFormat(dragdata::inboxMimeType()));
        QCOMPARE(dragdata::readInbox(data.get()), (QStringList{firstId, thirdId}));
        QVERIFY(!dragdata::readRow(data.get()));
    }

    // DragData

    void dragDataTypes()
    {
        QCOMPARE(dragdata::rowMimeType(), QStringLiteral("application/x-mirantepages-row"));
        QCOMPARE(dragdata::inboxMimeType(), QStringLiteral("application/x-mirantepages-inbox"));
    }

    void inboxRoundTrip()
    {
        const QStringList ids{thirdId, firstId, secondId};
        std::unique_ptr<QMimeData> data(dragdata::makeInbox(ids));
        QVERIFY(data);
        QCOMPARE(dragdata::readInbox(data.get()), ids);
        std::unique_ptr<QMimeData> empty(dragdata::makeInbox({}));
        QVERIFY(dragdata::readInbox(empty.get()).isEmpty());
    }

    void rowRoundTrip_data()
    {
        QTest::addColumn<SidebarModel::Kind>("kind");
        QTest::newRow("group") << SidebarModel::Kind::Group;
        QTest::newRow("project") << SidebarModel::Kind::Project;
        QTest::newRow("task") << SidebarModel::Kind::Task;
        QTest::newRow("tab group") << SidebarModel::Kind::TabGroup;
        QTest::newRow("item") << SidebarModel::Kind::Item;
    }

    void rowRoundTrip()
    {
        QFETCH(SidebarModel::Kind, kind);
        std::unique_ptr<QMimeData> data(dragdata::makeRow({kind, firstId}));
        QVERIFY(data);
        QVERIFY(data->hasFormat(dragdata::rowMimeType()));
        const std::optional<dragdata::Row> row = dragdata::readRow(data.get());
        QVERIFY(row);
        QCOMPARE(row->kind, kind);
        QCOMPARE(row->id, firstId);
        QVERIFY(dragdata::readInbox(data.get()).isEmpty());
    }

    void damagedRows_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("not JSON") << QByteArray("kind=Task");
        QTest::newRow("an array") << QByteArray(R"(["Task","x"])");
        QTest::newRow("no kind") << QByteArray(R"({"id":"x"})");
        QTest::newRow("no id") << QByteArray(R"({"kind":"Task"})");
        QTest::newRow("empty id") << QByteArray(R"({"kind":"Task","id":""})");
        QTest::newRow("id not text") << QByteArray(R"({"kind":"Task","id":7})");
        QTest::newRow("unknown kind") << QByteArray(R"({"kind":"Planet","id":"x"})");
        QTest::newRow("kind as number") << QByteArray(R"({"kind":4,"id":"x"})");
    }

    void damagedRows()
    {
        QFETCH(QByteArray, bytes);
        QMimeData data;
        data.setData(dragdata::rowMimeType(), bytes);
        QVERIFY(!dragdata::readRow(&data));
    }

    void damagedInbox_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("not JSON") << QByteArray("a,b");
        QTest::newRow("an object") << QByteArray(R"({"ids":["a"]})");
        QTest::newRow("a number inside") << QByteArray(R"(["a",3])");
        QTest::newRow("an empty id") << QByteArray(R"(["a",""])");
    }

    void damagedInbox()
    {
        QFETCH(QByteArray, bytes);
        QMimeData data;
        data.setData(dragdata::inboxMimeType(), bytes);
        QVERIFY(dragdata::readInbox(&data).isEmpty());
    }

    void repeatedIdsOnce()
    {
        QMimeData data;
        data.setData(dragdata::inboxMimeType(), QByteArray(R"(["a","b","a"])"));
        QCOMPARE(dragdata::readInbox(&data), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    }

    void noData()
    {
        QVERIFY(!dragdata::readRow(nullptr));
        QVERIFY(dragdata::readInbox(nullptr).isEmpty());
        QMimeData text;
        text.setText(QStringLiteral("hello"));
        QVERIFY(!dragdata::readRow(&text));
        QVERIFY(dragdata::readInbox(&text).isEmpty());
    }
};

QTEST_MAIN(TestInboxView)
#include "tst_inbox_view.moc"
