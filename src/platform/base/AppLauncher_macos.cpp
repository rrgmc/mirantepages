#include "platform/base/AppLauncher.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

namespace mirantepages::platform {

namespace {

// The bundle's path when hostDir is the Contents/MacOS folder of a bundle,
// else an empty string.
QString bundleOf(const QString &hostDir)
{
    const QString dir = QDir::cleanPath(hostDir);
    const QString suffix = QStringLiteral(".app/Contents/MacOS");
    if (!dir.endsWith(suffix))
        return {};
    return dir.chopped(QStringLiteral("/Contents/MacOS").size());
}

} // namespace

QString appExecutable(const QString &hostDir)
{
    const QString bundle = bundleOf(hostDir);
    if (!bundle.isEmpty())
        return bundle;
    return QDir(hostDir).filePath(QStringLiteral("mirantepages"));
}

bool launchApp(const QString &hostDir)
{
    const QString app = appExecutable(hostDir);
    if (!QFileInfo::exists(app))
        return false;
    if (!bundleOf(hostDir).isEmpty())
        return QProcess::startDetached(QStringLiteral("/usr/bin/open"), QStringList{app});
    return QProcess::startDetached(app, QStringList(), hostDir);
}

QString executableSuffix() { return {}; }

} // namespace mirantepages::platform
