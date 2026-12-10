#include "web/MobileMode.h"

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

} // namespace mirantepages
