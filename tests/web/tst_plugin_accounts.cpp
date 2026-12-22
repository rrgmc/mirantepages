// Tests PluginAccounts on FakeSecretStore and a temporary settings file:
// adding, editing and removing; that the token stays out of the settings and
// is asked for again with a new host; the workspaces apart; a key store that
// fails; and that accounts are not a plugin's secrets. See decision 0106.
#include "web/PluginAccounts.h"

#include "core/DeviceSettings.h"
#include "plugins/PluginManifest.h"
#include "../support/FakeSecretStore.h"

#include <QFile>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <optional>

using namespace mirantepages;

namespace {

const QString kWs = QStringLiteral("ws-1");
const QString kToken = QStringLiteral("secret-token-1");

PluginAccount github(const QStringList &owners = {})
{
    PluginAccount account;
    account.name = QStringLiteral("GitHub");
    account.host = QStringLiteral("api.github.com");
    account.owners = owners;
    return account;
}

} // namespace

class TestPluginAccounts : public QObject {
    Q_OBJECT

    struct Fixture {
        QTemporaryDir dir;
        QString file = dir.filePath(QStringLiteral("settings.ini"));
        DeviceSettings settings{file};
        FakeSecretStore store;
        PluginSecrets secrets{store, settings};
        PluginAccounts accounts{secrets, settings};
    };
    std::unique_ptr<Fixture> f;

    // The error of a save; "none" when it never answers.
    QString save(const PluginAccount &account, const std::optional<QString> &token, const QString &ws = kWs)
    {
        std::optional<QString> error;
        f->accounts.save(ws, account, token, this, [&](const QString &e) { error = e; });
        return QTest::qWaitFor([&] { return error.has_value(); }) ? *error : QStringLiteral("none");
    }

    QString remove(const QString &id)
    {
        std::optional<QString> error;
        f->accounts.remove(kWs, id, this, [&](const QString &e) { error = e; });
        return QTest::qWaitFor([&] { return error.has_value(); }) ? *error : QStringLiteral("none");
    }

    QString tokenOf(const QString &id)
    {
        std::optional<SecretAnswer> answer;
        f->accounts.token(kWs, id, this, [&](const SecretAnswer &a) { answer = a; });
        return QTest::qWaitFor([&] { return answer.has_value(); }) ? answer->value.value_or(QString())
                                                                    : QStringLiteral("none");
    }

private slots:
    void init() { f = std::make_unique<Fixture>(); }
    void cleanup() { f.reset(); }

    void addEditRemove()
    {
        QSignalSpy changed(&f->accounts, &PluginAccounts::changed);
        QCOMPARE(save(github(), kToken), QString());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(1).toStringList(), QStringList{QStringLiteral("api.github.com")});
        QCOMPARE(f->accounts.accounts(kWs).size(), size_t(1));
        PluginAccount kept = f->accounts.accounts(kWs).front();
        QVERIFY(!kept.id.isEmpty());
        QCOMPARE(tokenOf(kept.id), kToken);

        // Without a token, the kept one stays.
        kept.name = QStringLiteral("Work");
        kept.owners = {QStringLiteral("acme")};
        QCOMPARE(save(kept, std::nullopt), QString());
        QCOMPARE(f->accounts.accounts(kWs).size(), size_t(1));
        QCOMPARE(f->accounts.accounts(kWs).front().name, QStringLiteral("Work"));
        QCOMPARE(tokenOf(kept.id), kToken);
        QCOMPARE(save(kept, QStringLiteral("other")), QString());
        QCOMPARE(tokenOf(kept.id), QStringLiteral("other"));

        QCOMPARE(remove(kept.id), QString());
        QVERIFY(f->accounts.accounts(kWs).empty());
        QVERIFY(f->store.values.isEmpty());
        QCOMPARE(changed.count(), 4);
    }

    void refusals()
    {
        QVERIFY(!save(github(), std::nullopt).isEmpty());
        QVERIFY(!save(github(), QStringLiteral("a\nb")).isEmpty());
        QVERIFY(!save(github(), kToken, QString()).isEmpty());
        QCOMPARE(save(github(), kToken), QString());
        QVERIFY(!save(github(), kToken).isEmpty());   // a second default
        QCOMPARE(f->accounts.accounts(kWs).size(), size_t(1));
        QCOMPARE(f->store.values.size(), 1);

        // The token never goes to a host it was not typed for.
        PluginAccount moved = f->accounts.accounts(kWs).front();
        moved.host = QStringLiteral("evil.example.com");
        QVERIFY(!save(moved, std::nullopt).isEmpty());
        QCOMPARE(f->accounts.accounts(kWs).front().host, QStringLiteral("api.github.com"));
        QSignalSpy changed(&f->accounts, &PluginAccounts::changed);
        QCOMPARE(save(moved, QStringLiteral("new")), QString());
        QCOMPARE(changed.at(0).at(1).toStringList(),
                 (QStringList{QStringLiteral("evil.example.com"), QStringLiteral("api.github.com")}));
    }

    void tokenStaysOutOfTheSettings()
    {
        {
            DeviceSettings settings(f->file);
            PluginSecrets secrets(f->store, settings);
            PluginAccounts accounts(secrets, settings);
            bool done = false;
            accounts.save(kWs, github(), kToken, this, [&](const QString &) { done = true; });
            QTRY_VERIFY(done);
        }
        QFile file(f->file);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        QVERIFY(text.contains("api.github.com"));
        QVERIFY(!text.contains(kToken.toUtf8()));
    }

    void workspacesApart()
    {
        QCOMPARE(save(github(), kToken), QString());
        QVERIFY(f->accounts.accounts(QStringLiteral("ws-2")).empty());
        QVERIFY(f->accounts.accounts(QString()).empty());
        QCOMPARE(save(github(), QStringLiteral("two"), QStringLiteral("ws-2")), QString());
        QCOMPARE(tokenOf(f->accounts.accounts(kWs).front().id), kToken);
    }

    void keyStoreFails()
    {
        const QRegularExpression log(QStringLiteral("key store.*FakeSecretStore is unavailable"));
        f->store.unavailable = true;
        QTest::ignoreMessage(QtWarningMsg, log);
        QVERIFY(!save(github(), kToken).isEmpty());
        QVERIFY(f->accounts.accounts(kWs).empty());

        f->store.unavailable = false;
        QCOMPARE(save(github(), kToken), QString());
        f->store.unavailable = true;
        QTest::ignoreMessage(QtWarningMsg, log);
        QVERIFY(!remove(f->accounts.accounts(kWs).front().id).isEmpty());
        QCOMPARE(f->accounts.accounts(kWs).size(), size_t(1));
    }

    void notAPluginsSecrets()
    {
        QCOMPARE(save(github(), kToken), QString());
        QVERIFY(f->secrets.pluginsWithSecrets().isEmpty());
        QVERIFY(!isPluginId(PluginSecrets::accountsOwner()));
    }

    void ownerGoneStillSaves()
    {
        auto owner = std::make_unique<QObject>();
        bool answered = false;
        f->accounts.save(kWs, github(), kToken, owner.get(), [&](const QString &) { answered = true; });
        owner.reset();
        QTRY_COMPARE(f->accounts.accounts(kWs).size(), size_t(1));
        QTest::qWait(20);
        QVERIFY(!answered);
    }
};

QTEST_GUILESS_MAIN(TestPluginAccounts)
#include "tst_plugin_accounts.moc"
