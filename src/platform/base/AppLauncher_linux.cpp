#include "platform/base/AppLauncher.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

namespace mirantepages::platform {

QString appExecutable(const QString &hostDir)
{
    return QDir(hostDir).filePath(QStringLiteral("mirantepages"));
}

bool launchApp(const QString &hostDir)
{
    const QString app = appExecutable(hostDir);
    if (!QFileInfo::exists(app))
        return false;
    return QProcess::startDetached(app, QStringList(), hostDir);
}

QString executableSuffix() { return {}; }

} // namespace mirantepages::platform
