// Tests the names the app, the host and the extension agree on: the server
// name from odd user names, the host's executable name, and the extension id,
// which must follow from the key in extension/manifest.json.
#include "host/ExtensionNames.h"
#include "platform/base/AppLauncher.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace mirantepages;

class TestExtensionNames : public QObject {
    Q_OBJECT
private slots:
    void serverNameFor_data()
    {
        QTest::addColumn<QString>("user");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("rangel") << QStringLiteral("mirantepages-rangel");
        QTest::newRow("allowed signs") << QStringLiteral("a.b_c-D9") << QStringLiteral("mirantepages-a.b_c-D9");
        QTest::newRow("space") << QStringLiteral("John Smith") << QStringLiteral("mirantepages-John_Smith");
        QTest::newRow("domain") << QStringLiteral("CORP\\john") << QStringLiteral("mirantepages-CORP_john");
        QTest::newRow("slashes") << QStringLiteral("../a/b") << QStringLiteral("mirantepages-.._a_b");
        QTest::newRow("accents") << QStringLiteral("José") << QStringLiteral("mirantepages-Jos_");
        QTest::newRow("emoji") << QStringLiteral("a\U0001F600b") << QStringLiteral("mirantepages-a__b");
        QTest::newRow("empty") << QString() << QStringLiteral("mirantepages-user");
    }

    void serverNameFor()
    {
        QFETCH(QString, user);
        QFETCH(QString, expected);
        QCOMPARE(extension::serverNameFor(user), expected);
    }

    void serverNameUsesTheEnvironment()
    {
        const QByteArray oldUser = qgetenv("USER");
        const QByteArray oldUserName = qgetenv("USERNAME");
        const bool hadUser = qEnvironmentVariableIsSet("USER");
        const bool hadUserName = qEnvironmentVariableIsSet("USERNAME");

        qputenv("USER", "first one");
        qputenv("USERNAME", "second");
        QCOMPARE(extension::serverName(), QStringLiteral("mirantepages-first_one"));
        qunsetenv("USER");
        QCOMPARE(extension::serverName(), QStringLiteral("mirantepages-second"));
        qunsetenv("USERNAME");
        QCOMPARE(extension::serverName(), QStringLiteral("mirantepages-user"));

        if (hadUser)
            qputenv("USER", oldUser);
        if (hadUserName)
            qputenv("USERNAME", oldUserName);
    }

    void hostExecutableName()
    {
        // The suffix is tested in tests/platform/tst_app_launcher_<system>.cpp.
        QCOMPARE(extension::hostExecutableName(), QStringLiteral("mirantepages-host") + platform::executableSuffix());
    }

    // Chrome makes an extension's id from its public key: the first 32 hex
    // digits of the SHA-256 of the key, with 0-f written as a-p.
    void extensionIdFollowsFromTheKey()
    {
        QFile file(QDir(QStringLiteral(MP_EXTENSION_DIR)).filePath(QStringLiteral("manifest.json")));
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.fileName()));
        const QJsonObject manifest = QJsonDocument::fromJson(file.readAll()).object();
        const QByteArray key = QByteArray::fromBase64(manifest.value(QStringLiteral("key")).toString().toLatin1(),
                                                      QByteArray::AbortOnBase64DecodingErrors);
        QVERIFY(!key.isEmpty());

        const QByteArray hex = QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(32);
        QByteArray id;
        for (const char c : hex) {
            const int digit = (c >= '0' && c <= '9') ? c - '0' : c - 'a' + 10;
            id.append(static_cast<char>('a' + digit));
        }
        QCOMPARE(id, QByteArray(extension::kExtensionId));
    }

    void hostName()
    {
        QCOMPARE(QByteArray(extension::kHostName), QByteArray("com.rrgmc.mirantepages"));
        QCOMPARE(extension::kProtocol, 1);
    }
};

QTEST_GUILESS_MAIN(TestExtensionNames)
#include "tst_extension_names.moc"
