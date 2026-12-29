#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWebEngineUrlRequestInterceptor>

class QWebEngineProfile;

namespace mirantepages {

// The app's profiles leave "QtWebEngine/<version>" out of their user agent.
// Google's sign-in pages refuse a browser that looks like Chrome and is not,
// so on their origins every page reports the engine's own user agent, with
// that part. See docs/web-views.md#engine-identity and decision 0114.

// The origins, such as "https://accounts.google.com", that see the engine's
// own user agent.
QStringList engineIdentityOrigins();

// A URL's origin as JavaScript's self.origin has it: the scheme, the host,
// and the port unless it is the scheme's own. Pure.
QString originOf(const QUrl &url);

// The script that runs before a page's own scripts, in every frame, and shows
// userAgent to JavaScript on these origins. Pure.
QString engineIdentityScript(const QString &userAgent, const QStringList &origins);

// Makes the profile report cleanAgent to every site, except to these origins,
// which see engineAgent. Called once, when the profile is set up.
void setEngineIdentity(QWebEngineProfile *profile, const QString &engineAgent, const QString &cleanAgent,
                       const QStringList &origins = engineIdentityOrigins());

// The origins given to setEngineIdentity() for this profile, or none. A page
// with an identity of its own (PageIdentity.h) leaves them alone.
QStringList engineIdentityOrigins(const QWebEngineProfile *profile);

// Sends the engine's user agent with the requests to the origins. Qt ignores
// the headers set on a request that follows a redirect, so that one request
// keeps the user agent of the request before it, into the origins and out of
// them. See docs/external-bugs.md.
class EngineIdentityInterceptor : public QWebEngineUrlRequestInterceptor {
    Q_OBJECT
public:
    EngineIdentityInterceptor(const QString &engineAgent, const QStringList &origins, QObject *parent = nullptr);

    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

private:
    QByteArray engineAgent;
    QStringList origins;
};

} // namespace mirantepages
