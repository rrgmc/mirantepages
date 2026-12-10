#include "web/ChromeVersion.h"

#include <QRegularExpression>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

namespace mirantepages {

namespace {

const QRegularExpression &chromeToken()
{
    static const QRegularExpression token(QStringLiteral("Chrome/([0-9]+)(\\.[0-9.]*)?"));
    return token;
}

} // namespace

int chromeMajor(const QString &version)
{
    bool ok = false;
    const int major = version.section(QLatin1Char('.'), 0, 0).toInt(&ok);
    return ok && major > 0 ? major : 0;
}

int engineChromeMajor() { return chromeMajor(QString::fromLatin1(qWebEngineChromiumVersion())); }

QString userAgentWithChromeMajor(const QString &userAgent, int major)
{
    QString result = userAgent;
    const QRegularExpressionMatch match = chromeToken().match(userAgent);
    if (match.hasMatch())
        result.replace(match.capturedStart(), match.capturedLength(), QStringLiteral("Chrome/%1.0.0.0").arg(major));
    return result;
}

int chromeMajorOfUserAgent(const QString &userAgent)
{
    const QRegularExpressionMatch match = chromeToken().match(userAgent);
    return match.hasMatch() ? chromeMajor(match.captured(1)) : 0;
}

int estimatedStableChromeMajor(const QDate &day)
{
    static const QDate chrome143(2025, 12, 2);
    const qint64 days = chrome143.daysTo(day);
    return days <= 0 ? 143 : 143 + static_cast<int>(days / 28);
}

} // namespace mirantepages
