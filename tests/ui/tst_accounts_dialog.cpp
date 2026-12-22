// Tests AccountsDialog and AccountDialog over FakeSecretStore: the rows and
// the plugins that may use an account; adding, editing without showing the
// token, and removing, asked first; problems shown in place; and what a
// plugin's request starts with, for no account, the host's default and an
// account with other owners. See docs/ui.md#accounts.
#include "core/DeviceSettings.h"
#include "plugins/PluginLibrary.h"
#include "ui/AccountDialog.h"
#include "ui/AccountsDialog.h"
#include "web/PluginAccounts.h"
#include "../support/FakeSecretStore.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <functional>
#include <memory>

using namespace mirantepages;

namespace {

const QString kWs = QStringLiteral("ws-1");
const QString kHost = QStringLiteral("api.github.com");

QLineEdit *field(QDialog &dialog, const char *name)
{
    return dialog.findChild<QLineEdit *>(QLatin1String(name));
}

QStringList columns(const QTreeWidget *tree, int row)
{
    QStringList result;
    for (int column = 0; column < tree->columnCount(); ++column)
        result << tree->topLevelItem(row)->text(column);
    return result;
}

} // namespace

class TestAccountsDialog : public QObject {
    Q_OBJECT

    struct Fixture {
        QTemporaryDir dir;
        DeviceSettings settings{dir.filePath(QStringLiteral("settings.ini"))};
        PluginLibrary library{dir.filePath(QStringLiteral("plugins.d")), settings,
                              *PluginVersion::parse(QStringLiteral("1.0.0"))};
        FakeSecretStore store;
        PluginSecrets secrets{store, settings};
        PluginAccounts accounts{secrets, settings};
    };
    std::unique_ptr<Fixture> f;

    void add(const QString &name, const QStringList &owners = {})
    {
        PluginAccount account;
        account.name = name;
        account.host = kHost;
        account.owners = owners;
        std::optional<QString> error;
        f->accounts.save(kWs, account, name + QStringLiteral("-token"), this, [&](const QString &e) { error = e; });
        QTRY_VERIFY(error.has_value());
        QCOMPARE(*error, QString());
    }

    AccountRequest request(const QString &owner = {})
    {
        AccountRequest result;
        result.workspaceId = kWs;
        result.pluginName = QStringLiteral("CI <b>Status</b>");
        result.host = kHost;
        result.owner = owner;
        result.name = QStringLiteral("GitHub");
        return result;
    }

    static void accept(QDialog &dialog)
    {
        dialog.accept();
        QTRY_COMPARE(dialog.result(), int(QDialog::Accepted));
    }

private slots:
    void init()
    {
        f = std::make_unique<Fixture>();
        f->secrets.setWorkspace(kWs);
    }
    void cleanup() { f.reset(); }

    void listAddEditRemove()
    {
        // A debugging plugin that may use accounts at the host.
        const QString folder = f->dir.filePath(QStringLiteral("ci"));
        QVERIFY(QDir().mkpath(folder));
        QFile manifest(folder + QStringLiteral("/manifest.json"));
        QVERIFY(manifest.open(QIODevice::WriteOnly));
        manifest.write(R"({"manifestVersion": 1, "id": "ci", "name": "CI", "version": "1.0.0", "entry": "index.html",
                          "hosts": ["api.github.com"], "permissions": ["fetch", "accounts"]})");
        manifest.close();
        QFile page(folder + QStringLiteral("/index.html"));
        QVERIFY(page.open(QIODevice::WriteOnly));
        page.write("<p>");
        page.close();
        f->library.setDeveloperMode(true);
        f->library.setEnabled(true);
        QTRY_VERIFY(!f->library.isReading());
        QCOMPARE(f->library.addDebugFolder(folder), QString());

        AccountsDialog dialog(f->accounts, f->library);
        auto *list = dialog.findChild<QTreeWidget *>(QStringLiteral("accounts"));
        QVERIFY(list);
        QCOMPARE(list->topLevelItemCount(), 0);
        QVERIFY(!dialog.findChild<QPushButton *>(QStringLiteral("editAccount"))->isEnabled());

        dialog.setExec([](QDialog &shown) {
            field(shown, "accountName")->setText(QStringLiteral("GitHub (work)"));
            field(shown, "accountHost")->setText(QStringLiteral("https://API.github.com/"));
            field(shown, "accountOwners")->setText(QStringLiteral("acme, other"));
            field(shown, "accountToken")->setText(QStringLiteral(" abc \n"));
            accept(shown);
            return true;
        });
        dialog.addAccount();
        QTRY_COMPARE(list->topLevelItemCount(), 1);
        QCOMPARE(columns(list, 0), (QStringList{QStringLiteral("GitHub (work)"), kHost, QStringLiteral("acme, other"),
                                                QStringLiteral("CI")}));
        QCOMPARE(f->store.values.values(), QStringList{QStringLiteral("abc")});

        const QString id = f->accounts.accounts(kWs).front().id;
        dialog.setExec([](QDialog &shown) {
            [&] { QCOMPARE(field(shown, "accountToken")->text(), QString()); }();
            [&] { QCOMPARE(field(shown, "accountToken")->echoMode(), QLineEdit::Password); }();
            field(shown, "accountOwners")->clear();
            accept(shown);
            return true;
        });
        dialog.editAccount(id);
        QTRY_COMPARE(columns(list, 0).at(2), QStringLiteral("Default"));
        QCOMPARE(f->store.values.values(), QStringList{QStringLiteral("abc")});

        bool answer = false;
        QStringList questions;
        dialog.setConfirm([&](const QString &question) {
            questions << question;
            return answer;
        });
        dialog.removeAccount(id);
        QTest::qWait(20);
        QCOMPARE(list->topLevelItemCount(), 1);
        answer = true;
        dialog.removeAccount(id);
        QTRY_COMPARE(list->topLevelItemCount(), 0);
        QCOMPARE(questions.size(), 2);
        QVERIFY(questions.first().contains(QStringLiteral("GitHub (work)")));
        QVERIFY(f->store.values.isEmpty());
    }

    void problemsStayInTheDialog()
    {
        add(QStringLiteral("Personal"));
        AccountDialog dialog(f->accounts, kWs, std::nullopt);
        auto *message = dialog.findChild<QLabel *>(QStringLiteral("accountMessage"));
        field(dialog, "accountName")->setText(QStringLiteral("Second"));
        field(dialog, "accountHost")->setText(kHost);
        field(dialog, "accountToken")->setText(QStringLiteral("x"));
        dialog.accept();
        QTRY_VERIFY(message->text().contains(QStringLiteral("Personal")));
        QVERIFY(dialog.result() != QDialog::Accepted);
        QCOMPARE(f->accounts.accounts(kWs).size(), size_t(1));

        // Another header needs its name.
        field(dialog, "accountOwners")->setText(QStringLiteral("acme"));
        dialog.findChild<QComboBox *>(QStringLiteral("accountSentAs"))->setCurrentIndex(1);
        dialog.accept();
        QVERIFY(message->text().contains(QStringLiteral("header")));
        field(dialog, "accountHeader")->setText(QStringLiteral("PRIVATE-TOKEN"));
        accept(dialog);
        QCOMPARE(f->accounts.accounts(kWs).back().header, QStringLiteral("PRIVATE-TOKEN"));
    }

    void requestWithoutAccounts()
    {
        AccountRequest asked = request(QStringLiteral("acme"));
        asked.header = QStringLiteral("PRIVATE-TOKEN");
        asked.help = QStringLiteral("Use <i>read_api</i>.");
        AccountDialog dialog(f->accounts, asked);
        QVERIFY(!dialog.findChild<QComboBox *>(QStringLiteral("accountChoice")));
        auto *who = dialog.findChild<QLabel *>(QStringLiteral("accountRequest"));
        QVERIFY(who->text().contains(asked.pluginName));
        QCOMPARE(who->textFormat(), Qt::PlainText);
        auto *help = dialog.findChild<QLabel *>(QStringLiteral("accountHelp"));
        QVERIFY(help->text().contains(asked.help));
        QCOMPARE(help->textFormat(), Qt::PlainText);
        QVERIFY(!field(dialog, "accountHost")->isEnabled());
        QCOMPARE(field(dialog, "accountOwners")->text(), QStringLiteral("acme"));
        field(dialog, "accountToken")->setText(QStringLiteral("abc"));
        accept(dialog);
        const PluginAccount kept = f->accounts.accounts(kWs).front();
        QCOMPARE(kept.name, QStringLiteral("GitHub (acme)"));
        QCOMPARE(kept.header, QStringLiteral("PRIVATE-TOKEN"));
        QCOMPARE(kept.owners, QStringList{QStringLiteral("acme")});
    }

    void requestStartsAtTheAccountInUse()
    {
        add(QStringLiteral("Personal"));
        add(QStringLiteral("Work"), {QStringLiteral("acme")});
        // The owner's account, unchanged: only its token may be out of date.
        AccountDialog dialog(f->accounts, request(QStringLiteral("acme/infra")));
        auto *choice = dialog.findChild<QComboBox *>(QStringLiteral("accountChoice"));
        QVERIFY(choice);
        QCOMPARE(choice->count(), 3);
        QCOMPARE(choice->currentText(), QStringLiteral("Work"));
        QCOMPARE(field(dialog, "accountOwners")->text(), QStringLiteral("acme"));

        // An owner without an account of its own: the default serves it now.
        AccountDialog other(f->accounts, request(QStringLiteral("new-org")));
        choice = other.findChild<QComboBox *>(QStringLiteral("accountChoice"));
        QCOMPARE(choice->currentText(), QStringLiteral("Personal"));
        QCOMPARE(field(other, "accountOwners")->text(), QString());
        // Added to an account with owners, or to a new one.
        choice->setCurrentIndex(1);
        QCOMPARE(field(other, "accountOwners")->text(), QStringLiteral("acme, new-org"));
        choice->setCurrentIndex(2);
        QCOMPARE(field(other, "accountOwners")->text(), QStringLiteral("new-org"));
        choice->setCurrentIndex(1);
        accept(other);
        QCOMPARE(f->accounts.accounts(kWs).back().owners,
                 (QStringList{QStringLiteral("acme"), QStringLiteral("new-org")}));
    }
};

QTEST_MAIN(TestAccountsDialog)
#include "tst_accounts_dialog.moc"
