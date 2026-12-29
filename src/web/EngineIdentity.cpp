#include "web/EngineIdentity.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QVariant>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineUrlRequestInfo>

namespace mirantepages {

namespace {

const char *const kOriginsProperty = "mirantepagesEngineIdentityOrigins";
const QString kScriptName = QStringLiteral("mirantepages-engine-identity");

} // namespace

QStringList engineIdentityOrigins()
{
    return {QStringLiteral("https://accounts.google.com"), QStringLiteral("https://accounts.youtube.com")};
}

QString originOf(const QUrl &url)
{
    const QString scheme = url.scheme();
    const int ownPort = scheme == QLatin1String("https") ? 443 : scheme == QLatin1String("http") ? 80 : -1;
    QString origin = scheme + QStringLiteral("://") + url.host(QUrl::FullyEncoded);
    if (url.port() != -1 && url.port() != ownPort)
        origin += QLatin1Char(':') + QString::number(url.port());
    return origin;
}

QString engineIdentityScript(const QString &userAgent, const QStringList &origins)
{
    // The values as JSON, which is also JavaScript.
    const QString values = QString::fromUtf8(
        QJsonDocument(QJsonArray{userAgent, QJsonArray::fromStringList(origins)}).toJson(QJsonDocument::Compact));
    // self.origin, not location: a blank frame inside a page has the page's.
    return QStringLiteral(R"JS((function () {
    'use strict';
    const [userAgent, origins] = %1;
    if (!origins.includes(self.origin))
        return;
    const define = (name, value) => {
        try {
            Object.defineProperty(Navigator.prototype, name, { get: () => value, configurable: true, enumerable: true });
        } catch (e) {
        }
    };
    define('userAgent', userAgent);
    define('appVersion', userAgent.replace(/^Mozilla\//, ''));
})();
)JS")
        .arg(values);
}

void setEngineIdentity(QWebEngineProfile *profile, const QString &engineAgent, const QString &cleanAgent,
                       const QStringList &origins)
{
    profile->setHttpUserAgent(cleanAgent);
    profile->setProperty(kOriginsProperty, origins);
    profile->setUrlRequestInterceptor(new EngineIdentityInterceptor(engineAgent, origins, profile));
    QWebEngineScript script;
    script.setName(kScriptName);
    script.setSourceCode(engineIdentityScript(engineAgent, origins));
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(true);
    profile->scripts()->insert(script);
}

QStringList engineIdentityOrigins(const QWebEngineProfile *profile)
{
    return profile ? profile->property(kOriginsProperty).toStringList() : QStringList();
}

EngineIdentityInterceptor::EngineIdentityInterceptor(const QString &engineAgent, const QStringList &origins,
                                                     QObject *parent)
    : QWebEngineUrlRequestInterceptor(parent)
    , engineAgent(engineAgent.toUtf8())
    , origins(origins)
{
}

void EngineIdentityInterceptor::interceptRequest(QWebEngineUrlRequestInfo &info)
{
    if (origins.contains(originOf(info.requestUrl())))
        info.setHttpHeader(QByteArrayLiteral("User-Agent"), engineAgent);
}

} // namespace mirantepages
