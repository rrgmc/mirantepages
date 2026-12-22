#include "ui/AccountDialog.h"

#include "ui/DialogHeight.h"
#include "web/PluginAccounts.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

namespace mirantepages {

namespace {

enum SentAs { Bearer, OwnHeader };

// Texts from a plugin or typed by the user: plain, never rich text.
QLabel *plainLabel(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(objectName);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    return label;
}

} // namespace

struct AccountDialog::Private {
    AccountDialog *q = nullptr;
    PluginAccounts &accounts;
    QString workspaceId;
    std::optional<AccountRequest> request;
    std::vector<PluginAccount> choices;   // of a request: the host's accounts
    std::optional<PluginAccount> editing;   // empty for a new account

    QComboBox *choice = nullptr;   // of a request with choices; the last entry is a new account
    QLineEdit *name = nullptr;
    QLineEdit *host = nullptr;
    QLineEdit *owners = nullptr;
    QComboBox *sentAs = nullptr;
    QLineEdit *header = nullptr;
    QLineEdit *token = nullptr;
    QLabel *message = nullptr;
    QDialogButtonBox *buttons = nullptr;
    bool saving = false;

    Private(AccountDialog *dialog, PluginAccounts &pluginAccounts, QString workspace)
        : q(dialog), accounts(pluginAccounts), workspaceId(std::move(workspace))
    {
    }

    void build()
    {
        auto *layout = new QVBoxLayout(q);
        if (request) {
            const QString forWhom = request->owner.isEmpty()
                ? AccountDialog::tr("The plugin %1 asks for an account for %2.").arg(request->pluginName, request->host)
                : AccountDialog::tr("The plugin %1 asks for an account for %2 at %3.")
                      .arg(request->pluginName, request->owner, request->host);
            layout->addWidget(plainLabel(forWhom, QStringLiteral("accountRequest"), q));
            if (!request->help.isEmpty())
                layout->addWidget(plainLabel(AccountDialog::tr("It says: %1").arg(request->help),
                                             QStringLiteral("accountHelp"), q));
        }

        auto *form = new QFormLayout;
        form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
        if (!choices.empty()) {
            choice = new QComboBox(q);
            choice->setObjectName(QStringLiteral("accountChoice"));
            for (const PluginAccount &account : choices)
                choice->addItem(account.name);
            choice->addItem(AccountDialog::tr("New account"));
            form->addRow(AccountDialog::tr("Account:"), choice);
        }
        const auto field = [&](const QString &label, const QString &objectName) {
            auto *edit = new QLineEdit(q);
            edit->setObjectName(objectName);
            form->addRow(label, edit);
            return edit;
        };
        name = field(AccountDialog::tr("Name:"), QStringLiteral("accountName"));
        name->setPlaceholderText(AccountDialog::tr("GitHub (work)"));
        host = field(AccountDialog::tr("Host:"), QStringLiteral("accountHost"));
        host->setPlaceholderText(QStringLiteral("api.github.com"));
        host->setEnabled(!request);
        owners = field(AccountDialog::tr("Owners:"), QStringLiteral("accountOwners"));
        owners->setPlaceholderText(AccountDialog::tr("Everyone without an account of their own"));
        owners->setToolTip(AccountDialog::tr("The users, organizations or groups this token is for, with commas "
                                             "between them. Leave it empty for the host's default account."));
        sentAs = new QComboBox(q);
        sentAs->setObjectName(QStringLiteral("accountSentAs"));
        sentAs->addItem(QStringLiteral("Authorization: Bearer"));
        sentAs->addItem(AccountDialog::tr("Another header"));
        form->addRow(AccountDialog::tr("Sent as:"), sentAs);
        header = field(AccountDialog::tr("Header:"), QStringLiteral("accountHeader"));
        header->setPlaceholderText(QStringLiteral("PRIVATE-TOKEN"));
        token = field(AccountDialog::tr("Token:"), QStringLiteral("accountToken"));
        token->setEchoMode(QLineEdit::Password);
        layout->addLayout(form);

        auto *note = plainLabel(AccountDialog::tr("The token is kept in this computer's key store. Plugins that ask "
                                                  "for accounts can use it at this host, and cannot read it."),
                                QStringLiteral("accountNote"), q);
        note->setForegroundRole(QPalette::PlaceholderText);
        layout->addWidget(note);
        message = plainLabel({}, QStringLiteral("accountMessage"), q);
        message->hide();
        layout->addWidget(message);
        buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, q);
        layout->addWidget(buttons);

        connect(buttons, &QDialogButtonBox::accepted, q, &AccountDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, q, &QDialog::reject);
        connect(sentAs, &QComboBox::currentIndexChanged, q, [this] { showHeader(); });
        if (choice) {
            connect(choice, &QComboBox::currentIndexChanged, q, [this](int index) {
                fill(index >= 0 && index < int(choices.size()) ? std::optional(choices[size_t(index)]) : std::nullopt);
            });
        }
    }

    void showHeader() { header->setEnabled(sentAs->currentIndex() == OwnHeader); }

    // Fills the fields from account, or for a new one.
    void fill(const std::optional<PluginAccount> &account)
    {
        editing = account;
        PluginAccount shown;
        if (account) {
            shown = *account;
        } else if (request) {
            shown.name = request->name.isEmpty() ? request->host : request->name;
            if (!request->owner.isEmpty())
                shown.name = AccountDialog::tr("%1 (%2)").arg(shown.name, request->owner).left(plugins::kMaxAccountName);
            shown.host = request->host;
            shown.header = request->header;
        }
        // An account without owners serves the one asked for already; one
        // with owners gains it.
        if (request && !request->owner.isEmpty() && (!account || !account->isDefault())) {
            const std::vector<PluginAccount> own{shown};
            if (shown.isDefault() || !plugins::accountFor(own, shown.host, request->owner))
                shown.owners.append(request->owner);
        }
        name->setText(shown.name);
        host->setText(shown.host);
        owners->setText(shown.owners.join(QStringLiteral(", ")));
        sentAs->setCurrentIndex(shown.header.isEmpty() ? Bearer : OwnHeader);
        header->setText(shown.header);
        showHeader();
        token->clear();
        token->setPlaceholderText(account ? AccountDialog::tr("Leave empty to keep the saved token") : QString());
        say({});
    }

    void say(const QString &problem)
    {
        message->setText(problem);
        message->setVisible(!problem.isEmpty());
    }

    void setSaving(bool on)
    {
        saving = on;
        buttons->button(QDialogButtonBox::Save)->setEnabled(!on);
    }
};

AccountDialog::AccountDialog(PluginAccounts &accounts, const QString &workspaceId,
                             const std::optional<PluginAccount> &account, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>(this, accounts, workspaceId))
{
    setWindowTitle(account ? tr("Edit Account") : tr("Add Account"));
    d->build();
    d->fill(account);
    resize(480, sizeHint().height());
    fitHeightToWidth(this);
}

AccountDialog::AccountDialog(PluginAccounts &accounts, const AccountRequest &request, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>(this, accounts, request.workspaceId))
{
    setWindowTitle(tr("Connect Account"));
    d->request = request;
    for (const PluginAccount &account : accounts.accounts(request.workspaceId)) {
        if (account.host == request.host)
            d->choices.push_back(account);
    }
    d->build();
    const PluginAccount *serves = plugins::accountFor(d->choices, request.host, request.owner);
    if (d->choice) {
        const int index = serves ? int(serves - d->choices.data()) : int(d->choices.size());
        d->choice->setCurrentIndex(index);
    }
    d->fill(serves ? std::optional(*serves) : std::nullopt);
    d->token->setFocus();
    resize(480, sizeHint().height());
    fitHeightToWidth(this);
}

AccountDialog::~AccountDialog() = default;

void AccountDialog::accept()
{
    if (d->saving)
        return;
    PluginAccount account;
    if (d->editing)
        account.id = d->editing->id;
    account.name = d->name->text().trimmed();
    account.host = plugins::accountHost(d->host->text());
    account.owners = plugins::accountOwners(d->owners->text());
    if (d->sentAs->currentIndex() == OwnHeader) {
        account.header = d->header->text().trimmed();
        if (account.header.isEmpty()) {
            d->say(tr("Enter the header that carries the token."));
            return;
        }
    }
    // Pasted tokens often bring a space or a line break with them.
    const QString token = d->token->text().trimmed();
    d->setSaving(true);
    d->accounts.save(d->workspaceId, account, token.isEmpty() ? std::nullopt : std::optional(token), this,
                     [this](const QString &error) {
                         d->setSaving(false);
                         d->say(error);
                         if (error.isEmpty())
                             QDialog::accept();
                     });
}

} // namespace mirantepages
