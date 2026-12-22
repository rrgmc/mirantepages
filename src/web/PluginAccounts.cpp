#include "web/PluginAccounts.h"

#include "core/DeviceSettings.h"
#include "core/WorkspaceKey.h"

#include <QPointer>
#include <QTimer>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace mirantepages {

namespace {

// done, dropped once owner is gone. A null owner never drops it.
std::function<void(const QString &)> guarded(QObject *owner, std::function<void(const QString &)> done)
{
    return [guard = QPointer<QObject>(owner), owned = owner != nullptr, done = std::move(done)](const QString &error) {
        if (done && (!owned || guard))
            done(error);
    };
}

auto findAccount(std::vector<PluginAccount> &accounts, const QString &id)
{
    return std::find_if(accounts.begin(), accounts.end(), [&id](const PluginAccount &a) { return a.id == id; });
}

} // namespace

PluginAccounts::PluginAccounts(PluginSecrets &secrets, DeviceSettings &settings, QObject *parent)
    : QObject(parent), m_secrets(secrets), m_settings(settings)
{
}

QString PluginAccounts::workspace() const { return m_secrets.workspace(); }

std::vector<PluginAccount> PluginAccounts::accounts(const QString &workspaceId) const
{
    if (workspaceId.isEmpty())
        return {};
    return plugins::accountsFromJson(m_settings.pluginAccounts(workspaceKey(workspaceId)));
}

void PluginAccounts::store(const QString &workspaceId, const std::vector<PluginAccount> &accounts)
{
    m_settings.setPluginAccounts(workspaceKey(workspaceId), plugins::accountsToJson(accounts));
}

void PluginAccounts::save(const QString &workspaceId, PluginAccount account, const std::optional<QString> &token,
                          QObject *owner, std::function<void(const QString &)> done)
{
    const auto reply = guarded(owner, std::move(done));
    const auto refuse = [this, reply](const QString &error) {
        QTimer::singleShot(0, this, [reply, error] { reply(error); });
    };
    if (workspaceId.isEmpty()) {
        refuse(tr("No workspace is open."));
        return;
    }
    std::vector<PluginAccount> all = accounts(workspaceId);
    const auto before = findAccount(all, account.id);
    const bool added = before == all.end();
    if (added)
        account.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (const QString problem = plugins::accountProblem(account, all); !problem.isEmpty()) {
        refuse(problem);
        return;
    }
    // A token goes only to the host it was typed for.
    if (!token && (added || before->host != account.host)) {
        refuse(added ? tr("Enter a token.") : tr("Enter the token for the new host."));
        return;
    }
    if (token) {
        if (const QString problem = plugins::accountTokenProblem(*token); !problem.isEmpty()) {
            refuse(problem);
            return;
        }
    }

    const auto keep = [this, workspaceId, account, reply] {
        // Read again: another save may have ended meanwhile.
        std::vector<PluginAccount> now = accounts(workspaceId);
        QStringList hosts{account.host};
        if (const auto at = findAccount(now, account.id); at != now.end()) {
            if (at->host != account.host)
                hosts.append(at->host);
            *at = account;
        } else {
            now.push_back(account);
        }
        store(workspaceId, now);
        emit changed(workspaceId, hosts);
        reply({});
    };
    if (!token) {
        QTimer::singleShot(0, this, keep);
        return;
    }
    // Owned by this object, not by the caller, so an account whose token was
    // written is always kept with it.
    m_secrets.set(workspaceId, PluginSecrets::accountsOwner(), account.id, *token, this,
                  [keep, reply](const SecretAnswer &answer) {
                      if (answer.code.isEmpty())
                          keep();
                      else
                          reply(answer.message);
                  });
}

void PluginAccounts::remove(const QString &workspaceId, const QString &id, QObject *owner,
                            std::function<void(const QString &)> done)
{
    m_secrets.remove(workspaceId, PluginSecrets::accountsOwner(), id, this,
                     [this, workspaceId, id, reply = guarded(owner, std::move(done))](const SecretAnswer &answer) {
                         if (!answer.code.isEmpty()) {
                             reply(answer.message);
                             return;
                         }
                         std::vector<PluginAccount> now = accounts(workspaceId);
                         if (const auto at = findAccount(now, id); at != now.end()) {
                             const QString host = at->host;
                             now.erase(at);
                             store(workspaceId, now);
                             emit changed(workspaceId, {host});
                         }
                         reply({});
                     });
}

void PluginAccounts::token(const QString &workspaceId, const QString &id, QObject *owner,
                           std::function<void(const SecretAnswer &)> done)
{
    m_secrets.get(workspaceId, PluginSecrets::accountsOwner(), id, owner, std::move(done));
}

} // namespace mirantepages
