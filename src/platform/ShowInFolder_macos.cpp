#include "platform/ShowInFolder.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

namespace mirantepages::platform {

void showInFolder(const QString &path)
{
    const QFileInfo info(path);
    if (info.exists()) {
        // "open -R" reveals the file in Finder.
        QProcess::startDetached(QStringLiteral("/usr/bin/open"), {QStringLiteral("-R"), info.absoluteFilePath()});
        return;
    }
    if (info.absoluteDir().exists())
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

} // namespace mirantepages::platform
