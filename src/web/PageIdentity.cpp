#include "web/PageIdentity.h"

#include "web/ChromeVersion.h"
#include "web/EngineIdentity.h"
#include "web/MobileMode.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QWebEngineUrlRequestInfo>

namespace mirantepages {

namespace {

// A brand of a client hint header, such as `"Google Chrome";v="134"`.
const QRegularExpression &chromeBrand()
{
    static const QRegularExpression brand(QStringLiteral(R"re("(Chromium|Google Chrome)";v="[^"]*")re"));
    return brand;
}

// The header's value, whatever the case of its name, or nothing.
const QByteArray *headerValue(const QHash<QByteArray, QByteArray> &headers, const QByteArray &name)
{
    for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
        if (it.key().compare(name, Qt::CaseInsensitive) == 0)
            return &it.value();
    }
    return nullptr;
}

} // namespace

QString identityUserAgent(const QString &profileUserAgent, const PageIdentity &identity)
{
    const int own = chromeMajorOfUserAgent(profileUserAgent);
    const int major = identity.chromeMajor > own ? identity.chromeMajor : own;
    if (identity.mobile)
        return major > 0 ? mobileUserAgent(QString::number(major)) : mobileUserAgent();
    if (major > own && own > 0)
        return userAgentWithChromeMajor(profileUserAgent, major);
    return profileUserAgent;
}

QString identityScript(const QString &userAgent, const PageIdentity &identity, const QStringList &engineOrigins)
{
    // The user agent and the origins as JSON, which is also JavaScript.
    const QString literal = QString::fromUtf8(
        QJsonDocument(QJsonArray{userAgent, QJsonArray::fromStringList(engineOrigins)}).toJson(QJsonDocument::Compact));
    return QStringLiteral(R"JS((function () {
    'use strict';
    const [userAgent, engineOrigins] = %1;
    if (engineOrigins.includes(self.origin))
        return;
    const mobile = %2;
    const major = %3;
    const define = (target, name, value) => {
        try {
            Object.defineProperty(target, name, { get: () => value, configurable: true, enumerable: true });
        } catch (e) {
        }
    };
    const realData = navigator.userAgentData;
    define(Navigator.prototype, 'userAgent', userAgent);
    define(Navigator.prototype, 'appVersion', userAgent.replace(/^Mozilla\//, ''));
    if (mobile) {
        define(Navigator.prototype, 'platform', 'Linux armv81');
        define(Screen.prototype, 'width', %4);
        define(Screen.prototype, 'availWidth', %4);
        define(Screen.prototype, 'height', %5);
        define(Screen.prototype, 'availHeight', %5);
    }
    // The browser's own object stays, with its prototype's getters and
    // methods changed, so type checks on it still pass.
    if (!realData || typeof NavigatorUAData === 'undefined')
        return;
    const proto = NavigatorUAData.prototype;
    // The Chromium and Google Chrome brands at the newer version.
    const withMajor = (list, full) => {
        if (!major || !Array.isArray(list))
            return list;
        return list.map((b) => (b.brand === 'Chromium' || b.brand === 'Google Chrome')
            ? { brand: b.brand, version: full ? major + '.0.0.0' : String(major) } : b);
    };
    const brands = Object.freeze(withMajor(realData.brands, false));
    const isMobile = mobile ? true : realData.mobile;
    const platform = mobile ? 'Android' : realData.platform;
    const mobileValues = {
        mobile: true, platform: 'Android', platformVersion: '10.0.0', model: '',
        architecture: '', bitness: '', wow64: false, formFactors: ['Mobile']
    };
    const method = (name, value) => {
        try {
            Object.defineProperty(proto, name, { value: value, configurable: true, writable: true });
        } catch (e) {
        }
    };
    const realHighEntropy = proto.getHighEntropyValues;
    define(proto, 'brands', brands);
    define(proto, 'mobile', isMobile);
    define(proto, 'platform', platform);
    method('getHighEntropyValues', function (hints) {
        return realHighEntropy.call(this, hints).then((values) => {
            if (mobile) {
                for (const key of Object.keys(mobileValues)) {
                    if (key in values)
                        values[key] = mobileValues[key];
                }
            }
            if (major) {
                if ('brands' in values)
                    values.brands = withMajor(values.brands, false);
                if ('fullVersionList' in values)
                    values.fullVersionList = withMajor(values.fullVersionList, true);
                if ('uaFullVersion' in values)
                    values.uaFullVersion = major + '.0.0.0';
            }
            return values;
        });
    });
    method('toJSON', function () {
        return { brands: brands, mobile: isMobile, platform: platform };
    });
})();
)JS")
        .arg(literal)
        .arg(identity.mobile ? QStringLiteral("true") : QStringLiteral("false"))
        .arg(identity.chromeMajor > 0 ? identity.chromeMajor : 0)
        .arg(kMobileWidth)
        .arg(kMobileHeight);
}

QByteArray clientHintWithChromeMajor(const QByteArray &header, int major, bool fullVersions)
{
    const QString version = fullVersions ? QStringLiteral("%1.0.0.0").arg(major) : QString::number(major);
    QString text = QString::fromLatin1(header);
    text.replace(chromeBrand(), QStringLiteral("\"\\1\";v=\"%1\"").arg(version));
    return text.toLatin1();
}

IdentityRequestInterceptor::IdentityRequestInterceptor(const QString &userAgent, const PageIdentity &identity,
                                                       const QStringList &engineOrigins, QObject *parent)
    : QWebEngineUrlRequestInterceptor(parent)
    , userAgent(userAgent.toUtf8())
    , identity(identity)
    , engineOrigins(engineOrigins)
{
}

void IdentityRequestInterceptor::interceptRequest(QWebEngineUrlRequestInfo &info)
{
    if (engineOrigins.contains(originOf(info.requestUrl())))
        return;
    info.setHttpHeader(QByteArrayLiteral("User-Agent"), userAgent);
    if (identity.mobile) {
        info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Mobile"), QByteArrayLiteral("?1"));
        info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Platform"), QByteArrayLiteral("\"Android\""));
    }
    if (identity.chromeMajor <= 0)
        return;
    const QHash<QByteArray, QByteArray> headers = info.httpHeaders();
    // A request that follows a redirect reaches the interceptor without its
    // client hints: Chromium adds them afterwards, with the engine's
    // version, and nothing here can change them.
    if (const QByteArray *brands = headerValue(headers, QByteArrayLiteral("Sec-CH-UA")))
        info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA"), clientHintWithChromeMajor(*brands, identity.chromeMajor, false));
    if (const QByteArray *list = headerValue(headers, QByteArrayLiteral("Sec-CH-UA-Full-Version-List")))
        info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Full-Version-List"),
                           clientHintWithChromeMajor(*list, identity.chromeMajor, true));
    if (headerValue(headers, QByteArrayLiteral("Sec-CH-UA-Full-Version")))
        info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Full-Version"),
                           QStringLiteral("\"%1.0.0.0\"").arg(identity.chromeMajor).toLatin1());
}

} // namespace mirantepages
