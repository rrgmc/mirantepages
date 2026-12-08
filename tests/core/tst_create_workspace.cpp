// Tests store::createWorkspace(): the file it writes, with a new id, the
// name and the "Default" profile; a folder that does not exist; a folder
// that is already a workspace; other files left alone; and that store::load
// opens the new workspace.
#include "core/Migrations.h"
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

using namespace mirantepages;

namespace {

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString workspaceFile(const QString &dir) { return dir + QLatin1Char('/') + store::workspaceFileName(); }

} // namespace

class TestCreateWorkspace : public QObject {
    Q_OBJECT

private slots:
    void writesTheWorkspaceFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString error;
        QVERIFY(store::createWorkspace(dir.path(), QStringLiteral("Research"), &error));
        QCOMPARE(error, QString());
        QVERIFY(store::isWorkspace(dir.path()));

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(readFile(workspaceFile(dir.path())), &parseError);
        QCOMPARE(parseError.error, QJsonParseError::NoError);
        const QJsonObject json = document.object();
        QCOMPARE(json.value(QStringLiteral("schemaVersion")).toInt(), migrations::currentSchemaVersion);
        QCOMPARE(json.value(QStringLiteral("name")).toString(), QStringLiteral("Research"));
        const QString id = json.value(QStringLiteral("id")).toString();
        QVERIFY(!QUuid(id).isNull());
        QVERIFY(!id.startsWith(QLatin1Char('{')));
        QCOMPARE(json.value(QStringLiteral("defaultProfile")).toString(), QStringLiteral("default"));
        const QJsonArray profiles = json.value(QStringLiteral("profiles")).toArray();
        QCOMPARE(profiles.size(), 1);
        QCOMPARE(profiles.at(0).toObject().value(QStringLiteral("id")).toString(), QStringLiteral("default"));
        QCOMPARE(profiles.at(0).toObject().value(QStringLiteral("name")).toString(), QStringLiteral("Default"));
        QCOMPARE(json.keys(), (QStringList{QStringLiteral("defaultProfile"), QStringLiteral("id"),
                                           QStringLiteral("name"), QStringLiteral("profiles"),
                                           QStringLiteral("schemaVersion")}));
        // The same bytes as the store writes for the same workspace.
        Model model;
        QVERIFY(store::load(dir.path(), model).opened);
        const std::optional<QJsonObject> saved = store::fileFor(model, store::workspaceFileName());
        QVERIFY(saved);
        QCOMPARE(readFile(workspaceFile(dir.path())), store::toBytes(*saved));
    }

    void eachWorkspaceHasItsOwnId()
    {
        QTemporaryDir first;
        QTemporaryDir second;
        QVERIFY(store::createWorkspace(first.path(), QStringLiteral("One")));
        QVERIFY(store::createWorkspace(second.path(), QStringLiteral("Two")));
        Model a;
        Model b;
        QVERIFY(store::load(first.path(), a).opened);
        QVERIFY(store::load(second.path(), b).opened);
        QVERIFY(a.workspace().id != b.workspace().id);
    }

    void loadOpensIt()
    {
        QTemporaryDir dir;
        QVERIFY(store::createWorkspace(dir.path(), QStringLiteral("Research")));
        Model model;
        const LoadResult result = store::load(dir.path(), model);
        QVERIFY(result.opened);
        QVERIFY(result.problems.empty());
        QCOMPARE(model.workspace().name, QStringLiteral("Research"));
        QCOMPARE(model.workspace().defaultProfile, QStringLiteral("default"));
        QCOMPARE(model.profiles().size(), size_t(1));
        QCOMPARE(model.profiles().front().name, QStringLiteral("Default"));
        QVERIFY(model.groups().empty());

        // And a Store opens it for writing.
        Model opened;
        Store store(opened);
        QVERIFY(store.open(dir.path()).opened);
        QVERIFY(!store.isReadOnly());
    }

    void folderMustExist()
    {
        QTemporaryDir parent;
        const QString missing = QDir(parent.path()).filePath(QStringLiteral("missing"));
        QString error;
        QVERIFY(!store::createWorkspace(missing, QStringLiteral("Missing"), &error));
        QCOMPARE(error, QStringLiteral("the folder does not exist"));
        QVERIFY(!QDir(missing).exists());

        // A file is not a folder, and an empty path names none.
        const QString file = QDir(parent.path()).filePath(QStringLiteral("file.txt"));
        QFile plain(file);
        QVERIFY(plain.open(QIODevice::WriteOnly));
        plain.close();
        error.clear();
        QVERIFY(!store::createWorkspace(file, QStringLiteral("File"), &error));
        QCOMPARE(error, QStringLiteral("the folder does not exist"));
        QVERIFY(!store::createWorkspace(QString(), QStringLiteral("Nothing")));
    }

    void alreadyAWorkspace()
    {
        QTemporaryDir dir;
        QVERIFY(store::createWorkspace(dir.path(), QStringLiteral("First")));
        const QByteArray before = readFile(workspaceFile(dir.path()));
        QString error;
        QVERIFY(!store::createWorkspace(dir.path(), QStringLiteral("Second"), &error));
        QCOMPARE(error, QStringLiteral("the folder is already a workspace"));
        QCOMPARE(readFile(workspaceFile(dir.path())), before);
    }

    void otherFilesLeftAlone()
    {
        QTemporaryDir dir;
        QDir folder(dir.path());
        QVERIFY(folder.mkpath(QStringLiteral("notes")));
        QFile note(folder.filePath(QStringLiteral("notes/todo.txt")));
        QVERIFY(note.open(QIODevice::WriteOnly));
        note.write("keep me");
        note.close();
        QFile hidden(folder.filePath(QStringLiteral(".hidden")));
        QVERIFY(hidden.open(QIODevice::WriteOnly));
        hidden.write("and me");
        hidden.close();

        QVERIFY(store::createWorkspace(dir.path(), QStringLiteral("With files")));
        QCOMPARE(readFile(folder.filePath(QStringLiteral("notes/todo.txt"))), QByteArray("keep me"));
        QCOMPARE(readFile(folder.filePath(QStringLiteral(".hidden"))), QByteArray("and me"));
        QCOMPARE(folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name),
                 (QStringList{QStringLiteral(".hidden"), QStringLiteral("notes"), store::workspaceFileName()}));
    }
};

QTEST_GUILESS_MAIN(TestCreateWorkspace)
#include "tst_create_workspace.moc"
