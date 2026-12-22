#pragma once

#include <QDialog>
#include <QString>

#include <functional>
#include <memory>

namespace mirantepages {

class PluginAccounts;
class PluginLibrary;

// The accounts that plugins share in the open workspace: name, host, owners
// and the plugins of this computer that may use each, with Add…, Edit… and
// Remove…. It follows the accounts' and the library's changes. See
// docs/ui.md#accounts and decision 0106.
class AccountsDialog : public QDialog {
    Q_OBJECT
public:
    AccountsDialog(PluginAccounts &accounts, const PluginLibrary &library, QWidget *parent = nullptr);
    ~AccountsDialog() override;

    // Replaceable for tests: questions, errors, and running AccountDialog.
    void setConfirm(std::function<bool(const QString &question)> confirm);
    void setInform(std::function<void(const QString &text)> inform);
    void setExec(std::function<bool(QDialog &dialog)> exec);

    // The commands, for tests. Each acts on the account with this id.
    void addAccount();
    void editAccount(const QString &id);
    void removeAccount(const QString &id);

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
