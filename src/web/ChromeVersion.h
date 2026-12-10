#pragma once

#include <QDate>
#include <QString>

namespace mirantepages {

// The Chrome version that a page reports to sites. A web page item may
// report a newer major version than Qt WebEngine's Chromium, for sites that
// refuse older browsers; PageIdentity sets it on that page. See
// docs/web-views.md#reported-chrome-version and decision 0058.

// The major version of a version such as "134.0.6998.208", or 0. Pure.
int chromeMajor(const QString &version);
// The major version of this Qt WebEngine's Chromium.
int engineChromeMajor();

// The user agent with its Chrome version replaced by "<major>.0.0.0", as
// Chrome's reduced user agent has it. Unchanged without a Chrome version.
// Pure.
QString userAgentWithChromeMajor(const QString &userAgent, int major);
// The major version in a user agent's "Chrome/<version>", or 0. Pure.
int chromeMajorOfUserAgent(const QString &userAgent);

// About the major version of Chrome's stable channel on a day, counting a
// release every four weeks from Chrome 143 on 2 December 2025. Chrome
// sometimes skips a week, so it can be one ahead. A page that reports a
// newer version reports this one. Pure.
int estimatedStableChromeMajor(const QDate &day);

} // namespace mirantepages
