// Tests PluginAccountRules: which account a request uses, by host and owner;
// what an account may hold and which accounts may stand beside each other;
// what the user typed as a host or as owners; the header that carries the
// token; and the form device settings keep. See decision 0106.
#include "plugins/PluginAccountRules.h"

#include <QJsonObject>
#include <QTest>

using namespace mirantepages;
using namespace mirantepages::plugins;

namespace {

const QString kHost = QStringLiteral("api.github.com");

PluginAccount account(const QString &id, const QStringList &owners = {}, const QString &host = kHost)
{
    PluginAccount result;
    result.id = id;
    result.name = id;
    result.host = host;
    result.owners = owners;
    return result;
}

} // namespace

class TestPluginAccountRules : public QObject {
    Q_OBJECT

private slots:
    void accountForOwner_data()
    {
        QTest::addColumn<QString>("host");
        QTest::addColumn<QString>("owner");
        QTest::addColumn<QString>("id");   // empty for none
        const QString gitlab = QStringLiteral("gitlab.com");
        QTest::newRow("listed") << kHost << QStringLiteral("acme") << QStringLiteral("work");
        QTest::newRow("another case") << kHost << QStringLiteral("ACME") << QStringLiteral("work");
        QTest::newRow("below it") << kHost << QStringLiteral("acme/infra") << QStringLiteral("work");
        QTest::newRow("longest") << kHost << QStringLiteral("acme/secret/x") << QStringLiteral("secret");
        QTest::newRow("only starts the same") << kHost << QStringLiteral("acme-labs") << QStringLiteral("personal");
        QTest::newRow("unlisted") << kHost << QStringLiteral("someone") << QStringLiteral("personal");
        QTest::newRow("no owner") << kHost << QString() << QStringLiteral("personal");
        QTest::newRow("no default") << gitlab << QStringLiteral("someone") << QString();
        QTest::newRow("no default, no owner") << gitlab << QString() << QString();
        QTest::newRow("no default, listed") << gitlab << QStringLiteral("team") << QStringLiteral("lab");
        QTest::newRow("other host") << QStringLiteral("example.com") << QStringLiteral("acme") << QString();
    }

    void accountForOwner()
    {
        QFETCH(QString, host);
        QFETCH(QString, owner);
        QFETCH(QString, id);
        const std::vector<PluginAccount> accounts{
            account(QStringLiteral("work"), {QStringLiteral("other"), QStringLiteral("Acme")}),
            account(QStringLiteral("secret"), {QStringLiteral("acme/secret")}),
            account(QStringLiteral("personal")),
            account(QStringLiteral("lab"), {QStringLiteral("team")}, QStringLiteral("gitlab.com")),
        };
        const PluginAccount *found = accountFor(accounts, host, owner);
        QCOMPARE(found ? found->id : QString(), id);
    }

    void typedTexts()
    {
        QCOMPARE(accountHost(QStringLiteral(" API.GitHub.com ")), kHost);
        QCOMPARE(accountHost(QStringLiteral("https://GitLab.com/acme")), QStringLiteral("gitlab.com"));
        QCOMPARE(accountOwners(QStringLiteral(" acme, @me ,,/group/sub/\nACME")),
                 (QStringList{QStringLiteral("acme"), QStringLiteral("me"), QStringLiteral("group/sub")}));
        QVERIFY(accountOwners(QStringLiteral(" , ")).isEmpty());
    }

    void problems()
    {
        const std::vector<PluginAccount> others{account(QStringLiteral("personal")),
                                                account(QStringLiteral("work"), {QStringLiteral("acme")})};
        QCOMPARE(accountProblem(account(QStringLiteral("x"), {QStringLiteral("new")}), others), QString());
        QCOMPARE(accountProblem(account(QStringLiteral("x"), {}, QStringLiteral("gitlab.com")), others), QString());
        // An account does not stand in its own way.
        QCOMPARE(accountProblem(others[0], others), QString());
        QCOMPARE(accountProblem(others[1], others), QString());

        QVERIFY(accountProblem(account(QStringLiteral("x")), others).contains(QStringLiteral("personal")));
        QVERIFY(accountProblem(account(QStringLiteral("x"), {QStringLiteral("ACME")}), others)
                    .contains(QStringLiteral("work")));
        // Below another's owner is fine: the longest match wins.
        QCOMPARE(accountProblem(account(QStringLiteral("x"), {QStringLiteral("acme/infra")}), others), QString());

        PluginAccount bad = account(QStringLiteral("x"), {QStringLiteral("new")});
        bad.name = QStringLiteral("  ");
        QVERIFY(!accountProblem(bad, {}).isEmpty());
        bad = account(QStringLiteral("x"), {}, QStringLiteral("localhost"));
        QVERIFY(!accountProblem(bad, {}).isEmpty());
        bad = account(QStringLiteral("x"), {}, QStringLiteral("api.github.com:8443"));
        QVERIFY(!accountProblem(bad, {}).isEmpty());
        for (const QString &header : {QStringLiteral("Cookie"), QStringLiteral("Host"), QStringLiteral("a b"),
                                      QStringLiteral("X: y")}) {
            bad = account(QStringLiteral("x"));
            bad.header = header;
            QVERIFY2(!accountProblem(bad, {}).isEmpty(), qPrintable(header));
        }

        std::vector<PluginAccount> full;
        for (int i = 0; i < kMaxAccounts; ++i)
            full.push_back(account(QString::number(i), {QStringLiteral("o%1").arg(i)}));
        QVERIFY(!accountProblem(account(QStringLiteral("x")), full).isEmpty());
        QCOMPARE(accountProblem(full[3], full), QString());
    }

    void tokens()
    {
        QCOMPARE(accountTokenProblem(QStringLiteral("abc")), QString());
        QVERIFY(!accountTokenProblem({}).isEmpty());
        QVERIFY(!accountTokenProblem(QStringLiteral("a\r\nX-Other: 1")).isEmpty());
        QVERIFY(!accountTokenProblem(QString(kMaxAccountToken + 1, u'a')).isEmpty());
    }

    void headers()
    {
        PluginAccount one = account(QStringLiteral("x"));
        QCOMPARE(accountHeader(one, QStringLiteral("abc")),
                 (std::pair<QByteArray, QByteArray>("Authorization", "Bearer abc")));
        one.header = QStringLiteral("PRIVATE-TOKEN");
        QCOMPARE(accountHeader(one, QStringLiteral("abc")),
                 (std::pair<QByteArray, QByteArray>("PRIVATE-TOKEN", "abc")));
    }

    void jsonRoundTrip()
    {
        PluginAccount one = account(QStringLiteral("a"), {QStringLiteral("acme"), QStringLiteral("me")});
        one.header = QStringLiteral("PRIVATE-TOKEN");
        const QJsonArray json = accountsToJson({one, account(QStringLiteral("b"))});
        const std::vector<PluginAccount> read = accountsFromJson(json);
        QCOMPARE(read.size(), size_t(2));
        QCOMPARE(read[0].id, one.id);
        QCOMPARE(read[0].name, one.name);
        QCOMPARE(read[0].host, one.host);
        QCOMPARE(read[0].owners, one.owners);
        QCOMPARE(read[0].header, one.header);
        QVERIFY(read[1].isDefault());

        // What breaks a rule is skipped; the rest stays.
        QJsonArray damaged = json;
        damaged.prepend(3);
        damaged.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("c")}});
        damaged.append(json.at(1));   // a second default
        QCOMPARE(accountsFromJson(damaged).size(), size_t(2));
    }
};

QTEST_GUILESS_MAIN(TestPluginAccountRules)
#include "tst_plugin_account_rules.moc"
