#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QString>
#include <QStringList>

#include <utility>
#include <vector>

// The accounts that plugins share, as pure functions: their fields, what is
// allowed in them, and which one a request uses. PluginAccounts keeps them.
// See decision 0106.
namespace mirantepages {

// All of an account but its token.
struct PluginAccount {
    QString id;           // a UUID, made on this computer
    QString name;         // for people, such as "GitHub (work)"
    QString host;         // as in a manifest's hosts
    // The users, organizations or groups the token is for, as typed. Empty:
    // the host's default account.
    QStringList owners;
    // The header that carries the token alone; empty for
    // "Authorization: Bearer <token>".
    QString header;

    bool isDefault() const { return owners.isEmpty(); }
};

namespace plugins {

inline constexpr int kMaxAccounts = 32;            // per workspace
inline constexpr int kMaxAccountName = 80;
inline constexpr int kMaxAccountOwner = 256;
inline constexpr int kMaxAccountOwners = 64;
inline constexpr int kMaxAccountToken = 8000;      // bytes in UTF-8: with "Bearer " it fits a header

// What the user typed or pasted as a host: trimmed, in lower case, and only
// the host of a whole address.
QString accountHost(const QString &text);
// The owners of a text with commas or line breaks between them: trimmed,
// without "/" or "@" around them, each once.
QStringList accountOwners(const QString &text);
// One owner in that form; empty for none.
QString accountOwner(const QString &text);

// Why account cannot be kept beside others, for people; empty when it can.
// others may hold the account itself, matched by id.
QString accountProblem(const PluginAccount &account, const std::vector<PluginAccount> &others);
// Why token cannot be sent in a header; empty when it can.
QString accountTokenProblem(const QString &token);

// The account a request to host uses: the one that lists owner, or the
// longest path above it, ignoring case; else the host's default; else
// nullptr. An empty owner asks for the default.
const PluginAccount *accountFor(const std::vector<PluginAccount> &accounts, const QString &host,
                                const QString &owner);

// The header of a request that uses the account.
std::pair<QByteArray, QByteArray> accountHeader(const PluginAccount &account, const QString &token);

// As device settings keep them. Entries that break a rule are skipped.
QJsonArray accountsToJson(const std::vector<PluginAccount> &accounts);
std::vector<PluginAccount> accountsFromJson(const QJsonArray &json);

} // namespace plugins
} // namespace mirantepages
