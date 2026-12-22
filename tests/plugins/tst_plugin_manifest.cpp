// Tests parseManifest() and isPluginId(): a full manifest, every required
// field missing, each rule's bad values, unknown fields kept, and the
// messages for a newer manifest format and a newer app version.
#include "plugins/PluginManifest.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace mirantepages;

namespace {

const QSet<QString> kFiles{QStringLiteral("index.html"), QStringLiteral("page.htm"), QStringLiteral("icon.svg"),
                           QStringLiteral("icon.png"), QStringLiteral("pages/other.html")};

PluginVersion appVersion() { return *PluginVersion::parse(QStringLiteral("1.5.0")); }

QJsonObject minimal()
{
    return QJsonObject{
        {QStringLiteral("manifestVersion"), 1},
        {QStringLiteral("id"), QStringLiteral("notes-board")},
        {QStringLiteral("name"), QStringLiteral("Notes board")},
        {QStringLiteral("version"), QStringLiteral("1.2.0")},
        {QStringLiteral("entry"), QStringLiteral("index.html")},
    };
}

ManifestResult parse(const QJsonObject &object)
{
    return parseManifest(QJsonDocument(object).toJson(), kFiles, appVersion());
}

ManifestResult parseWith(const QString &key, const QJsonValue &value)
{
    QJsonObject object = minimal();
    object.insert(key, value);
    return parse(object);
}

QJsonArray strings(const QStringList &values)
{
    QJsonArray array;
    for (const QString &value : values)
        array.append(value);
    return array;
}

} // namespace

class TestPluginManifest : public QObject {
    Q_OBJECT

private slots:
    void full()
    {
        QJsonObject object = minimal();
        object.insert(QStringLiteral("minAppVersion"), QStringLiteral("1.5.0"));
        object.insert(QStringLiteral("updateUrl"), QStringLiteral("https://example.com/notes-board/"));
        object.insert(QStringLiteral("icon"), QStringLiteral("icon.svg"));
        object.insert(QStringLiteral("hosts"), strings({QStringLiteral("api.example.com")}));
        object.insert(QStringLiteral("permissions"), strings({QStringLiteral("fetch"), QStringLiteral("secrets"), QStringLiteral("tabs"),
                                                                QStringLiteral("accounts")}));
        object.insert(QStringLiteral("later"), QJsonObject{{QStringLiteral("x"), 1}});

        const ManifestResult result = parse(object);
        QVERIFY2(result.manifest, qPrintable(result.error));
        QVERIFY(result.error.isEmpty());
        const PluginManifest &manifest = *result.manifest;
        QCOMPARE(manifest.manifestVersion, 1);
        QCOMPARE(manifest.id, QStringLiteral("notes-board"));
        QCOMPARE(manifest.name, QStringLiteral("Notes board"));
        QCOMPARE(manifest.version.toString(), QStringLiteral("1.2.0"));
        QVERIFY(manifest.minAppVersion);
        QCOMPARE(manifest.minAppVersion->toString(), QStringLiteral("1.5.0"));
        QCOMPARE(manifest.updateUrl, QUrl(QStringLiteral("https://example.com/notes-board/")));
        QCOMPARE(manifest.entry, QStringLiteral("index.html"));
        QCOMPARE(manifest.icon, QStringLiteral("icon.svg"));
        QCOMPARE(manifest.hosts, QStringList{QStringLiteral("api.example.com")});
        QCOMPARE(manifest.permissions,
                 (QStringList{QStringLiteral("fetch"), QStringLiteral("secrets"), QStringLiteral("tabs"),
                              QStringLiteral("accounts")}));
        // Unknown fields are kept.
        QCOMPARE(manifest.raw, object);
    }

    void optionalFieldsDefault()
    {
        const ManifestResult result = parse(minimal());
        QVERIFY2(result.manifest, qPrintable(result.error));
        QVERIFY(!result.manifest->minAppVersion);
        QVERIFY(result.manifest->updateUrl.isEmpty());
        QVERIFY(result.manifest->icon.isEmpty());
        QVERIFY(result.manifest->hosts.isEmpty());
        QVERIFY(result.manifest->permissions.isEmpty());
    }

    void requiredFieldMissing_data()
    {
        QTest::addColumn<QString>("field");
        for (const char *field : {"manifestVersion", "id", "name", "version", "entry"})
            QTest::newRow(field) << QString::fromLatin1(field);
    }

    void requiredFieldMissing()
    {
        QFETCH(QString, field);
        QJsonObject object = minimal();
        object.remove(field);
        const ManifestResult result = parse(object);
        QVERIFY(!result.manifest);
        QVERIFY2(result.error.contains(field), qPrintable(result.error));
    }

    void notAnObject()
    {
        for (const QByteArray &json : {QByteArray("not json"), QByteArray("[]"), QByteArray("1"), QByteArray()}) {
            const ManifestResult result = parseManifest(json, kFiles, appVersion());
            QVERIFY(!result.manifest);
            QVERIFY(!result.error.isEmpty());
        }
    }

    void newerManifestVersion_data()
    {
        QTest::addColumn<QJsonValue>("value");
        QTest::newRow("2") << QJsonValue(2);
        QTest::newRow("0") << QJsonValue(0);
        QTest::newRow("1.5") << QJsonValue(1.5);
        QTest::newRow("string") << QJsonValue(QStringLiteral("1"));
    }

    void newerManifestVersion()
    {
        QFETCH(QJsonValue, value);
        const ManifestResult result = parseWith(QStringLiteral("manifestVersion"), value);
        QVERIFY(!result.manifest);
        QVERIFY2(result.error.contains(QLatin1String("made for a newer Mirante Pages")), qPrintable(result.error));
    }

    void badField_data()
    {
        QTest::addColumn<QString>("field");
        QTest::addColumn<QJsonValue>("value");
        const auto row = [](const char *name, const char *field, const QJsonValue &value) {
            QTest::newRow(name) << QString::fromLatin1(field) << value;
        };
        row("id upper case", "id", QStringLiteral("Notes"));
        row("id leading dash", "id", QStringLiteral("-notes"));
        row("id underscore", "id", QStringLiteral("notes_board"));
        row("id space", "id", QStringLiteral("notes board"));
        row("id empty", "id", QString());
        row("id 65 characters", "id", QString(65, u'a'));
        row("id number", "id", 5);
        row("name empty", "name", QString());
        row("name blank", "name", QStringLiteral("   "));
        row("name 81 characters", "name", QString(81, u'n'));
        row("name number", "name", 5);
        row("version not semver", "version", QStringLiteral("1.0"));
        row("version leading zero", "version", QStringLiteral("1.02.0"));
        row("version number", "version", 1);
        row("minAppVersion not semver", "minAppVersion", QStringLiteral("1.5"));
        row("updateUrl http", "updateUrl", QStringLiteral("http://example.com/"));
        row("updateUrl not a url", "updateUrl", QStringLiteral("https://"));
        row("updateUrl too long", "updateUrl",
            QStringLiteral("https://example.com/") + QString(2049 - 20, u'a'));
        row("updateUrl number", "updateUrl", 5);
        row("entry missing file", "entry", QStringLiteral("missing.html"));
        row("entry not html", "entry", QStringLiteral("icon.svg"));
        row("entry htm", "entry", QStringLiteral("page.htm"));
        row("icon missing file", "icon", QStringLiteral("missing.svg"));
        row("icon not svg or png", "icon", QStringLiteral("index.html"));
        row("hosts not an array", "hosts", QStringLiteral("api.example.com"));
        row("hosts with port", "hosts", strings({QStringLiteral("api.example.com:443")}));
        row("hosts with scheme", "hosts", strings({QStringLiteral("https://api.example.com")}));
        row("hosts with path", "hosts", strings({QStringLiteral("api.example.com/v1")}));
        row("hosts upper case", "hosts", strings({QStringLiteral("API.example.com")}));
        row("hosts wildcard", "hosts", strings({QStringLiteral("*.example.com")}));
        row("hosts without dot", "hosts", strings({QStringLiteral("localhost")}));
        row("hosts not a string", "hosts", QJsonArray{5});
        QJsonArray tooMany;
        for (int i = 0; i < 33; ++i)
            tooMany.append(QStringLiteral("h%1.example.com").arg(i));
        row("hosts 33", "hosts", tooMany);
        row("permissions unknown", "permissions", strings({QStringLiteral("fetch"), QStringLiteral("addItems")}));
        row("permissions not an array", "permissions", QStringLiteral("fetch"));
        row("permissions not a string", "permissions", QJsonArray{1});
    }

    void badField()
    {
        QFETCH(QString, field);
        QFETCH(QJsonValue, value);
        const ManifestResult result = parseWith(field, value);
        QVERIFY(!result.manifest);
        QVERIFY(!result.error.isEmpty());
    }

    void goodField_data()
    {
        QTest::addColumn<QString>("field");
        QTest::addColumn<QJsonValue>("value");
        const auto row = [](const char *name, const char *field, const QJsonValue &value) {
            QTest::newRow(name) << QString::fromLatin1(field) << value;
        };
        row("id 64 characters", "id", QString(64, u'a'));
        row("id digits and dashes", "id", QStringLiteral("0-notes--2"));
        row("name 80 characters", "name", QString(80, u'n'));
        row("version pre-release", "version", QStringLiteral("2.0.0-beta.1+abc"));
        row("minAppVersion equal", "minAppVersion", QStringLiteral("1.5.0"));
        row("minAppVersion older", "minAppVersion", QStringLiteral("1.0.0"));
        row("minAppVersion pre-release", "minAppVersion", QStringLiteral("1.5.0-rc.1"));
        row("updateUrl 2048 characters", "updateUrl",
            QStringLiteral("https://example.com/") + QString(2048 - 20, u'a'));
        row("entry in a folder", "entry", QStringLiteral("pages/other.html"));
        row("icon png", "icon", QStringLiteral("icon.png"));
        row("hosts empty", "hosts", QJsonArray());
        QJsonArray thirtyTwo;
        for (int i = 0; i < 32; ++i)
            thirtyTwo.append(QStringLiteral("h%1.example.com").arg(i));
        row("hosts 32", "hosts", thirtyTwo);
        row("hosts digits and dashes", "hosts", strings({QStringLiteral("api-2.example.com"), QStringLiteral("10.0.0.1")}));
        row("permissions empty", "permissions", QJsonArray());
    }

    void goodField()
    {
        QFETCH(QString, field);
        QFETCH(QJsonValue, value);
        const ManifestResult result = parseWith(field, value);
        QVERIFY2(result.manifest, qPrintable(result.error));
    }

    void nameTrimmed()
    {
        const ManifestResult result = parseWith(QStringLiteral("name"), QStringLiteral("  Notes board \n"));
        QVERIFY2(result.manifest, qPrintable(result.error));
        QCOMPARE(result.manifest->name, QStringLiteral("Notes board"));
    }

    void newerAppVersionNeeded()
    {
        const ManifestResult result = parseWith(QStringLiteral("minAppVersion"), QStringLiteral("1.6.0"));
        QVERIFY(!result.manifest);
        QVERIFY2(result.error.contains(QLatin1String("needs Mirante Pages 1.6.0 or later")), qPrintable(result.error));
    }

    void pluginIds_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<bool>("valid");
        QTest::newRow("letters") << QStringLiteral("notes") << true;
        QTest::newRow("digit first") << QStringLiteral("2notes") << true;
        QTest::newRow("dashes") << QStringLiteral("a--b-") << true;
        QTest::newRow("one character") << QStringLiteral("a") << true;
        QTest::newRow("64 characters") << QString(64, u'a') << true;
        QTest::newRow("65 characters") << QString(65, u'a') << false;
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("dash first") << QStringLiteral("-a") << false;
        QTest::newRow("upper case") << QStringLiteral("Notes") << false;
        QTest::newRow("dot") << QStringLiteral("a.b") << false;
        QTest::newRow("slash") << QStringLiteral("a/b") << false;
        QTest::newRow("non-ASCII") << QStringLiteral("café") << false;
    }

    void pluginIds()
    {
        QFETCH(QString, id);
        QFETCH(bool, valid);
        QCOMPARE(isPluginId(id), valid);
    }
};

QTEST_GUILESS_MAIN(TestPluginManifest)
#include "tst_plugin_manifest.moc"
