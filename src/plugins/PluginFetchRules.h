#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <optional>
#include <utility>

// The rules of the plugin API's fetch call, as pure functions: which
// requests a page may make, and where a redirect may lead. PluginNetwork
// sends what they allow. See docs/plans/m8-plugins-network.md#pluginfetchrules
// and docs/research/plugin-system.md#fetch.
namespace mirantepages::plugins {

inline constexpr qint64 kMaxFetchBody = 10 * 1024 * 1024;     // a body sent, after base64 decoding
inline constexpr qint64 kMaxFetchAnswer = 10 * 1024 * 1024;   // an answer, after decompression
inline constexpr int kMaxFetchRedirects = 5;
inline constexpr int kMaxFetchTimeoutMs = 30000;
inline constexpr int kMaxFetchHeaders = 64;
inline constexpr int kMaxFetchHeaderValue = 8192;
inline constexpr int kMaxFetchUrl = 8192;
inline constexpr int kMaxFetchAccount = 256;                  // an account's owner
inline constexpr int kMaxFetchRunning = 4;                    // per plugin
inline constexpr int kMaxFetchWaiting = 100;                  // per plugin

// Where requests may go besides the manifest's hosts. Production uses the
// default; only tests make another, to reach a local plain-HTTP server.
struct FetchPolicy {
    QString scheme = QStringLiteral("https");
    int port = -1;   // -1: the scheme's default port only
};

struct FetchRequest {
    QUrl url;                                           // fragment removed
    QByteArray method;                                  // upper case
    QList<std::pair<QByteArray, QByteArray>> headers;   // as given, plus a default Content-Type
    QByteArray body;
    bool hasBody = false;
    bool binaryAnswer = false;                          // responseType "arrayBuffer"
    int timeoutMs = kMaxFetchTimeoutMs;
    // The account the page asks for: an owner, or empty for the host's
    // default. PluginBridge finds it and calls addAccountHeader().
    std::optional<QString> account;
    QByteArray accountHeader;                           // the header it set, in lower case; empty for none
};

struct FetchCheck {
    std::optional<FetchRequest> request;
    QString code;      // an API error code, empty when the check passed
    QString message;   // for people
};

// The arguments of the bridge's fetch call, checked: url, method, headers,
// body or bodyBase64, responseType, timeoutMs, account. request is set when they
// pass.
FetchCheck checkFetch(const QJsonObject &args, const QStringList &hosts, const FetchPolicy &policy = {});

// Whether args ask for an account, valid or not.
bool asksForAccount(const QJsonObject &args);

// Adds the header that carries an account's token. The code is badRequest
// when the page set that header itself. A redirect to another host drops it.
FetchCheck addAccountHeader(FetchRequest request, const std::pair<QByteArray, QByteArray> &header);

// Whether name is a header that a page may set.
bool isAllowedFetchHeader(const QString &name);

// Whether an address may be reached: the scheme and port of the policy, no
// user name or password, and a host in hosts, compared exactly in its
// encoded, lower-case form. An empty code when it may; request stays empty.
FetchCheck checkTarget(const QUrl &url, const QStringList &hosts, const FetchPolicy &policy = {});

// Whether status is a redirect that fetch follows when it has a Location:
// 301, 302, 303, 307 or 308.
bool isFollowedRedirect(int status);

// The request to send after a redirect answer, by the fetch standard's
// rules, or hostNotAllowed for a target outside the hosts. location may be
// relative to from.url.
FetchCheck followRedirect(const FetchRequest &from, int status, const QUrl &location, const QStringList &hosts,
                          const FetchPolicy &policy = {});

} // namespace mirantepages::plugins
