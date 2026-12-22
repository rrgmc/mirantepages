#include "ui/AccountsDialog.h"

#include "plugins/PluginLibrary.h"
#include "ui/AccountDialog.h"
#include "web/PluginAccounts.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>
#include <vector>

namespace mirantepages {

namespace {

enum Column { NameColumn, HostColumn, OwnersColumn, PluginsColumn };

QPushButton *button(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *result = new QPushButton(text, parent);
    result->setObjectName(objectName);
    result->setAutoDefault(false);
    return result;
}

} // namespace

struct AccountsDialog::Private {
    PluginAccounts &accounts;
    const PluginLibrary &library;
    // The workspace the dialog opened for.
    const QString workspaceId;
    std::function<bool(const QString &)> confirm;
    std::function<void(const QString &)> inform;
    std::function<bool(QDialog &)> exec = [](QDialog &dialog) { return dialog.exec() == QDialog::Accepted; };

    QTreeWidget *list = nullptr;
    QPushButton *edit = nullptr;
    QPushButton *remove = nullptr;

    Private(PluginAccounts &pluginAccounts, const PluginLibrary &plugins)
        : accounts(pluginAccounts), library(plugins), workspaceId(pluginAccounts.workspace())
    {
    }

    std::optional<PluginAccount> account(const QString &id) const
    {
        const std::vector<PluginAccount> all = accounts.accounts(workspaceId);
        const auto it = std::find_if(all.begin(), all.end(), [&id](const PluginAccount &a) { return a.id == id; });
        return it == all.end() ? std::nullopt : std::optional(*it);
    }

    QString selectedId() const
    {
        const QTreeWidgetItem *row = list->currentItem();
        return row ? row->data(NameColumn, Qt::UserRole).toString() : QString();
    }

    // The names of the plugins that may use an account for host.
    QString pluginsFor(const QString &host) const
    {
        QStringList names;
        for (const PluginEntry &entry : library.all()) {
            if (entry.state != PluginState::Runs || !entry.snapshot)
                continue;
            const PluginManifest &manifest = entry.snapshot->manifest;
            if (manifest.hosts.contains(host) && manifest.permissions.contains(QLatin1String("accounts"))
                && manifest.permissions.contains(QLatin1String("fetch")))
                names.append(manifest.name);
        }
        return names.join(QStringLiteral(", "));
    }

    void refresh()
    {
        const QString selected = selectedId();
        list->clear();
        for (const PluginAccount &account : accounts.accounts(workspaceId)) {
            auto *row = new QTreeWidgetItem(
                list, {account.name, account.host,
                       account.isDefault() ? AccountsDialog::tr("Default") : account.owners.join(QStringLiteral(", ")),
                       pluginsFor(account.host)});
            row->setData(NameColumn, Qt::UserRole, account.id);
            if (account.id == selected)
                list->setCurrentItem(row);
        }
        for (int column = NameColumn; column < PluginsColumn; ++column)
            list->resizeColumnToContents(column);
        updateButtons();
    }

    void updateButtons()
    {
        const bool selected = !selectedId().isEmpty();
        edit->setEnabled(selected);
        remove->setEnabled(selected);
    }
};

AccountsDialog::AccountsDialog(PluginAccounts &accounts, const PluginLibrary &library, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>(accounts, library))
{
    d->confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Accounts"), question, QMessageBox::Yes | QMessageBox::No, this);
        box.setTextFormat(Qt::PlainText);
        return box.exec() == QMessageBox::Yes;
    };
    d->inform = [this](const QString &text) {
        QMessageBox box(QMessageBox::Information, tr("Accounts"), text, QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    };
    setWindowTitle(tr("Accounts"));
    resize(640, 360);

    auto *help = new QLabel(tr("Tokens that plugins share, for this workspace on this computer. A plugin can use an "
                               "account at the hosts it names, and never sees the token."),
                            this);
    help->setWordWrap(true);
    d->list = new QTreeWidget(this);
    d->list->setObjectName(QStringLiteral("accounts"));
    d->list->setRootIsDecorated(false);
    d->list->setUniformRowHeights(true);
    d->list->setHeaderLabels({tr("Name"), tr("Host"), tr("Owners"), tr("Used by")});
    d->list->header()->setStretchLastSection(true);

    auto *add = button(tr("Add…"), QStringLiteral("addAccount"), this);
    d->edit = button(tr("Edit…"), QStringLiteral("editAccount"), this);
    d->remove = button(tr("Remove…"), QStringLiteral("removeAccount"), this);
    auto *side = new QVBoxLayout;
    side->addWidget(add);
    side->addWidget(d->edit);
    side->addWidget(d->remove);
    side->addStretch(1);
    auto *row = new QHBoxLayout;
    row->addWidget(d->list, 1);
    row->addLayout(side);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(help);
    layout->addLayout(row, 1);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(add, &QPushButton::clicked, this, [this] { addAccount(); });
    connect(d->edit, &QPushButton::clicked, this, [this] { editAccount(d->selectedId()); });
    connect(d->remove, &QPushButton::clicked, this, [this] { removeAccount(d->selectedId()); });
    connect(d->list, &QTreeWidget::currentItemChanged, this, [this] { d->updateButtons(); });
    // Queued, as in PluginsDialog: a refresh clears the list, which may still
    // handle the click.
    connect(
        d->list, &QTreeWidget::itemDoubleClicked, this,
        [this](QTreeWidgetItem *item) { editAccount(item->data(NameColumn, Qt::UserRole).toString()); },
        Qt::QueuedConnection);
    connect(&accounts, &PluginAccounts::changed, this, [this] { d->refresh(); }, Qt::QueuedConnection);
    connect(&library, &PluginLibrary::changed, this, [this] { d->refresh(); }, Qt::QueuedConnection);
    d->refresh();
}

AccountsDialog::~AccountsDialog()
{
    // The list outlives d, so its signals must not reach it.
    d->list->disconnect(this);
}

void AccountsDialog::setConfirm(std::function<bool(const QString &)> confirm) { d->confirm = std::move(confirm); }

void AccountsDialog::setInform(std::function<void(const QString &)> inform) { d->inform = std::move(inform); }

void AccountsDialog::setExec(std::function<bool(QDialog &)> exec) { d->exec = std::move(exec); }

void AccountsDialog::addAccount()
{
    AccountDialog dialog(d->accounts, d->workspaceId, std::nullopt, this);
    d->exec(dialog);
}

void AccountsDialog::editAccount(const QString &id)
{
    const std::optional<PluginAccount> account = d->account(id);
    if (!account)
        return;
    AccountDialog dialog(d->accounts, d->workspaceId, account, this);
    d->exec(dialog);
}

void AccountsDialog::removeAccount(const QString &id)
{
    const std::optional<PluginAccount> account = d->account(id);
    if (!account)
        return;
    if (!d->confirm(tr("Remove the account %1? Its token is deleted from this computer, and plugins that use it ask "
                       "for one again.")
                        .arg(account->name)))
        return;
    d->accounts.remove(d->workspaceId, id, this, [this](const QString &error) {
        if (!error.isEmpty())
            d->inform(error);
    });
}

} // namespace mirantepages
