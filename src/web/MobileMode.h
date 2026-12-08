#pragma once

#include <QByteArray>
#include <QString>
#include <QWebEngineUrlRequestInterceptor>

namespace mirantepages {

// The values that a page in mobile version shows to sites, so they send
// their mobile version. See docs/web-views.md#mobile-version and decision
// 0041.

// The width, in CSS pixels, of the column that shows a page in mobile
// version: the width of a common Android phone.
constexpr int kMobileWidth = 412;
// The screen height that a page in mobile version reports.
constexpr int kMobileHeight = 915;

// The reduced user agent of Chrome on Android, with the major version of
// chromiumVersion, such as "134.0.6998.208". Pure, for tests.
QString mobileUserAgent(const QString &chromiumVersion);
// The user agent for this Qt WebEngine's Chromium.
QString mobileUserAgent();

// The column width, in device-independent pixels, that shows kMobileWidth
// CSS pixels at this zoom. Pure, for tests.
int mobileColumnWidth(double zoom);

// The script that runs before a page's own scripts and shows the mobile
// values to JavaScript: navigator.userAgent, appVersion, platform and
// userAgentData, and a phone-sized screen. Touch values are left alone.
QString mobileScript(const QString &userAgent);

// Sets the mobile user agent and client hints on every request of the page
// it is set on, with QWebEnginePage::setUrlRequestInterceptor().
class MobileRequestInterceptor : public QWebEngineUrlRequestInterceptor {
    Q_OBJECT
public:
    explicit MobileRequestInterceptor(const QString &userAgent, QObject *parent = nullptr);

    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

private:
    QByteArray userAgent;
};

} // namespace mirantepages
