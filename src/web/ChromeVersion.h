#pragma once

#include <QDate>
#include <QString>
#include <QVariantMap>

class QWebEngineProfile;

namespace mirantepages {

// The Chrome version that a profile's pages report to sites. A profile may
// report a newer major version than Qt WebEngine's Chromium, for sites that
// refuse older browsers. See docs/web-views.md#reported-chrome-version and
// decision 0054.

// The major version of a version such as "134.0.6998.208", or 0. Pure.
int chromeMajor(const QString &version);
// The major version of this Qt WebEngine's Chromium.
int engineChromeMajor();

// The major version that a profile asking for `requested` reports: the
// newer of it and the engine's. Pure.
int reportedChromeMajor(int requested, int engineMajor);

// The user agent with its Chrome version replaced by "<major>.0.0.0", as
// Chrome's reduced user agent has it. Unchanged without a Chrome version.
// Pure.
QString userAgentWithChromeMajor(const QString &userAgent, int major);
// The major version in a user agent's "Chrome/<version>", or 0. Pure.
int chromeMajorOfUserAgent(const QString &userAgent);

// The client hints' brand list, brand to full version, with the Chromium
// and Google Chrome brands at "<major>.0.0.0". Other brands, such as the
// "Not A Brand" one, keep their versions. Pure.
QVariantMap brandsWithChromeMajor(const QVariantMap &brands, int major);

// About the major version of Chrome's stable channel on a day, counting a
// release every four weeks from Chrome 143 on 2 December 2025. Chrome
// sometimes skips a week, so it can be one ahead. The profile settings
// dialog suggests it. Pure.
int estimatedStableChromeMajor(const QDate &day);

// Makes the profile report `major` in its user agent and client hints, or
// its own version again when `major` is not newer than the engine's.
// cleanUserAgent is the profile's user agent with the engine's version.
// Pages take it on their next load.
void applyChromeMajor(QWebEngineProfile *profile, const QString &cleanUserAgent, int major);

} // namespace mirantepages
