#pragma once

#include <QByteArray>
#include <QString>
#include <QWebEngineUrlRequestInterceptor>

namespace mirantepages {

// What one page tells sites about the browser when it differs from what its
// profile tells: the site's mobile version (decision 0041) and a newer
// Chrome version (decision 0056). WebPage sets the request interceptor and
// the script below on that page only, so other pages of the profile, with
// the same logins, keep the engine's values. See docs/web-views.md.
struct PageIdentity {
    bool mobile = false;
    // The Chrome major version to report when it is newer than the
    // engine's; 0 for the engine's own.
    int chromeMajor = 0;

    // Whether the page tells sites what its profile tells.
    bool isPlain() const { return !mobile && chromeMajor <= 0; }
    bool operator==(const PageIdentity &) const = default;
};

// The user agent of a page with this identity, from its profile's user
// agent: Chrome on Android's for the mobile version, and the newer Chrome
// version when it is newer than the profile's. Pure.
QString identityUserAgent(const QString &profileUserAgent, const PageIdentity &identity);

// The script that runs before a page's own scripts, in every frame, and
// shows the identity to JavaScript: navigator.userAgent and appVersion; for
// the mobile version also navigator.platform, a phone-sized screen and a
// mobile navigator.userAgentData; for a newer Chrome version the Chromium
// and Google Chrome brands of navigator.userAgentData and of its high
// entropy values. Touch values are left alone. Pure.
QString identityScript(const QString &userAgent, const PageIdentity &identity);

// A client hint header, such as Sec-CH-UA or Sec-CH-UA-Full-Version-List,
// with the Chromium and Google Chrome brands at `major`, or at
// "<major>.0.0.0" with fullVersions. Other brands keep their versions. Pure.
QByteArray clientHintWithChromeMajor(const QByteArray &header, int major, bool fullVersions);

// Sets the identity's user agent and client hints on every request of the
// page it is set on, with QWebEnginePage::setUrlRequestInterceptor(). The
// client hints that the request already carries are rewritten; the others
// are left out, as the site has not asked for them. The request that follows
// a redirect carries none yet, so its client hints keep the engine's
// version.
class IdentityRequestInterceptor : public QWebEngineUrlRequestInterceptor {
    Q_OBJECT
public:
    IdentityRequestInterceptor(const QString &userAgent, const PageIdentity &identity, QObject *parent = nullptr);

    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

private:
    QByteArray userAgent;
    PageIdentity identity;
};

} // namespace mirantepages
