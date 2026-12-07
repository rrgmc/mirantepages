// Adapted from mirante-core tests/core/tst_write_back.cpp.
//
// Tests that serialise() of the loaded sample gives back each file's bytes,
// so unknown fields and the order of tab groups and items survive, and that
// toBytes() writes indented JSON with sorted keys. Unlike Mirante's test, this
// one compares bytes, not parsed JSON.
#include "core/Model.h"
#include "core/Store.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include <cstddef>
#include <map>

using namespace mirantepages;

namespace {

// Every file of a folder and its subfolders, by path relative to it.
std::map<QString, QByteArray> readFiles(const QString &folderPath)
{
    std::map<QString, QByteArray> files;
    const QDir root(folderPath);
    QDirIterator it(folderPath, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
            files.emplace(root.relativeFilePath(path), file.readAll());
    }
    return files;
}

template <typename T>
QStringList keys(const std::map<QString, T> &files)
{
    QStringList result;
    for (const auto &entry : files)
        result << entry.first;
    return result;
}

} // namespace

class TestWriteBack : public QObject
{
    Q_OBJECT

private slots:
    void sampleWritesBack_data();
    void sampleWritesBack();
    void everyFileHasSchemaVersion();
    void toBytesIsIndentedAndSorted();
};

void TestWriteBack::sampleWritesBack_data()
{
    QTest::addColumn<QString>("folder");
    QTest::newRow("source tree") << QStringLiteral(MP_SAMPLE_DIR);
    QTest::newRow("resources") << QStringLiteral(":/sample");
}

void TestWriteBack::sampleWritesBack()
{
    QFETCH(QString, folder);
    const std::map<QString, QByteArray> expected = readFiles(folder);
    QCOMPARE(expected.size(), std::size_t(15));

    Model model;
    QVERIFY(store::load(folder, model).problems.empty());
    const std::map<QString, QJsonObject> written = store::serialise(model);

    QCOMPARE(keys(written), keys(expected));
    for (const auto &[path, bytes] : expected) {
        const QByteArray actual = store::toBytes(written.at(path));
        if (actual != bytes) {
            qWarning().noquote() << "expected" << path << '\n' << bytes;
            qWarning().noquote() << "written" << path << '\n' << actual;
        }
        QVERIFY2(actual == bytes, qPrintable(path));
    }
}

void TestWriteBack::everyFileHasSchemaVersion()
{
    Model model;
    QVERIFY(store::load(QStringLiteral(MP_SAMPLE_DIR), model).problems.empty());
    for (const auto &[path, json] : store::serialise(model))
        QVERIFY2(json.value(QStringLiteral("schemaVersion")) == QJsonValue(1), qPrintable(path));
}

void TestWriteBack::toBytesIsIndentedAndSorted()
{
    QJsonObject json;
    json.insert(QStringLiteral("zeta"), 1);
    json.insert(QStringLiteral("alpha"),
                QJsonObject{{QStringLiteral("y"), true}, {QStringLiteral("b"), QStringLiteral("x")}});
    json.insert(QStringLiteral("Mid"), QJsonArray{2, 1});
    const QByteArray expected =
        "{\n"
        "    \"Mid\": [\n"
        "        2,\n"
        "        1\n"
        "    ],\n"
        "    \"alpha\": {\n"
        "        \"b\": \"x\",\n"
        "        \"y\": true\n"
        "    },\n"
        "    \"zeta\": 1\n"
        "}\n";
    QCOMPARE(store::toBytes(json), expected);
}

QTEST_GUILESS_MAIN(TestWriteBack)
#include "tst_write_back.moc"
