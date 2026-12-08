#include "platform/base/AppFolders.h"

#include <QDir>
#include <QStorageInfo>

namespace mirantepages::platform {

bool runsFromTemporaryPlace(const QString &appDir)
{
    const QString dir = QDir::cleanPath(QDir::fromNativeSeparators(appDir));
    if (dir.contains(QStringLiteral("/AppTranslocation/")))
        return true;
    if (!dir.startsWith(QStringLiteral("/Volumes/")))
        return false;
    // A disk image is mounted read-only. An app kept on a second, writable
    // disk stays where it is. A path that names no volume counts as a disk
    // image, which is the likelier case.
    const QStorageInfo storage(dir);
    return !storage.isValid() || storage.isReadOnly();
}

} // namespace mirantepages::platform
