// Tests DownloadsWindow with a DownloadList read from a file: the status
// line of each state, the day headings, the search, the buttons a row shows,
// opening a file, Show in Folder, removing a row and Clear All.
#include "ui/DownloadsWindow.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <memory>

using namespace mirantepages;

namespace {

using State = DownloadList::State;

DownloadList::Entry entryOf(State state, qint64 received, qint64 total, qint64 speed = 0)
{
    DownloadList::Entry entry;
    entry.state = state;
    entry.received = received;
    entry.total = total;
    entry.bytesPerSecond = speed;
    return entry;
}

QJsonObject saved(const QString &path, const QString &state, const QDateTime &started)
{
    return QJsonObject{
        {QStringLiteral("url"), QStringLiteral("https://example.com/") + QFileInfo(path).fileName()},
        {QStringLiteral("path"), path},
        {QStringLiteral("started"), started.toString(Qt::ISODate)},
        {QStringLiteral("state"), state},
        {QStringLiteral("received"), 10},
        {QStringLiteral("total"), 10},
    };
}

QPushButton *button(QWidget *row, const char *name)
{
    return row->findChild<QPushButton *>(QString::fromLatin1(name));
}

} // namespace

class TestDownloadsWindow : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> root;
    QString present;   // a downloaded file that is there
    QString listFile;

    // Writes the list's file: a finished file of today that is there, a
    // finished one of today that was deleted, a cancelled one of yesterday
    // and a failed one of three days ago, oldest first.
    void writeList()
    {
        // Noon of each day, so the headings do not depend on the time of day.
        const QDateTime now(QDate::currentDate(), QTime(12, 0));
        QJsonArray array;
        array.append(saved(QDir(root->path()).filePath(QStringLiteral("old.iso")), QStringLiteral("failed"),
                           now.addDays(-3)));
        array.append(saved(QDir(root->path()).filePath(QStringLiteral("report.pdf")), QStringLiteral("cancelled"),
                           now.addDays(-1)));
        array.append(saved(QDir(root->path()).filePath(QStringLiteral("gone.txt")), QStringLiteral("completed"),
                           now.addSecs(-2)));
        array.append(saved(present, QStringLiteral("completed"), now.addSecs(-1)));
        QFile file(listFile);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(array).toJson());
    }

private slots:
    void init()
    {
        root = std::make_unique<QTemporaryDir>();
        QVERIFY(root->isValid());
        present = QDir(root->path()).filePath(QStringLiteral("photo.png"));
        QFile file(present);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("png");
        file.close();
        listFile = QDir(root->path()).filePath(QStringLiteral("downloads.json"));
        writeList();
    }

    void cleanup() { root.reset(); }

    void statusText()
    {
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::Completed, 10, 10), true), QString());
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::Completed, 10, 10), false), QStringLiteral("Deleted"));
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::Cancelled, 1, 10), true), QStringLiteral("Cancelled"));
        DownloadList::Entry failed = entryOf(State::Failed, 1, 10);
        QCOMPARE(DownloadsWindow::statusText(failed, true), QStringLiteral("Failed"));
        failed.failure = QStringLiteral("Network error");
        QCOMPARE(DownloadsWindow::statusText(failed, true), QStringLiteral("Failed: Network error"));

        // Sizes are written by the locale, so the test builds them the same way.
        const auto size = [](qint64 bytes) {
            return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
        };
        const qint64 mb = 1024 * 1024;
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::Paused, 2 * mb, 10 * mb), true),
                 QStringLiteral("Paused, %1 of %2").arg(size(2 * mb), size(10 * mb)));
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::InProgress, 2 * mb, -1), true), size(2 * mb));
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::InProgress, 2 * mb, 10 * mb), true),
                 QStringLiteral("%1 of %2").arg(size(2 * mb), size(10 * mb)));
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::InProgress, 2 * mb, 10 * mb, mb), true),
                 QStringLiteral("%1/s, %2 of %3, 8 seconds left").arg(size(mb), size(2 * mb), size(10 * mb)));
        QCOMPARE(DownloadsWindow::statusText(entryOf(State::InProgress, 0, 600 * mb, mb), true),
                 QStringLiteral("%1/s, %2 of %3, 10 minutes left").arg(size(mb), size(0), size(600 * mb)));
    }

    // Newest first, under Today, Yesterday and the date.
    void rowsUnderDayHeadings()
    {
        DownloadList list(listFile);
        DownloadsWindow window(list);
        const QList<DownloadList::Entry> entries = list.entries();
        QCOMPARE(window.shownIds().size(), 4);
        QCOMPARE(window.shownIds().at(0), entries.at(0).id);
        QCOMPARE(window.headings(),
                 (QStringList{QStringLiteral("Today"), QStringLiteral("Yesterday"),
                              QLocale().toString(QDate::currentDate().addDays(-3), QLocale::LongFormat)}));
        QVERIFY(window.clearAllButton()->isEnabled());
    }

    // A file that is there opens from its name and has Show in Folder; one
    // deleted since says so; a cancelled one has neither; none of them,
    // from an earlier run, can be retried.
    void rowsShowTheirButtons()
    {
        DownloadList list(listFile);
        DownloadsWindow window(list);
        QStringList opened;
        QStringList revealed;
        window.setActions({[&](const QString &path) { opened << path; },
                           [&](const QString &path) { revealed << path; }, [](const QString &) {}});
        const QList<DownloadList::Entry> entries = list.entries();

        QWidget *photo = window.rowOf(entries.at(0).id);
        QVERIFY(photo);
        QVERIFY(!button(photo, "showInFolder")->isHidden());
        QVERIFY(button(photo, "pause")->isHidden());
        QVERIFY(button(photo, "cancel")->isHidden());
        QVERIFY(photo->findChild<QLabel *>(QStringLiteral("status"))->isHidden());
        auto *name = photo->findChild<QLabel *>(QStringLiteral("name"));
        QVERIFY(name->text().contains(QLatin1String("<a href")));
        emit name->linkActivated(QStringLiteral("open"));
        QCOMPARE(opened, QStringList{present});
        button(photo, "showInFolder")->click();
        QCOMPARE(revealed, QStringList{present});

        QWidget *gone = window.rowOf(entries.at(1).id);
        QCOMPARE(gone->findChild<QLabel *>(QStringLiteral("status"))->text(), QStringLiteral("Deleted"));
        QVERIFY(button(gone, "showInFolder")->isHidden());
        QVERIFY(gone->findChild<QLabel *>(QStringLiteral("name"))->text().contains(QLatin1String("<s>")));

        QWidget *cancelled = window.rowOf(entries.at(2).id);
        QCOMPARE(cancelled->findChild<QLabel *>(QStringLiteral("status"))->text(), QStringLiteral("Cancelled"));
        QVERIFY(button(cancelled, "showInFolder")->isHidden());

        QWidget *failed = window.rowOf(entries.at(3).id);
        QVERIFY(button(failed, "retry")->isHidden());
    }

    // The search matches the file name and the address, ignoring case.
    void searchFilters()
    {
        DownloadList list(listFile);
        DownloadsWindow window(list);
        window.searchField()->setText(QStringLiteral("REPORT"));
        QCOMPARE(window.shownIds().size(), 1);
        QCOMPARE(window.headings(), QStringList{QStringLiteral("Yesterday")});
        window.searchField()->setText(QStringLiteral("example.com/old"));
        QCOMPARE(window.shownIds().size(), 1);
        window.searchField()->setText(QStringLiteral("nothing like it"));
        QVERIFY(window.shownIds().isEmpty());
        QVERIFY(!window.findChild<QLabel *>(QStringLiteral("downloadsEmpty"))->isHidden());
        window.searchField()->clear();
        QCOMPARE(window.shownIds().size(), 4);
    }

    // Open Downloads Folder opens the folder the window is given.
    void openDownloadsFolderOpensTheChosenOne()
    {
        DownloadList list(listFile);
        DownloadsWindow window(list);
        QStringList opened;
        window.setActions({[](const QString &) {}, [](const QString &) {},
                           [&](const QString &folder) { opened << folder; }});
        window.setFolderSource([this] { return root->path(); });
        window.findChild<QPushButton *>(QStringLiteral("openDownloadsFolder"))->click();
        QCOMPARE(opened, QStringList{root->path()});
    }

    // The × of a row takes it off the list, and Clear All takes the rest;
    // the files stay.
    void removeAndClearAll()
    {
        DownloadList list(listFile);
        DownloadsWindow window(list);
        const int first = list.entries().at(0).id;
        window.rowOf(first)->findChild<QToolButton *>(QStringLiteral("remove"))->click();
        QVERIFY(!list.entry(first));
        // The window rebuilds once the event loop runs.
        QTRY_COMPARE(window.shownIds().size(), 3);
        QVERIFY(QFile::exists(present));

        window.clearAllButton()->click();
        QVERIFY(list.entries().isEmpty());
        QTRY_VERIFY(window.shownIds().isEmpty());
        QVERIFY(!window.clearAllButton()->isEnabled());
        auto *empty = window.findChild<QLabel *>(QStringLiteral("downloadsEmpty"));
        QVERIFY(!empty->isHidden());
        QCOMPARE(empty->text(), QStringLiteral("Files you download appear here."));
    }
};

QTEST_MAIN(TestDownloadsWindow)
#include "tst_downloads_window.moc"
