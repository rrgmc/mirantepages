#include "web/MobileMode.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QWebEngineUrlRequestInfo>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

#include <cmath>

namespace mirantepages {

QString mobileUserAgent(const QString &chromiumVersion)
{
    QString major = chromiumVersion.section(QLatin1Char('.'), 0, 0);
    if (major.isEmpty())
        major = QStringLiteral("0");
    return QStringLiteral("Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) "
                          "Chrome/%1.0.0.0 Mobile Safari/537.36")
        .arg(major);
}

QString mobileUserAgent()
{
    return mobileUserAgent(QString::fromLatin1(qWebEngineChromiumVersion()));
}

int mobileColumnWidth(double zoom)
{
    if (!std::isfinite(zoom) || zoom <= 0)
        zoom = 1.0;
    return static_cast<int>(std::lround(kMobileWidth * zoom));
}

QString mobileScript(const QString &userAgent)
{
    // The user agent as a JavaScript string literal.
    const QString literal = QString::fromUtf8(QJsonDocument(QJsonArray{userAgent}).toJson(QJsonDocument::Compact));
    return QStringLiteral(R"JS((function () {
    'use strict';
    const userAgent = %1[0];
    const define = (target, name, value) => {
        try {
            Object.defineProperty(target, name, { get: () => value, configurable: true, enumerable: true });
        } catch (e) {
        }
    };
    const realData = navigator.userAgentData;
    define(Navigator.prototype, 'userAgent', userAgent);
    define(Navigator.prototype, 'appVersion', userAgent.replace(/^Mozilla\//, ''));
    define(Navigator.prototype, 'platform', 'Linux armv81');
    define(Screen.prototype, 'width', %2);
    define(Screen.prototype, 'availWidth', %2);
    define(Screen.prototype, 'height', %3);
    define(Screen.prototype, 'availHeight', %3);
    if (!realData)
        return;
    const brands = realData.brands;
    const mobileValues = {
        mobile: true, platform: 'Android', platformVersion: '10.0.0', model: '',
        architecture: '', bitness: '', wow64: false, formFactors: ['Mobile']
    };
    const data = {
        brands: brands,
        mobile: true,
        platform: 'Android',
        getHighEntropyValues(hints) {
            return realData.getHighEntropyValues(hints).then((values) => {
                for (const key of Object.keys(mobileValues)) {
                    if (key in values)
                        values[key] = mobileValues[key];
                }
                return values;
            });
        },
        toJSON() {
            return { brands: brands, mobile: true, platform: 'Android' };
        }
    };
    define(Navigator.prototype, 'userAgentData', data);
})();
)JS")
        .arg(literal)
        .arg(kMobileWidth)
        .arg(kMobileHeight);
}

MobileRequestInterceptor::MobileRequestInterceptor(const QString &userAgent, QObject *parent)
    : QWebEngineUrlRequestInterceptor(parent)
    , userAgent(userAgent.toUtf8())
{
}

void MobileRequestInterceptor::interceptRequest(QWebEngineUrlRequestInfo &info)
{
    info.setHttpHeader(QByteArrayLiteral("User-Agent"), userAgent);
    info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Mobile"), QByteArrayLiteral("?1"));
    info.setHttpHeader(QByteArrayLiteral("Sec-CH-UA-Platform"), QByteArrayLiteral("\"Android\""));
}

} // namespace mirantepages
