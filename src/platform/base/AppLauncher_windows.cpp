#include "platform/base/AppLauncher.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mirantepages::platform {

QString appExecutable(const QString &hostDir)
{
    return QDir(hostDir).filePath(QStringLiteral("mirantepages.exe"));
}

bool launchApp(const QString &hostDir)
{
    const QString app = appExecutable(hostDir);
    if (!QFileInfo::exists(app))
        return false;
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
}

QString executableSuffix() { return QStringLiteral(".exe"); }

} // namespace mirantepages::platform
