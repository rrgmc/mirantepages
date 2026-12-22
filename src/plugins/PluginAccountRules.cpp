#include "plugins/PluginAccountRules.h"

#include "plugins/PluginFetchRules.h"
#include "plugins/PluginManifest.h"
#include "plugins/PluginRules.h"

#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

namespace mirantepages::plugins {

namespace {

using detail::tr;

bool sameOwner(const QString &a, const QString &b) { return a.compare(b, Qt::CaseInsensitive) == 0; }

// Whether owner is the listed one, or below it, as acme/infra is below acme.
bool covers(const QString &listed, const QString &owner)
{
    return sameOwner(listed, owner) || owner.startsWith(listed + QLatin1Char('/'), Qt::CaseInsensitive);
}

bool hasControl(const QString &text)
{
    return std::any_of(text.cbegin(), text.cend(), [](QChar c) { return c.unicode() < 0x20 || c.unicode() == 0x7f; });
}

} // namespace

QString accountHost(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.contains(QLatin1String("://")))
        return QUrl(trimmed).host(QUrl::FullyEncoded).toLower();
    return trimmed.toLower();
}

QString accountOwner(const QString &text)
{
    QString owner = text.trimmed();
    while (owner.startsWith(u'/') || owner.startsWith(u'@'))
        owner.remove(0, 1);
    while (owner.endsWith(u'/'))
        owner.chop(1);
    return owner.trimmed();
}

QStringList accountOwners(const QString &text)
{
    static const QRegularExpression separators(QStringLiteral("[,;\\r\\n]"));
    QStringList result;
    for (const QString &part : text.split(separators)) {
        const QString owner = accountOwner(part);
        if (!owner.isEmpty() && !result.contains(owner, Qt::CaseInsensitive))
            result.append(owner);
    }
    return result;
}

QString accountProblem(const PluginAccount &account, const std::vector<PluginAccount> &others)
{
    if (account.name.trimmed().isEmpty())
        return tr("Enter a name.");
    if (account.name.size() > kMaxAccountName || hasControl(account.name))
        return tr("The name must be one line of at most %1 characters.").arg(kMaxAccountName);
    if (!isPluginHost(account.host))
        return tr("Enter a host, such as api.github.com.");
    if (!account.header.isEmpty() && !isAllowedFetchHeader(account.header))
        return tr("The header %1 cannot be used.").arg(account.header);
    if (account.owners.size() > kMaxAccountOwners)
        return tr("An account can have at most %1 owners.").arg(kMaxAccountOwners);
    for (const QString &owner : account.owners) {
        if (owner.isEmpty() || owner.size() > kMaxAccountOwner || hasControl(owner))
            return tr("The owner %1 is not valid.").arg(owner);
    }

    int kept = 0;
    for (const PluginAccount &other : others) {
        if (other.id == account.id)
            continue;
        ++kept;
        if (other.host != account.host)
            continue;
        if (account.isDefault() && other.isDefault())
            return tr("%1 is already the account for %2 without owners. Say which owners this one is for.")
                .arg(other.name, other.host);
        for (const QString &owner : account.owners) {
            if (other.owners.contains(owner, Qt::CaseInsensitive))
                return tr("%1 is already the account for %2 at %3.").arg(other.name, owner, other.host);
        }
    }
    if (kept >= kMaxAccounts)
        return tr("A workspace can have at most %1 accounts.").arg(kMaxAccounts);
    return {};
}

QString accountTokenProblem(const QString &token)
{
    if (token.isEmpty())
        return tr("Enter a token.");
    if (hasControl(token))
        return tr("The token must be one line of text.");
    if (token.toUtf8().size() > kMaxAccountToken)
        return tr("The token is too long.");
    return {};
}

const PluginAccount *accountFor(const std::vector<PluginAccount> &accounts, const QString &host,
                                const QString &owner)
{
    const QString wanted = accountOwner(owner);
    const PluginAccount *best = nullptr;
    const PluginAccount *fallback = nullptr;
    qsizetype bestLength = 0;
    for (const PluginAccount &account : accounts) {
        if (account.host != host)
            continue;
        if (account.isDefault()) {
            if (!fallback)
                fallback = &account;
            continue;
        }
        for (const QString &listed : account.owners) {
            if (!wanted.isEmpty() && listed.size() > bestLength && covers(listed, wanted)) {
                best = &account;
                bestLength = listed.size();
            }
        }
    }
    return best ? best : fallback;
}

std::pair<QByteArray, QByteArray> accountHeader(const PluginAccount &account, const QString &token)
{
    if (account.header.isEmpty())
        return {QByteArrayLiteral("Authorization"), QByteArrayLiteral("Bearer ") + token.toUtf8()};
    return {account.header.toLatin1(), token.toUtf8()};
}

QJsonArray accountsToJson(const std::vector<PluginAccount> &accounts)
{
    QJsonArray json;
    for (const PluginAccount &account : accounts) {
        json.append(QJsonObject{
            {QStringLiteral("id"), account.id},
            {QStringLiteral("name"), account.name},
            {QStringLiteral("host"), account.host},
            {QStringLiteral("owners"), QJsonArray::fromStringList(account.owners)},
            {QStringLiteral("header"), account.header},
        });
    }
    return json;
}

std::vector<PluginAccount> accountsFromJson(const QJsonArray &json)
{
    std::vector<PluginAccount> accounts;
    for (const QJsonValue &value : json) {
        const QJsonObject object = value.toObject();
        PluginAccount account;
        account.id = object.value(QLatin1String("id")).toString();
        account.name = object.value(QLatin1String("name")).toString();
        account.host = object.value(QLatin1String("host")).toString();
        account.header = object.value(QLatin1String("header")).toString();
        for (const QJsonValue &owner : object.value(QLatin1String("owners")).toArray())
            account.owners.append(owner.toString());
        // accountProblem() takes an equal id for the account itself.
        const bool repeated = std::any_of(accounts.begin(), accounts.end(),
                                          [&account](const PluginAccount &other) { return other.id == account.id; });
        if (!account.id.isEmpty() && !repeated && accountProblem(account, accounts).isEmpty())
            accounts.push_back(account);
    }
    return accounts;
}

} // namespace mirantepages::plugins
