#pragma once

#include <QString>

namespace mirantepages {

// The values that a page in mobile version shows to sites, so they send
// their mobile version. PageIdentity sets them on the page. See
// docs/web-views.md#mobile-version and decision 0041.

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

} // namespace mirantepages
