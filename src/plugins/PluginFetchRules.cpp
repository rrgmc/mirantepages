#include "plugins/PluginFetchRules.h"

#include "plugins/PluginRules.h"

#include <QJsonValue>

#include <algorithm>
#include <array>
#include <cmath>

namespace mirantepages::plugins {

namespace {

using detail::tr;

const QString kBadRequest = QStringLiteral("badRequest");
const QString kHostNotAllowed = QStringLiteral("hostNotAllowed");
const QString kTooLarge = QStringLiteral("tooLarge");

FetchCheck refuse(const QString &code, const QString &message) { return {std::nullopt, code, message}; }

// The headers a page cannot set: those that belong to the connection, which
// QNetworkAccessManager manages, or that the browser sets itself. Compared
// in lower case. Accept-Encoding is among them because the manager
// decompresses an answer, and checks its size, only when it set that header
// itself.
constexpr std::array<const char *, 13> kForbiddenHeaders = {
    "accept-encoding", "connection", "content-length", "cookie",  "expect",  "host",    "keep-alive",
    "origin",          "referer",    "te",             "trailer", "transfer-encoding", "upgrade",
};
constexpr std::array<const char *, 2> kForbiddenPrefixes = {"proxy-", "sec-"};

constexpr std::array<const char *, 6> kMethods = {"GET", "HEAD", "POST", "PUT", "PATCH", "DELETE"};

// The headers that describe a body, dropped with it when a redirect turns a
// request into a GET: the fetch standard's "request-body-header names".
constexpr std::array<const char *, 4> kBodyHeaders = {"content-encoding", "content-language", "content-location",
                                                      "content-type"};

bool isForbiddenHeader(const QByteArray &lowerName)
{
    for (const char *name : kForbiddenHeaders) {
        if (lowerName == name)
            return true;
    }
    for (const char *prefix : kForbiddenPrefixes) {
        if (lowerName.startsWith(prefix))
            return true;
    }
    return false;
}

// RFC 9110's tchar: the characters of a token, such as a header name.
bool isTokenChar(QChar c)
{
    const char16_t u = c.unicode();
    if (u >= 0x80)
        return false;
    if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9'))
        return true;
    switch (u) {
    case '!': case '#': case '$': case '%': case '&': case '\'': case '*': case '+':
    case '-': case '.': case '^': case '_': case '`': case '|': case '~':
        return true;
    default:
        return false;
    }
}

bool isToken(const QString &text)
{
    if (text.isEmpty())
        return false;
    for (const QChar c : text) {
        if (!isTokenChar(c))
            return false;
    }
    return true;
}

bool hasHeader(const QList<std::pair<QByteArray, QByteArray>> &headers, const char *lowerName)
{
    for (const auto &[name, value] : headers) {
        if (name.toLower() == lowerName)
            return true;
    }
    return false;
}

void removeHeader(QList<std::pair<QByteArray, QByteArray>> &headers, const char *lowerName)
{
    headers.removeIf([lowerName](const std::pair<QByteArray, QByteArray> &header) {
        return header.first.toLower() == lowerName;
    });
}

// A missing argument and a null one are the same: JSON has no undefined.
bool isAbsent(const QJsonValue &value) { return value.isUndefined() || value.isNull(); }

int defaultPort(const QString &scheme)
{
    if (scheme == QLatin1String("https"))
        return 443;
    if (scheme == QLatin1String("http"))
        return 80;
    return -1;
}

FetchCheck checkHeaders(const QJsonValue &value, FetchRequest &request)
{
    if (isAbsent(value))
        return {};
    if (!value.isObject())
        return refuse(kBadRequest, tr("The headers must be an object of strings."));
    const QJsonObject headers = value.toObject();
    if (headers.size() > kMaxFetchHeaders)
        return refuse(kBadRequest, tr("A request may have at most 64 headers."));
    QList<QByteArray> seen;
    for (auto it = headers.begin(); it != headers.end(); ++it) {
        const QString name = it.key();
        if (!isToken(name))
            return refuse(kBadRequest, tr("The header name \"%1\" is not valid.").arg(name));
        const QByteArray rawName = name.toLatin1();
        const QByteArray lowerName = rawName.toLower();
        if (isForbiddenHeader(lowerName))
            return refuse(kBadRequest, tr("The header %1 cannot be set.").arg(name));
        if (seen.contains(lowerName))
            return refuse(kBadRequest, tr("The header %1 is given twice.").arg(name));
        seen.append(lowerName);
        if (!it.value().isString())
            return refuse(kBadRequest, tr("The value of the header %1 must be a string.").arg(name));
        const QByteArray rawValue = it.value().toString().toUtf8();
        // RFC 9110's field-value allows a tab but no other control
        // character, and QHttpHeaders drops such a value without a word.
        const bool hasControl = std::any_of(rawValue.cbegin(), rawValue.cend(), [](char c) {
            const auto u = static_cast<unsigned char>(c);
            return (u < 0x20 && u != '\t') || u == 0x7f;
        });
        if (hasControl)
            return refuse(kBadRequest, tr("The value of the header %1 has a control character.").arg(name));
        if (rawValue.size() > kMaxFetchHeaderValue)
            return refuse(kBadRequest, tr("The value of the header %1 is longer than 8,192 bytes.").arg(name));
        request.headers.append({rawName, rawValue});
    }
    return {};
}

FetchCheck checkBody(const QJsonObject &args, FetchRequest &request)
{
    const QJsonValue body = args.value(QLatin1String("body"));
    const QJsonValue bodyBase64 = args.value(QLatin1String("bodyBase64"));
    const bool hasText = !isAbsent(body);
    const bool hasBinary = !isAbsent(bodyBase64);
    if (!hasText && !hasBinary)
        return {};
    if (hasText && hasBinary)
        return refuse(kBadRequest, tr("A request has either body or bodyBase64, not both."));
    if (hasText) {
        if (!body.isString())
            return refuse(kBadRequest, tr("The body must be a string."));
        request.body = body.toString().toUtf8();
    } else {
        if (!bodyBase64.isString())
            return refuse(kBadRequest, tr("bodyBase64 must be a string."));
        const QString text = bodyBase64.toString();
        // Base64 is ASCII; anything else cannot decode, and toLatin1() would
        // turn it into "?", which fails too.
        const QByteArray::FromBase64Result decoded =
            QByteArray::fromBase64Encoding(text.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (!decoded)
            return refuse(kBadRequest, tr("bodyBase64 is not valid base64."));
        request.body = decoded.decoded;
    }
    if (request.method == "GET" || request.method == "HEAD")
        return refuse(kBadRequest, tr("A %1 request cannot have a body.").arg(QString::fromLatin1(request.method)));
    if (request.body.size() > kMaxFetchBody)
        return refuse(kTooLarge, tr("The request body is larger than 10 MB."));
    request.hasBody = true;
    // As the browser's fetch does: a string is text, anything else bytes.
    if (!hasHeader(request.headers, "content-type")) {
        request.headers.append({QByteArrayLiteral("Content-Type"),
                                hasText ? QByteArrayLiteral("text/plain;charset=UTF-8")
                                        : QByteArrayLiteral("application/octet-stream")});
    }
    return {};
}

} // namespace

FetchCheck checkFetch(const QJsonObject &args, const QStringList &hosts, const FetchPolicy &policy)
{
    FetchRequest request;

    const QJsonValue urlValue = args.value(QLatin1String("url"));
    if (!urlValue.isString())
        return refuse(kBadRequest, tr("The address must be a string."));
    const QString urlText = urlValue.toString();
    if (urlText.size() > kMaxFetchUrl)
        return refuse(kBadRequest, tr("The address is longer than 8,192 characters."));
    const QUrl url(urlText, QUrl::StrictMode);
    const FetchCheck target = checkTarget(url, hosts, policy);
    if (!target.code.isEmpty())
        return target;
    request.url = url.adjusted(QUrl::RemoveFragment);

    const QJsonValue methodValue = args.value(QLatin1String("method"));
    if (isAbsent(methodValue)) {
        request.method = QByteArrayLiteral("GET");
    } else {
        if (!methodValue.isString())
            return refuse(kBadRequest, tr("The method must be a string."));
        const QString method = methodValue.toString();
        // QByteArray::toUpper() changes ASCII letters only, so a non-ASCII
        // letter that Unicode would upper-case into an ASCII one, as "ı"
        // into "I", never matches.
        const QByteArray upper = method.toLatin1().toUpper();
        bool known = false;
        for (const char *allowed : kMethods) {
            if (upper == allowed)
                known = true;
        }
        if (!known)
            return refuse(kBadRequest, tr("The method %1 is not allowed.").arg(method));
        request.method = upper;
    }

    if (FetchCheck headers = checkHeaders(args.value(QLatin1String("headers")), request); !headers.code.isEmpty())
        return headers;
    if (FetchCheck body = checkBody(args, request); !body.code.isEmpty())
        return body;

    const QJsonValue responseType = args.value(QLatin1String("responseType"));
    if (!isAbsent(responseType)) {
        const QString type = responseType.toString();
        if (!responseType.isString()
            || (type != QLatin1String("text") && type != QLatin1String("json")
                && type != QLatin1String("arrayBuffer")))
            return refuse(kBadRequest, tr("responseType must be \"text\", \"json\" or \"arrayBuffer\"."));
        request.binaryAnswer = type == QLatin1String("arrayBuffer");
    }

    const QJsonValue timeout = args.value(QLatin1String("timeoutMs"));
    if (!isAbsent(timeout)) {
        const double ms = timeout.toDouble(-1);
        if (!timeout.isDouble() || ms != std::floor(ms) || ms < 1 || ms > kMaxFetchTimeoutMs)
            return refuse(kBadRequest, tr("timeoutMs must be a whole number from 1 to 30,000."));
        request.timeoutMs = int(ms);
    }

    if (asksForAccount(args)) {
        const QJsonValue account = args.value(QLatin1String("account"));
        if (account.isBool()) {
            request.account = QString();
        } else {
            const QString owner = account.toString().trimmed();
            if (!account.isString() || owner.isEmpty() || owner.size() > kMaxFetchAccount)
                return refuse(kBadRequest, tr("account must be true or an owner's name."));
            request.account = owner;
        }
    }

    return {std::move(request), {}, {}};
}

bool asksForAccount(const QJsonObject &args)
{
    const QJsonValue account = args.value(QLatin1String("account"));
    return !isAbsent(account) && !(account.isBool() && !account.toBool());
}

FetchCheck addAccountHeader(FetchRequest request, const std::pair<QByteArray, QByteArray> &header)
{
    const QByteArray lowerName = header.first.toLower();
    if (hasHeader(request.headers, lowerName.constData()))
        return refuse(kBadRequest, tr("The account sets the header %1; the request cannot.")
                                       .arg(QString::fromLatin1(header.first)));
    request.headers.append(header);
    request.accountHeader = lowerName;
    return {std::move(request), {}, {}};
}

bool isAllowedFetchHeader(const QString &name) { return isToken(name) && !isForbiddenHeader(name.toLatin1().toLower()); }

FetchCheck checkTarget(const QUrl &url, const QStringList &hosts, const FetchPolicy &policy)
{
    if (!url.isValid() || url.isRelative())
        return refuse(kBadRequest, tr("The address is not valid."));
    if (url.scheme() != policy.scheme)
        return refuse(kBadRequest, tr("Only %1 addresses can be fetched.").arg(policy.scheme));
    if (!url.userInfo().isEmpty())
        return refuse(kBadRequest, tr("The address cannot have a user name or password."));
    // An explicit default port, such as https://host:443/, is the same as
    // none.
    const int port = url.port(defaultPort(url.scheme()));
    const int allowedPort = policy.port == -1 ? defaultPort(policy.scheme) : policy.port;
    if (port != allowedPort)
        return refuse(kHostNotAllowed, tr("The port %1 is not allowed.").arg(port));
    // The encoded form compares a Unicode host by its ASCII name, as the
    // manifest lists it. A trailing dot is kept, so it does not match.
    const QString host = url.host(QUrl::FullyEncoded).toLower();
    if (host.isEmpty() || !hosts.contains(host))
        return refuse(kHostNotAllowed, tr("The host %1 is not in the plugin's hosts.").arg(host));
    return {};
}

bool isFollowedRedirect(int status)
{
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

FetchCheck followRedirect(const FetchRequest &from, int status, const QUrl &location, const QStringList &hosts,
                          const FetchPolicy &policy)
{
    const QUrl target = from.url.resolved(location).adjusted(QUrl::RemoveFragment);
    // Every refusal after a redirect is hostNotAllowed, a scheme included:
    // the page asked for an address it may reach, and the server sent it
    // elsewhere.
    if (const FetchCheck check = checkTarget(target, hosts, policy); !check.code.isEmpty())
        return refuse(kHostNotAllowed,
                      tr("A redirect led to %1, which is not allowed. %2")
                          .arg(target.toDisplayString(QUrl::RemoveUserInfo), check.message));

    FetchRequest next = from;
    next.url = target;
    // The fetch standard: a 303 becomes a GET unless it was a HEAD, and a 301
    // or 302 after a POST becomes a GET. Both lose the body and the headers
    // that describe it. 307 and 308 keep both.
    if ((status == 303 && from.method != "GET" && from.method != "HEAD")
        || ((status == 301 || status == 302) && from.method == "POST")) {
        next.method = QByteArrayLiteral("GET");
        next.body.clear();
        next.hasBody = false;
        for (const char *name : kBodyHeaders)
            removeHeader(next.headers, name);
    }
    // A token for one host should not reach another, even a listed one.
    if (target.host(QUrl::FullyEncoded).toLower() != from.url.host(QUrl::FullyEncoded).toLower()) {
        removeHeader(next.headers, "authorization");
        if (!next.accountHeader.isEmpty())
            removeHeader(next.headers, next.accountHeader.constData());
        next.accountHeader.clear();
    }
    return {std::move(next), {}, {}};
}

} // namespace mirantepages::plugins
