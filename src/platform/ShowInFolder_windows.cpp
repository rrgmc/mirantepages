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
        // Explorer reads "/select," and the path as one argument, which
        // QProcess's own quoting would split, so the command line is given
        // as it is.
        QProcess explorer;
        explorer.setProgram(QStringLiteral("explorer.exe"));
        explorer.setNativeArguments(QStringLiteral("/select,\"%1\"").arg(QDir::toNativeSeparators(info.absoluteFilePath())));
        explorer.startDetached();
        return;
    }
    if (info.absoluteDir().exists())
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
}

} // namespace mirantepages::platform
