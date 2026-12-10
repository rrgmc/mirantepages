// Tests PluginVersion: valid and invalid versions by the SemVer 2.0.0
// grammar, the precedence examples of the SemVer specification, and build
// metadata kept in toString() but ignored in comparisons.
#include "plugins/PluginVersion.h"

#include <QTest>

using namespace mirantepages;

namespace {

PluginVersion version(const QString &text)
{
    const std::optional<PluginVersion> parsed = PluginVersion::parse(text);
    if (!parsed)
        qFatal("not a version: %s", qPrintable(text));
    return *parsed;
}

} // namespace

class TestPluginVersion : public QObject {
    Q_OBJECT

private slots:
    void valid_data()
    {
        QTest::addColumn<QString>("text");
        for (const char *text :
             {"0.0.0", "1.2.3", "10.20.30", "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-0.3.7", "1.0.0-x.7.z.92",
              "1.0.0-x-y-z.--", "1.0.0+20130313144700", "1.0.0-beta+exp.sha.5114f85", "1.0.0+21AF26D3----117B344092BD",
              "1.0.0-0A.is.legal", "18446744073709551615.18446744073709551615.18446744073709551615",
              "1.0.0-18446744073709551615"})
            QTest::newRow(text) << QString::fromLatin1(text);
        // Exactly 64 characters.
        QTest::newRow("64 characters") << QStringLiteral("1.0.0-") + QString(58, u'a');
    }

    void valid()
    {
        QFETCH(QString, text);
        const std::optional<PluginVersion> parsed = PluginVersion::parse(text);
        QVERIFY(parsed);
        QCOMPARE(parsed->toString(), text);
    }

    void invalid_data()
    {
        QTest::addColumn<QString>("text");
        for (const char *text : {"", "1", "1.2", "1.2.3.4", "01.2.3", "1.02.3", "1.2.03", "1.2.3-", "1.2.3+",
                                 "1.2.3-01", "1.2.3-a..b", "1.2.3-.a", "1.2.3+a..b", "1.2.3+a+b", "1.2.3-a_b",
                                 "1.2.3+a_b", "v1.2.3", " 1.2.3", "1.2.3 ", "1.2.-3", "-1.2.3", "1..3", "a.b.c",
                                 "1.2.3-é", "18446744073709551616.0.0", "0.18446744073709551616.0",
                                 "0.0.18446744073709551616", "1.0.0-18446744073709551616"})
            QTest::newRow(text) << QString::fromUtf8(text);
        QTest::newRow("65 characters") << QStringLiteral("1.0.0-") + QString(59, u'a');
    }

    void invalid()
    {
        QFETCH(QString, text);
        QVERIFY(!PluginVersion::parse(text));
    }

    // The example of the SemVer specification, in order, then the release
    // numbers.
    void precedence()
    {
        const QStringList ordered{
            QStringLiteral("1.0.0-alpha"),  QStringLiteral("1.0.0-alpha.1"), QStringLiteral("1.0.0-alpha.beta"),
            QStringLiteral("1.0.0-beta"),   QStringLiteral("1.0.0-beta.2"),  QStringLiteral("1.0.0-beta.11"),
            QStringLiteral("1.0.0-rc.1"),   QStringLiteral("1.0.0"),         QStringLiteral("1.9.0"),
            QStringLiteral("1.10.0"),       QStringLiteral("1.10.1"),        QStringLiteral("2.0.0"),
            QStringLiteral("2.1.0"),        QStringLiteral("2.1.1"),         QStringLiteral("10.0.0"),
        };
        for (qsizetype i = 0; i < ordered.size(); ++i) {
            for (qsizetype j = 0; j < ordered.size(); ++j) {
                const PluginVersion a = version(ordered.at(i));
                const PluginVersion b = version(ordered.at(j));
                QCOMPARE(a < b, i < j);
                QCOMPARE(a == b, i == j);
                QCOMPARE(a > b, i > j);
            }
        }
    }

    // Numbers before text, numbers compared as numbers, a shorter list
    // first.
    void preReleaseIdentifiers()
    {
        QVERIFY(version(QStringLiteral("1.0.0-2")) < version(QStringLiteral("1.0.0-10")));
        QVERIFY(version(QStringLiteral("1.0.0-99")) < version(QStringLiteral("1.0.0-a")));
        QVERIFY(version(QStringLiteral("1.0.0-B")) < version(QStringLiteral("1.0.0-a")));
        QVERIFY(version(QStringLiteral("1.0.0-a")) < version(QStringLiteral("1.0.0-a.0")));
        QVERIFY(version(QStringLiteral("1.0.0-a-b")) > version(QStringLiteral("1.0.0-a")));
    }

    void buildMetadataIgnoredInComparisons()
    {
        const PluginVersion a = version(QStringLiteral("1.2.0+a"));
        const PluginVersion b = version(QStringLiteral("1.2.0+b"));
        QVERIFY(a == b);
        QVERIFY(!(a < b));
        QVERIFY(!(b < a));
        QVERIFY(a == version(QStringLiteral("1.2.0")));
        QCOMPARE(a.toString(), QStringLiteral("1.2.0+a"));
        QVERIFY(version(QStringLiteral("1.2.0-rc.1+x")) < version(QStringLiteral("1.2.0+x")));
    }
};

QTEST_GUILESS_MAIN(TestPluginVersion)
#include "tst_plugin_version.moc"
