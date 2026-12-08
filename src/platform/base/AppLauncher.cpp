#include "platform/base/AppLauncher.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace mirantepages::platform {

namespace {

#ifdef Q_OS_MACOS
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
#endif

} // namespace

QString appExecutable(const QString &hostDir)
{
#if defined(Q_OS_MACOS)
    const QString bundle = bundleOf(hostDir);
    if (!bundle.isEmpty())
        return bundle;
    return QDir(hostDir).filePath(QStringLiteral("mirantepages"));
#elif defined(Q_OS_WIN)
    return QDir(hostDir).filePath(QStringLiteral("mirantepages.exe"));
#else
    return QDir(hostDir).filePath(QStringLiteral("mirantepages"));
#endif
}

bool launchApp(const QString &hostDir)
{
    const QString app = appExecutable(hostDir);
    if (!QFileInfo::exists(app))
        return false;
#ifdef Q_OS_MACOS
    if (!bundleOf(hostDir).isEmpty())
        return QProcess::startDetached(QStringLiteral("/usr/bin/open"), QStringList{app});
#endif
#ifdef Q_OS_WIN
    // The host's standard input and output are Chrome's pipes, and Chrome
    // made them inheritable. QProcess would pass them on to the app, which
    // would keep them open after the host exits, so Chrome would not see the
    // host go. The app gets no handles of the host's.
    QProcess process;
    process.setProgram(app);
    process.setWorkingDirectory(hostDir);
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->inheritHandles = false;
        args->startupInfo->dwFlags &= ~STARTF_USESTDHANDLES;
    });
    return process.startDetached();
#else
    return QProcess::startDetached(app, QStringList(), hostDir);
#endif
}

QString executableSuffix()
{
#ifdef Q_OS_WIN
    return QStringLiteral(".exe");
#else
    return {};
#endif
}

} // namespace mirantepages::platform
