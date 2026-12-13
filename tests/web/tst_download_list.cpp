// Tests DownloadList: a real download from a local file, handed over by
// ProfileManager, followed to its end and kept in the list's file; loading
// the file, the limit of kept downloads, and removing and clearing. No test
// uses the network.
#include "web/DownloadList.h"
#include "web/ProfileManager.h"

#include "../support/WebTestMain.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>
#include <QWebEnginePage>
#include <QWebEngineProfile>

#include <memory>

using namespace mirantepages;

namespace {

bool writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

QJsonArray readArray(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).array();
}

QJsonObject saved(const QString &name, const QString &state, const QString &started)
{
    return QJsonObject{
        {QStringLiteral("url"), QStringLiteral("https://example.com/") + name},
        {QStringLiteral("path"), QStringLiteral("/downloads/") + name},
        {QStringLiteral("started"), started},
        {QStringLiteral("state"), state},
        {QStringLiteral("received"), 10},
        {QStringLiteral("total"), 10},
    };
}

bool writeArray(const QString &path, const QJsonArray &array)
{
    return writeFile(path, QJsonDocument(array).toJson());
}

} // namespace

class TestDownloadList : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QTemporaryDir> root;

    QString listFile() const { return QDir(root->path()).filePath(QStringLiteral("downloads.json")); }

private slots:
    void init()
    {
        root = std::make_unique<QTemporaryDir>();
        QVERIFY(root->isValid());
    }

    void cleanup() { root.reset(); }

    // A download that ProfileManager accepts reaches the list, ends as
    // completed with its path and size, and is kept in the file, where a
    // new list finds it.
    void followsADownloadToItsEnd()
    {
        const QString source = QDir(root->path()).filePath(QStringLiteral("source.bin"));
        QVERIFY(writeFile(source, "downloaded content"));
        const QString target = QDir(root->path()).filePath(QStringLiteral("saved/answer.bin"));
        QVERIFY(QDir().mkpath(QFileInfo(target).absolutePath()));

        DownloadList list(listFile());
        ProfileManager manager(QDir(root->path()).filePath(QStringLiteral("profiles")));
        manager.setWorkspace(QStringLiteral("w1"));
        manager.setAskWhereToSave(true);
        manager.setDownloadPath([&](const QString &) { return target; });
        connect(&manager, &ProfileManager::downloadAccepted, &list, &DownloadList::add);
        QSignalSpy added(&list, &DownloadList::added);

        {
            QWebEnginePage page(manager.profile(QString()));
            QSignalSpy loaded(&page, &QWebEnginePage::loadFinished);
            page.setUrl(QUrl(QStringLiteral("data:text/html,<p>page</p>")));
            QVERIFY(loaded.wait(10000));
            page.download(QUrl::fromLocalFile(source));
            QTRY_COMPARE_WITH_TIMEOUT(added.count(), 1, 10000);
            const int id = added.at(0).at(0).toInt();
            QVERIFY(list.hasSessionDownloads());
            QTRY_COMPARE_WITH_TIMEOUT(list.entry(id)->state, DownloadList::State::Completed, 10000);
            const DownloadList::Entry entry = *list.entry(id);
            QCOMPARE(QFileInfo(entry.path).canonicalFilePath(), QFileInfo(target).canonicalFilePath());
            QCOMPARE(entry.received, qint64(18));
            QCOMPARE(entry.total, qint64(18));
            QCOMPARE(entry.url, QUrl::fromLocalFile(source));
            QCOMPARE(list.activeCount(), 0);
            QCOMPARE(list.activeProgress(), -1.0);
            QVERIFY(!list.canResume(id));
        }

        const QJsonArray array = readArray(listFile());
        QCOMPARE(array.size(), 1);
        QCOMPARE(array.at(0).toObject().value(QLatin1String("state")).toString(), QStringLiteral("completed"));

        DownloadList again(listFile());
        QCOMPARE(again.entries().size(), 1);
        QCOMPARE(again.entries().at(0).state, DownloadList::State::Completed);
        QCOMPARE(QFileInfo(again.entries().at(0).path).fileName(), QStringLiteral("answer.bin"));
        QVERIFY(!again.hasSessionDownloads());
    }

    // The file's downloads come newest first, with their states; one that
    // still ran when the app stopped is cancelled, and one without a path
    // is dropped.
    void loadsTheFile()
    {
        QJsonArray array;
        array.append(saved(QStringLiteral("a.zip"), QStringLiteral("completed"), QStringLiteral("2026-12-10T09:00:00Z")));
        QJsonObject failed = saved(QStringLiteral("b.zip"), QStringLiteral("failed"), QStringLiteral("2026-12-11T09:00:00Z"));
        failed.insert(QStringLiteral("failure"), QStringLiteral("Network error"));
        array.append(failed);
        array.append(saved(QStringLiteral("c.zip"), QStringLiteral("running"), QStringLiteral("2026-12-12T09:00:00Z")));
        QJsonObject noPath = saved(QStringLiteral("d.zip"), QStringLiteral("completed"), QStringLiteral("2026-12-12T10:00:00Z"));
        noPath.remove(QStringLiteral("path"));
        array.append(noPath);
        QVERIFY(writeArray(listFile(), array));

        DownloadList list(listFile());
        const QList<DownloadList::Entry> entries = list.entries();
        QCOMPARE(entries.size(), 3);
        QCOMPARE(QFileInfo(entries.at(0).path).fileName(), QStringLiteral("c.zip"));
        QCOMPARE(entries.at(0).state, DownloadList::State::Cancelled);
        QCOMPARE(entries.at(1).state, DownloadList::State::Failed);
        QCOMPARE(entries.at(1).failure, QStringLiteral("Network error"));
        QCOMPARE(entries.at(2).state, DownloadList::State::Completed);
        QCOMPARE(entries.at(2).started, QDateTime(QDate(2026, 12, 10), QTime(9, 0), QTimeZone::UTC).toLocalTime());
        QCOMPARE(list.activeCount(), 0);
        QVERIFY(!list.canResume(entries.at(1).id));
    }

    // Only the newest kMaxKept downloads are kept.
    void keepsTheNewest()
    {
        QJsonArray array;
        for (int i = 0; i < DownloadList::kMaxKept + 5; ++i)
            array.append(saved(QStringLiteral("f%1").arg(i), QStringLiteral("completed"),
                               QStringLiteral("2026-12-10T09:00:00Z")));
        QVERIFY(writeArray(listFile(), array));
        DownloadList list(listFile());
        QCOMPARE(list.entries().size(), DownloadList::kMaxKept);
        QCOMPARE(QFileInfo(list.entries().constLast().path).fileName(), QStringLiteral("f5"));
    }

    // Removing one, and clearing all, take them off the list and the file.
    void removesAndClears()
    {
        QJsonArray array;
        for (const QString &name : {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")})
            array.append(saved(name, QStringLiteral("completed"), QStringLiteral("2026-12-10T09:00:00Z")));
        QVERIFY(writeArray(listFile(), array));
        DownloadList list(listFile());
        QSignalSpy removed(&list, &DownloadList::removed);

        const int middle = list.entries().at(1).id;
        list.remove(middle);
        QCOMPARE(removed.count(), 1);
        QCOMPARE(removed.at(0).at(0).toInt(), middle);
        QVERIFY(!list.entry(middle));
        QCOMPARE(readArray(listFile()).size(), 2);

        list.clear();
        QCOMPARE(removed.count(), 3);
        QVERIFY(list.entries().isEmpty());
        QCOMPARE(readArray(listFile()).size(), 0);
    }

    // Without a file, nothing is kept.
    void keepsNothingWithoutAFile()
    {
        DownloadList list;
        QVERIFY(list.entries().isEmpty());
        list.clear();
        QVERIFY(QDir(root->path()).entryList(QDir::Files).isEmpty());
    }
};

MP_WEB_TEST_MAIN(TestDownloadList)
#include "tst_download_list.moc"
