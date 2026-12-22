// Tests PluginFetchRules: the checks of the plugin API's fetch arguments
// (address, host, port, method, headers, body, responseType, timeoutMs) with
// their error codes, and where redirects may lead and what they keep. See
// docs/plans/m8-plugins-network.md#pluginfetchrules.
#include "plugins/PluginFetchRules.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTest>

using namespace mirantepages;
using namespace mirantepages::plugins;

namespace {

const QStringList kHosts = {QStringLiteral("api.example.com"), QStringLiteral("other.example.com"),
                            QStringLiteral("xn--bcher-kva.example")};

QJsonObject args(const QString &url = QStringLiteral("https://api.example.com/v1"))
{
    return QJsonObject{{QStringLiteral("url"), url}};
}

QJsonObject withBody(const QString &method, const QString &key, const QJsonValue &value)
{
    QJsonObject result = args();
    result.insert(QStringLiteral("method"), method);
    result.insert(key, value);
    return result;
}

QByteArray header(const FetchRequest &request, const QByteArray &lowerName)
{
    for (const auto &[name, value] : request.headers) {
        if (name.toLower() == lowerName)
            return value;
    }
    return {};
}

bool hasHeader(const FetchRequest &request, const QByteArray &lowerName)
{
    for (const auto &[name, value] : request.headers) {
        if (name.toLower() == lowerName)
            return true;
    }
    return false;
}

FetchRequest request(const QByteArray &method, const QString &url, bool body)
{
    FetchRequest result;
    result.url = QUrl(url);
    result.method = method;
    result.headers = {{"Authorization", "Bearer x"}, {"X-Kept", "1"}};
    if (body) {
        result.body = "payload";
        result.hasBody = true;
        result.headers.append({QByteArray("Content-Type"), QByteArray("application/json")});
        result.headers.append({QByteArray("Content-Language"), QByteArray("en")});
    }
    return result;
}

} // namespace

class TestPluginFetchRules : public QObject {
    Q_OBJECT

private slots:
    void defaults()
    {
        const FetchCheck check = checkFetch(args(QStringLiteral("https://api.example.com/v1?a=1#part")), kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        QVERIFY(check.request);
        QCOMPARE(check.request->url, QUrl(QStringLiteral("https://api.example.com/v1?a=1")));
        QCOMPARE(check.request->method, QByteArray("GET"));
        QVERIFY(check.request->headers.isEmpty());
        QVERIFY(!check.request->hasBody);
        QVERIFY(!check.request->binaryAnswer);
        QCOMPARE(check.request->timeoutMs, kMaxFetchTimeoutMs);
    }

    void address_data()
    {
        QTest::addColumn<QJsonValue>("url");
        QTest::addColumn<QString>("code");
        QTest::newRow("listed") << QJsonValue(QStringLiteral("https://api.example.com/")) << QString();
        QTest::newRow("upper-case host") << QJsonValue(QStringLiteral("https://API.Example.COM/x")) << QString();
        QTest::newRow("unicode host") << QJsonValue(QStringLiteral("https://bücher.example/")) << QString();
        QTest::newRow("port 443") << QJsonValue(QStringLiteral("https://api.example.com:443/")) << QString();
        QTest::newRow("port 8443") << QJsonValue(QStringLiteral("https://api.example.com:8443/"))
                                   << QStringLiteral("hostNotAllowed");
        QTest::newRow("port 80") << QJsonValue(QStringLiteral("https://api.example.com:80/"))
                                 << QStringLiteral("hostNotAllowed");
        QTest::newRow("http") << QJsonValue(QStringLiteral("http://api.example.com/")) << QStringLiteral("badRequest");
        QTest::newRow("ftp") << QJsonValue(QStringLiteral("ftp://api.example.com/")) << QStringLiteral("badRequest");
        QTest::newRow("user") << QJsonValue(QStringLiteral("https://me@api.example.com/"))
                              << QStringLiteral("badRequest");
        QTest::newRow("user and password") << QJsonValue(QStringLiteral("https://me:secret@api.example.com/"))
                                           << QStringLiteral("badRequest");
        QTest::newRow("unlisted host") << QJsonValue(QStringLiteral("https://evil.example.com/"))
                                       << QStringLiteral("hostNotAllowed");
        QTest::newRow("trailing dot") << QJsonValue(QStringLiteral("https://api.example.com./"))
                                      << QStringLiteral("hostNotAllowed");
        QTest::newRow("subdomain") << QJsonValue(QStringLiteral("https://x.api.example.com/"))
                                   << QStringLiteral("hostNotAllowed");
        QTest::newRow("relative") << QJsonValue(QStringLiteral("/v1/items")) << QStringLiteral("badRequest");
        QTest::newRow("empty") << QJsonValue(QString()) << QStringLiteral("badRequest");
        QTest::newRow("not valid") << QJsonValue(QStringLiteral("https://api.example.com:99999/"))
                                   << QStringLiteral("badRequest");
        QTest::newRow("bad percent") << QJsonValue(QStringLiteral("https://api.example.com/%zz"))
                                     << QStringLiteral("badRequest");
        QTest::newRow("not a string") << QJsonValue(42) << QStringLiteral("badRequest");
        QTest::newRow("missing") << QJsonValue(QJsonValue::Undefined) << QStringLiteral("badRequest");
        const QString base = QStringLiteral("https://api.example.com/");
        QTest::newRow("8,192 characters") << QJsonValue(base + QString(kMaxFetchUrl - base.size(), u'a'))
                                          << QString();
        QTest::newRow("8,193 characters") << QJsonValue(base + QString(kMaxFetchUrl - base.size() + 1, u'a'))
                                          << QStringLiteral("badRequest");
    }

    void address()
    {
        QFETCH(QJsonValue, url);
        QFETCH(QString, code);
        QJsonObject object;
        if (!url.isUndefined())
            object.insert(QStringLiteral("url"), url);
        const FetchCheck check = checkFetch(object, kHosts);
        QCOMPARE(check.code, code);
        QCOMPARE(bool(check.request), code.isEmpty());
        if (!code.isEmpty())
            QVERIFY(!check.message.isEmpty());
    }

    void policyForTests()
    {
        const FetchPolicy policy{QStringLiteral("http"), 8080};
        const QStringList hosts = {QStringLiteral("127.0.0.1")};
        QVERIFY(checkTarget(QUrl(QStringLiteral("http://127.0.0.1:8080/")), hosts, policy).code.isEmpty());
        QCOMPARE(checkTarget(QUrl(QStringLiteral("http://127.0.0.1/")), hosts, policy).code,
                 QStringLiteral("hostNotAllowed"));
        QCOMPARE(checkTarget(QUrl(QStringLiteral("http://127.0.0.1:8081/")), hosts, policy).code,
                 QStringLiteral("hostNotAllowed"));
        QCOMPARE(checkTarget(QUrl(QStringLiteral("https://127.0.0.1:8080/")), hosts, policy).code,
                 QStringLiteral("badRequest"));
        // The default policy reaches only https on its default port.
        QCOMPARE(checkTarget(QUrl(QStringLiteral("http://127.0.0.1:8080/")), hosts).code,
                 QStringLiteral("badRequest"));
    }

    void method_data()
    {
        QTest::addColumn<QJsonValue>("method");
        QTest::addColumn<QByteArray>("sent");
        QTest::newRow("get") << QJsonValue(QStringLiteral("get")) << QByteArray("GET");
        QTest::newRow("Head") << QJsonValue(QStringLiteral("Head")) << QByteArray("HEAD");
        QTest::newRow("pOsT") << QJsonValue(QStringLiteral("pOsT")) << QByteArray("POST");
        QTest::newRow("PUT") << QJsonValue(QStringLiteral("PUT")) << QByteArray("PUT");
        QTest::newRow("patch") << QJsonValue(QStringLiteral("patch")) << QByteArray("PATCH");
        QTest::newRow("Delete") << QJsonValue(QStringLiteral("Delete")) << QByteArray("DELETE");
        QTest::newRow("null") << QJsonValue(QJsonValue::Null) << QByteArray("GET");
        QTest::newRow("OPTIONS") << QJsonValue(QStringLiteral("OPTIONS")) << QByteArray();
        QTest::newRow("CONNECT") << QJsonValue(QStringLiteral("CONNECT")) << QByteArray();
        QTest::newRow("TRACE") << QJsonValue(QStringLiteral("TRACE")) << QByteArray();
        // Unicode upper-cases the long s into an ASCII S.
        QTest::newRow("long s") << QJsonValue(QStringLiteral("poſt")) << QByteArray();
        QTest::newRow("unicode GET") << QJsonValue(QStringLiteral("GEТ")) << QByteArray();   // Cyrillic Т
        QTest::newRow("empty") << QJsonValue(QString()) << QByteArray();
        QTest::newRow("number") << QJsonValue(1) << QByteArray();
    }

    void method()
    {
        QFETCH(QJsonValue, method);
        QFETCH(QByteArray, sent);
        QJsonObject object = args();
        object.insert(QStringLiteral("method"), method);
        const FetchCheck check = checkFetch(object, kHosts);
        if (sent.isEmpty()) {
            QCOMPARE(check.code, QStringLiteral("badRequest"));
        } else {
            QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
            QCOMPARE(check.request->method, sent);
        }
    }

    void forbiddenHeaders_data()
    {
        QTest::addColumn<QString>("name");
        for (const char *name :
             {"Cookie", "cookie", "HOST", "Origin", "Referer", "Content-Length", "Connection", "Transfer-Encoding",
              "Accept-Encoding", "Keep-Alive", "TE", "te", "Trailer", "Upgrade", "Expect", "Proxy-Authorization",
              "proxy-connection", "Proxy-Anything", "Sec-Fetch-Mode", "SEC-CH-UA", "sec-"})
            QTest::newRow(name) << QString::fromLatin1(name);
    }

    void forbiddenHeaders()
    {
        QFETCH(QString, name);
        QJsonObject object = args();
        object.insert(QStringLiteral("headers"), QJsonObject{{name, QStringLiteral("x")}});
        const FetchCheck check = checkFetch(object, kHosts);
        QCOMPARE(check.code, QStringLiteral("badRequest"));
    }

    void headers_data()
    {
        QTest::addColumn<QJsonValue>("headers");
        QTest::addColumn<bool>("allowed");
        QTest::newRow("allowed") << QJsonValue(QJsonObject{{QStringLiteral("Authorization"), QStringLiteral("Bearer t")},
                                                           {QStringLiteral("X-Token!#$%&'*+-.^_`|~"), QString()},
                                                           {QStringLiteral("User-Agent"), QStringLiteral("mine")}})
                                 << true;
        QTest::newRow("prefix-like name") << QJsonValue(QJsonObject{{QStringLiteral("Secret"), QStringLiteral("x")},
                                                                    {QStringLiteral("Proxyish"), QStringLiteral("x")}})
                                          << true;
        QTest::newRow("unicode value") << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("é")}})
                                       << true;
        QTest::newRow("null") << QJsonValue(QJsonValue::Null) << true;
        QTest::newRow("space in name") << QJsonValue(QJsonObject{{QStringLiteral("X Name"), QStringLiteral("x")}})
                                       << false;
        QTest::newRow("colon in name") << QJsonValue(QJsonObject{{QStringLiteral("X:Name"), QStringLiteral("x")}})
                                       << false;
        QTest::newRow("unicode name") << QJsonValue(QJsonObject{{QStringLiteral("X-Näme"), QStringLiteral("x")}})
                                      << false;
        QTest::newRow("empty name") << QJsonValue(QJsonObject{{QString(), QStringLiteral("x")}}) << false;
        QTest::newRow("CR LF in value")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a\r\nX-Evil: 1")}}) << false;
        QTest::newRow("LF in value") << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a\nb")}})
                                     << false;
        QTest::newRow("NUL in value")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QString(QStringLiteral("a")) + QChar(0)}}) << false;
        // QHttpHeaders drops a value with any control character but a tab.
        QTest::newRow("U+0001 in value")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a\x01" "b")}}) << false;
        QTest::newRow("DEL in value")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a\x7f" "b")}}) << false;
        QTest::newRow("tab in value") << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a\tb")}})
                                      << true;
        QTest::newRow("number value") << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), 1}}) << false;
        QTest::newRow("twice in different case") << QJsonValue(QJsonObject{{QStringLiteral("X-Name"), QStringLiteral("a")},
                                                                           {QStringLiteral("x-name"), QStringLiteral("b")}})
                                                 << false;
        QTest::newRow("an array") << QJsonValue(QJsonArray{QStringLiteral("X-Name")}) << false;
        QTest::newRow("a string") << QJsonValue(QStringLiteral("X-Name: a")) << false;

        QJsonObject many;
        for (int i = 0; i < kMaxFetchHeaders; ++i)
            many.insert(QStringLiteral("X-H%1").arg(i), QStringLiteral("v"));
        QTest::newRow("64 headers") << QJsonValue(many) << true;
        many.insert(QStringLiteral("X-One-More"), QStringLiteral("v"));
        QTest::newRow("65 headers") << QJsonValue(many) << false;

        QTest::newRow("value of 8,192 bytes")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Long"), QString(kMaxFetchHeaderValue, u'a')}}) << true;
        QTest::newRow("value of 8,193 bytes")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Long"), QString(kMaxFetchHeaderValue + 1, u'a')}}) << false;
        // 4,096 two-byte characters are 8,192 bytes; one more is over.
        QTest::newRow("value of 8,194 bytes in UTF-8")
            << QJsonValue(QJsonObject{{QStringLiteral("X-Long"), QString(kMaxFetchHeaderValue / 2 + 1, u'é')}})
            << false;
    }

    void headers()
    {
        QFETCH(QJsonValue, headers);
        QFETCH(bool, allowed);
        QJsonObject object = args();
        object.insert(QStringLiteral("headers"), headers);
        const FetchCheck check = checkFetch(object, kHosts);
        if (!allowed) {
            QCOMPARE(check.code, QStringLiteral("badRequest"));
            return;
        }
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        const QJsonObject given = headers.toObject();
        QCOMPARE(check.request->headers.size(), given.size());
        for (auto it = given.begin(); it != given.end(); ++it)
            QCOMPARE(header(*check.request, it.key().toLatin1().toLower()), it.value().toString().toUtf8());
    }

    void headerCaseKept()
    {
        QJsonObject object = args();
        object.insert(QStringLiteral("headers"), QJsonObject{{QStringLiteral("X-MiXeD"), QStringLiteral("v")}});
        const FetchCheck check = checkFetch(object, kHosts);
        QVERIFY(check.request);
        QCOMPARE(check.request->headers.first().first, QByteArray("X-MiXeD"));
    }

    void body()
    {
        // A string, sent as UTF-8, with the browser's default type.
        FetchCheck check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("body"), QStringLiteral("héllo")),
                                      kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        QVERIFY(check.request->hasBody);
        QCOMPARE(check.request->body, QStringLiteral("héllo").toUtf8());
        QCOMPARE(header(*check.request, "content-type"), QByteArray("text/plain;charset=UTF-8"));

        // An empty string is still a body.
        check = checkFetch(withBody(QStringLiteral("PUT"), QStringLiteral("body"), QString()), kHosts);
        QVERIFY(check.request);
        QVERIFY(check.request->hasBody);

        // Base64, sent as bytes.
        const QByteArray bytes("\x00\x01\xfe\xff", 4);
        check = checkFetch(withBody(QStringLiteral("PATCH"), QStringLiteral("bodyBase64"),
                                    QString::fromLatin1(bytes.toBase64())),
                           kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        QCOMPARE(check.request->body, bytes);
        QCOMPARE(header(*check.request, "content-type"), QByteArray("application/octet-stream"));

        // A given type is kept, whatever its case.
        QJsonObject object = withBody(QStringLiteral("POST"), QStringLiteral("body"), QStringLiteral("{}"));
        object.insert(QStringLiteral("headers"),
                      QJsonObject{{QStringLiteral("content-TYPE"), QStringLiteral("application/json")}});
        check = checkFetch(object, kHosts);
        QVERIFY(check.request);
        QCOMPARE(check.request->headers.size(), 1);
        QCOMPARE(header(*check.request, "content-type"), QByteArray("application/json"));

        // DELETE may have a body.
        check = checkFetch(withBody(QStringLiteral("DELETE"), QStringLiteral("body"), QStringLiteral("x")), kHosts);
        QVERIFY(check.request);

        // No body, no type.
        object = args();
        object.insert(QStringLiteral("method"), QStringLiteral("POST"));
        check = checkFetch(object, kHosts);
        QVERIFY(check.request);
        QVERIFY(!check.request->hasBody);
        QVERIFY(!hasHeader(*check.request, "content-type"));
    }

    void badBody_data()
    {
        QTest::addColumn<QJsonObject>("object");
        QTest::addColumn<QString>("code");
        QJsonObject both = withBody(QStringLiteral("POST"), QStringLiteral("body"), QStringLiteral("a"));
        both.insert(QStringLiteral("bodyBase64"), QStringLiteral("YQ=="));
        QTest::newRow("body and bodyBase64") << both << QStringLiteral("badRequest");
        QTest::newRow("bad base64") << withBody(QStringLiteral("POST"), QStringLiteral("bodyBase64"), QStringLiteral("a$b="))
                                    << QStringLiteral("badRequest");
        QTest::newRow("non-ASCII base64")
            << withBody(QStringLiteral("POST"), QStringLiteral("bodyBase64"), QStringLiteral("YQ€="))
            << QStringLiteral("badRequest");
        QTest::newRow("body not a string") << withBody(QStringLiteral("POST"), QStringLiteral("body"), QJsonObject{})
                                           << QStringLiteral("badRequest");
        QTest::newRow("bodyBase64 not a string")
            << withBody(QStringLiteral("POST"), QStringLiteral("bodyBase64"), 12) << QStringLiteral("badRequest");
        QTest::newRow("body with GET") << withBody(QStringLiteral("GET"), QStringLiteral("body"), QStringLiteral("a"))
                                       << QStringLiteral("badRequest");
        QTest::newRow("empty body with HEAD")
            << withBody(QStringLiteral("head"), QStringLiteral("body"), QString()) << QStringLiteral("badRequest");
        QJsonObject getDefault = args();
        getDefault.insert(QStringLiteral("bodyBase64"), QStringLiteral("YQ=="));
        QTest::newRow("bodyBase64 with the default GET") << getDefault << QStringLiteral("badRequest");
    }

    void badBody()
    {
        QFETCH(QJsonObject, object);
        QFETCH(QString, code);
        const FetchCheck check = checkFetch(object, kHosts);
        QCOMPARE(check.code, code);
        QVERIFY(!check.request);
    }

    void bodySize()
    {
        QString text(int(kMaxFetchBody), u'a');
        FetchCheck check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("body"), text), kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        QCOMPARE(check.request->body.size(), kMaxFetchBody);

        text.append(u'a');
        check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("body"), text), kHosts);
        QCOMPARE(check.code, QStringLiteral("tooLarge"));

        // Counted after decoding.
        const QByteArray bytes(kMaxFetchBody, '\x7f');
        check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("bodyBase64"),
                                    QString::fromLatin1(bytes.toBase64())),
                           kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("bodyBase64"),
                                    QString::fromLatin1((bytes + 'x').toBase64())),
                           kHosts);
        QCOMPARE(check.code, QStringLiteral("tooLarge"));

        // Counted in UTF-8 bytes.
        const QString wide(int(kMaxFetchBody / 2) + 1, u'é');
        check = checkFetch(withBody(QStringLiteral("POST"), QStringLiteral("body"), wide), kHosts);
        QCOMPARE(check.code, QStringLiteral("tooLarge"));
    }

    void responseType_data()
    {
        QTest::addColumn<QJsonValue>("type");
        QTest::addColumn<QString>("code");
        QTest::addColumn<bool>("binary");
        QTest::newRow("text") << QJsonValue(QStringLiteral("text")) << QString() << false;
        QTest::newRow("json") << QJsonValue(QStringLiteral("json")) << QString() << false;
        QTest::newRow("arrayBuffer") << QJsonValue(QStringLiteral("arrayBuffer")) << QString() << true;
        QTest::newRow("null") << QJsonValue(QJsonValue::Null) << QString() << false;
        QTest::newRow("blob") << QJsonValue(QStringLiteral("blob")) << QStringLiteral("badRequest") << false;
        QTest::newRow("arraybuffer") << QJsonValue(QStringLiteral("arraybuffer")) << QStringLiteral("badRequest")
                                     << false;
        QTest::newRow("JSON") << QJsonValue(QStringLiteral("JSON")) << QStringLiteral("badRequest") << false;
        QTest::newRow("number") << QJsonValue(1) << QStringLiteral("badRequest") << false;
    }

    void responseType()
    {
        QFETCH(QJsonValue, type);
        QFETCH(QString, code);
        QFETCH(bool, binary);
        QJsonObject object = args();
        object.insert(QStringLiteral("responseType"), type);
        const FetchCheck check = checkFetch(object, kHosts);
        QCOMPARE(check.code, code);
        if (code.isEmpty())
            QCOMPARE(check.request->binaryAnswer, binary);
    }

    void timeout_data()
    {
        QTest::addColumn<QJsonValue>("timeout");
        QTest::addColumn<int>("ms");   // 0: refused
        QTest::newRow("0") << QJsonValue(0) << 0;
        QTest::newRow("-1") << QJsonValue(-1) << 0;
        QTest::newRow("1") << QJsonValue(1) << 1;
        QTest::newRow("1.5") << QJsonValue(1.5) << 0;
        QTest::newRow("30,000") << QJsonValue(30000) << 30000;
        QTest::newRow("30,001") << QJsonValue(30001) << 0;
        QTest::newRow("a string") << QJsonValue(QStringLiteral("100")) << 0;
        QTest::newRow("null") << QJsonValue(QJsonValue::Null) << kMaxFetchTimeoutMs;
    }

    void timeout()
    {
        QFETCH(QJsonValue, timeout);
        QFETCH(int, ms);
        QJsonObject object = args();
        object.insert(QStringLiteral("timeoutMs"), timeout);
        const FetchCheck check = checkFetch(object, kHosts);
        if (ms == 0) {
            QCOMPARE(check.code, QStringLiteral("badRequest"));
        } else {
            QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
            QCOMPARE(check.request->timeoutMs, ms);
        }
    }

    void followedStatuses()
    {
        for (int status : {301, 302, 303, 307, 308})
            QVERIFY(isFollowedRedirect(status));
        for (int status : {200, 300, 304, 305, 306, 309, 404})
            QVERIFY(!isFollowedRedirect(status));
    }

    void redirectMethod_data()
    {
        QTest::addColumn<QByteArray>("method");
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("next");   // the method sent next
        QTest::addColumn<bool>("keepsBody");
        const QList<QByteArray> withBody = {"POST", "PUT", "PATCH", "DELETE"};
        for (int status : {301, 302, 303, 307, 308}) {
            for (const QByteArray &method : {QByteArray("GET"), QByteArray("HEAD"), QByteArray("POST"),
                                             QByteArray("PUT"), QByteArray("PATCH"), QByteArray("DELETE")}) {
                const bool hasBody = withBody.contains(method);
                QByteArray next = method;
                bool keepsBody = hasBody;
                if ((status == 303 && method != "GET" && method != "HEAD")
                    || ((status == 301 || status == 302) && method == "POST")) {
                    next = "GET";
                    keepsBody = false;
                }
                QTest::addRow("%s %d", method.constData(), status) << method << status << next << keepsBody;
            }
        }
    }

    void redirectMethod()
    {
        QFETCH(QByteArray, method);
        QFETCH(int, status);
        QFETCH(QByteArray, next);
        QFETCH(bool, keepsBody);
        const bool hasBody = method != "GET" && method != "HEAD";
        const FetchRequest from = request(method, QStringLiteral("https://api.example.com/a"), hasBody);
        const FetchCheck check =
            followRedirect(from, status, QUrl(QStringLiteral("https://api.example.com/b")), kHosts);
        QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
        QCOMPARE(check.request->method, next);
        QCOMPARE(check.request->hasBody, keepsBody);
        QCOMPARE(check.request->body, keepsBody ? QByteArray("payload") : QByteArray());
        // The headers that describe a body go with it; the others stay.
        QCOMPARE(hasHeader(*check.request, "content-type"), keepsBody);
        QCOMPARE(hasHeader(*check.request, "content-language"), keepsBody);
        QCOMPARE(header(*check.request, "x-kept"), QByteArray("1"));
        QCOMPARE(check.request->url, QUrl(QStringLiteral("https://api.example.com/b")));
    }

    void redirectAuthorization()
    {
        const FetchRequest from = request("GET", QStringLiteral("https://api.example.com/a"), false);
        FetchCheck check = followRedirect(from, 302, QUrl(QStringLiteral("https://API.example.com/b")), kHosts);
        QVERIFY(check.request);
        QCOMPARE(header(*check.request, "authorization"), QByteArray("Bearer x"));

        check = followRedirect(from, 302, QUrl(QStringLiteral("https://other.example.com/b")), kHosts);
        QVERIFY(check.request);
        QVERIFY(!hasHeader(*check.request, "authorization"));
        QCOMPARE(header(*check.request, "x-kept"), QByteArray("1"));
    }

    void account_data()
    {
        QTest::addColumn<QJsonValue>("value");
        QTest::addColumn<bool>("valid");
        QTest::addColumn<bool>("asks");
        QTest::addColumn<QString>("owner");
        QTest::newRow("none") << QJsonValue(QJsonValue::Undefined) << true << false << QString();
        QTest::newRow("null") << QJsonValue() << true << false << QString();
        QTest::newRow("false") << QJsonValue(false) << true << false << QString();
        QTest::newRow("true") << QJsonValue(true) << true << true << QString();
        QTest::newRow("owner") << QJsonValue(QStringLiteral("acme")) << true << true << QStringLiteral("acme");
        QTest::newRow("empty") << QJsonValue(QString()) << false << true << QString();
        QTest::newRow("number") << QJsonValue(1) << false << true << QString();
        QTest::newRow("too long") << QJsonValue(QString(kMaxFetchAccount + 1, u'a')) << false << true << QString();
    }

    void account()
    {
        QFETCH(QJsonValue, value);
        QFETCH(bool, valid);
        QFETCH(bool, asks);
        QFETCH(QString, owner);
        QJsonObject with = args();
        if (!value.isUndefined())
            with.insert(QStringLiteral("account"), value);
        QCOMPARE(asksForAccount(with), asks);
        const FetchCheck check = checkFetch(with, kHosts);
        QCOMPARE(check.request.has_value(), valid);
        if (!valid) {
            QCOMPARE(check.code, QStringLiteral("badRequest"));
            return;
        }
        QCOMPARE(check.request->account.has_value(), asks);
        QCOMPARE(check.request->account.value_or(QString()), owner);
    }

    void accountHeaderAddedOnce()
    {
        const FetchRequest from = request("GET", QStringLiteral("https://api.example.com/a"), false);
        FetchCheck check = addAccountHeader(from, {"PRIVATE-TOKEN", "abc"});
        QVERIFY(check.request);
        QCOMPARE(header(*check.request, "private-token"), QByteArray("abc"));
        // The page set the header itself.
        check = addAccountHeader(from, {"authorization", "Bearer abc"});
        QVERIFY(!check.request);
        QCOMPARE(check.code, QStringLiteral("badRequest"));
    }

    void redirectDropsTheAccountHeader()
    {
        const FetchCheck from = addAccountHeader(
            request("GET", QStringLiteral("https://api.example.com/a"), false), {"PRIVATE-TOKEN", "abc"});
        QVERIFY(from.request);
        FetchCheck check = followRedirect(*from.request, 302, QUrl(QStringLiteral("/b")), kHosts);
        QVERIFY(check.request);
        QCOMPARE(header(*check.request, "private-token"), QByteArray("abc"));
        check = followRedirect(*from.request, 302, QUrl(QStringLiteral("https://other.example.com/b")), kHosts);
        QVERIFY(check.request);
        QVERIFY(!hasHeader(*check.request, "private-token"));
        QCOMPARE(header(*check.request, "x-kept"), QByteArray("1"));
    }

    void redirectTargets_data()
    {
        QTest::addColumn<QString>("location");
        QTest::addColumn<QString>("result");   // the next address, or an error code
        QTest::newRow("relative path") << QStringLiteral("b?x=1") << QStringLiteral("https://api.example.com/v1/b?x=1");
        QTest::newRow("absolute path") << QStringLiteral("/c") << QStringLiteral("https://api.example.com/c");
        QTest::newRow("fragment dropped") << QStringLiteral("/c#top") << QStringLiteral("https://api.example.com/c");
        QTest::newRow("scheme-relative") << QStringLiteral("//other.example.com/d")
                                         << QStringLiteral("https://other.example.com/d");
        QTest::newRow("listed host") << QStringLiteral("https://other.example.com/")
                                     << QStringLiteral("https://other.example.com/");
        QTest::newRow("https to http") << QStringLiteral("http://api.example.com/")
                                       << QStringLiteral("hostNotAllowed");
        QTest::newRow("unlisted host") << QStringLiteral("https://evil.example.com/")
                                       << QStringLiteral("hostNotAllowed");
        QTest::newRow("other port") << QStringLiteral("https://api.example.com:8443/")
                                    << QStringLiteral("hostNotAllowed");
        QTest::newRow("user information") << QStringLiteral("https://me@api.example.com/")
                                          << QStringLiteral("hostNotAllowed");
        QTest::newRow("data") << QStringLiteral("data:text/plain,hi") << QStringLiteral("hostNotAllowed");
    }

    void redirectTargets()
    {
        QFETCH(QString, location);
        QFETCH(QString, result);
        const FetchRequest from = request("GET", QStringLiteral("https://api.example.com/v1/a"), false);
        const FetchCheck check = followRedirect(from, 301, QUrl(location), kHosts);
        if (result.startsWith(QLatin1String("https:"))) {
            QVERIFY2(check.code.isEmpty(), qPrintable(check.message));
            QCOMPARE(check.request->url, QUrl(result));
        } else {
            QCOMPARE(check.code, result);
            QVERIFY(!check.request);
            QVERIFY(!check.message.isEmpty());
        }
    }

    void redirectKeepsTheRest()
    {
        FetchRequest from = request("PUT", QStringLiteral("https://api.example.com/a"), true);
        from.binaryAnswer = true;
        from.timeoutMs = 1234;
        const FetchCheck check = followRedirect(from, 307, QUrl(QStringLiteral("/b")), kHosts);
        QVERIFY(check.request);
        QVERIFY(check.request->binaryAnswer);
        QCOMPARE(check.request->timeoutMs, 1234);
    }
};

QTEST_GUILESS_MAIN(TestPluginFetchRules)
#include "tst_plugin_fetch_rules.moc"
