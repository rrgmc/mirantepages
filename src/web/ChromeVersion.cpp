#include "web/ChromeVersion.h"

#include <QRegularExpression>
#include <QWebEngineClientHints>
#include <QWebEngineProfile>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

#include <algorithm>

namespace mirantepages {

namespace {

const QRegularExpression &chromeToken()
{
    static const QRegularExpression token(QStringLiteral("Chrome/([0-9]+)(\\.[0-9.]*)?"));
    return token;
}

QString fullVersion(int major) { return QStringLiteral("%1.0.0.0").arg(major); }

} // namespace

int chromeMajor(const QString &version)
{
    bool ok = false;
    const int major = version.section(QLatin1Char('.'), 0, 0).toInt(&ok);
    return ok && major > 0 ? major : 0;
}

int engineChromeMajor() { return chromeMajor(QString::fromLatin1(qWebEngineChromiumVersion())); }

int reportedChromeMajor(int requested, int engineMajor) { return std::max(requested, engineMajor); }

QString userAgentWithChromeMajor(const QString &userAgent, int major)
{
    QString result = userAgent;
    const QRegularExpressionMatch match = chromeToken().match(userAgent);
    if (match.hasMatch())
        result.replace(match.capturedStart(), match.capturedLength(), QStringLiteral("Chrome/") + fullVersion(major));
    return result;
}

int chromeMajorOfUserAgent(const QString &userAgent)
{
    const QRegularExpressionMatch match = chromeToken().match(userAgent);
    return match.hasMatch() ? chromeMajor(match.captured(1)) : 0;
}

QVariantMap brandsWithChromeMajor(const QVariantMap &brands, int major)
{
    QVariantMap result = brands;
    for (auto it = result.begin(); it != result.end(); ++it) {
        if (it.key() == QLatin1String("Chromium") || it.key() == QLatin1String("Google Chrome"))
            it.value() = fullVersion(major);
    }
    return result;
}

int estimatedStableChromeMajor(const QDate &day)
{
    static const QDate chrome143(2025, 12, 2);
    const qint64 days = chrome143.daysTo(day);
    return days <= 0 ? 143 : 143 + static_cast<int>(days / 28);
}

void applyChromeMajor(QWebEngineProfile *profile, const QString &cleanUserAgent, int major)
{
    QWebEngineClientHints *hints = profile->clientHints();
    hints->resetAll();
    const int engine = chromeMajorOfUserAgent(cleanUserAgent);
    if (major <= engine || engine == 0) {
        profile->setHttpUserAgent(cleanUserAgent);
        return;
    }
    profile->setHttpUserAgent(userAgentWithChromeMajor(cleanUserAgent, major));
    hints->setFullVersion(fullVersion(major));
    hints->setFullVersionList(brandsWithChromeMajor(hints->fullVersionList(), major));
}

} // namespace mirantepages
