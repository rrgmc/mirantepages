#pragma once

#include "plugins/PluginAccountRules.h"

#include <QDialog>
#include <QString>

#include <memory>
#include <optional>

namespace mirantepages {

class PluginAccounts;
struct AccountRequest;

// Adds or edits one account that plugins share: its name, host, owners, how
// its token is sent, and the token, which is never shown once saved. It
// saves by itself, and closes once the key store has the token. See
// docs/ui.md#accounts and decision 0106.
class AccountDialog : public QDialog {
    Q_OBJECT
public:
    // For the Accounts window: edits account, or adds one when it is empty.
    AccountDialog(PluginAccounts &accounts, const QString &workspaceId, const std::optional<PluginAccount> &account,
                  QWidget *parent = nullptr);
    // For a plugin's accounts.request(): says who asks, keeps the host, and
    // offers the host's accounts besides a new one. It starts at the account
    // that serves the request now, whose token may have expired.
    AccountDialog(PluginAccounts &accounts, const AccountRequest &request, QWidget *parent = nullptr);
    ~AccountDialog() override;

    // Saves, then closes with Accepted; stays open and says why when it
    // cannot.
    void accept() override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
