#pragma once

#include "plugins/PluginAccountRules.h"
#include "web/PluginSecrets.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>
#include <vector>

namespace mirantepages {

class DeviceSettings;

// What a plugin asks for with app.accounts.request(), checked, for the
// dialog that MainWindow shows. Everything but the host is a suggestion.
struct AccountRequest {
    QString workspaceId;
    QString pluginName;
    QString host;
    QString owner;    // empty for the default account
    QString name;
    QString header;   // empty for Authorization: Bearer
    QString help;
};

// The accounts that plugins share, per workspace, on this computer: a token
// for a host, that a page can use without seeing it. The fields are in
// device settings and the tokens in the key store, through PluginSecrets
// under an id no plugin can have, so both use one queue. See decision 0106.
class PluginAccounts : public QObject {
    Q_OBJECT
public:
    PluginAccounts(PluginSecrets &secrets, DeviceSettings &settings, QObject *parent = nullptr);

    QString workspace() const;   // the open one's id; empty when none is
    std::vector<PluginAccount> accounts(const QString &workspaceId) const;   // in the order added

    // Adds an account, when its id is empty or unknown, or replaces it.
    // Without a token, the one kept stays; a new account, and one whose host
    // changes, needs one. done gets an error for people, empty on success,
    // later and once, unless owner is destroyed first; the account is saved
    // all the same.
    void save(const QString &workspaceId, PluginAccount account, const std::optional<QString> &token, QObject *owner,
              std::function<void(const QString &error)> done);
    // Removes the token, then the account.
    void remove(const QString &workspaceId, const QString &id, QObject *owner,
                std::function<void(const QString &error)> done);
    // For the bridge, which adds it to a request and never tells the page.
    void token(const QString &workspaceId, const QString &id, QObject *owner,
               std::function<void(const SecretAnswer &)> done);

signals:
    // An account of one of the hosts was added, changed or removed, or its
    // token replaced.
    void changed(const QString &workspaceId, const QStringList &hosts);

private:
    void store(const QString &workspaceId, const std::vector<PluginAccount> &accounts);

    PluginSecrets &m_secrets;
    DeviceSettings &m_settings;
};

} // namespace mirantepages
