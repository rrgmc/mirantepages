#include "host/ExtensionNames.h"

#include <QtGlobal>

namespace mirantepages::extension {

QString serverName()
{
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = qEnvironmentVariable("USERNAME");
    return serverNameFor(user);
}

QString serverNameFor(const QString &userName)
{
    if (userName.isEmpty())
        return QStringLiteral("mirantepages-user");
    QString safe;
    safe.reserve(userName.size());
    for (const QChar c : userName) {
        const bool allowed = (c >= QLatin1Char('a') && c <= QLatin1Char('z'))
            || (c >= QLatin1Char('A') && c <= QLatin1Char('Z'))
            || (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || c == QLatin1Char('.') || c == QLatin1Char('_') || c == QLatin1Char('-');
        safe.append(allowed ? c : QLatin1Char('_'));
    }
    return QStringLiteral("mirantepages-") + safe;
}

QString hostExecutableName()
{
#ifdef Q_OS_WIN
    return QStringLiteral("mirantepages-host.exe");
#else
    return QStringLiteral("mirantepages-host");
#endif
}

} // namespace mirantepages::extension
