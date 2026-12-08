#include "platform/base/AppFolders.h"

#include <QDir>
#include <QFileInfo>

namespace mirantepages::platform {

namespace {

const QString kManifest = QStringLiteral("manifest.json");

bool holdsManifest(const QString &folder)
{
    return !folder.isEmpty() && QFileInfo(folder + QLatin1Char('/') + kManifest).isFile();
}

} // namespace

QString packagedExtensionFolder(const QString &appDir)
{
    const QString dir = QDir::cleanPath(QDir::fromNativeSeparators(appDir));
    if (dir.endsWith(QStringLiteral(".app/Contents/MacOS")))
        return QDir::cleanPath(dir + QStringLiteral("/../Resources/extension"));
    return QDir::cleanPath(dir + QStringLiteral("/../extension"));
}

QString extensionFolder(const QString &appDir)
{
    const QString packaged = packagedExtensionFolder(appDir);
    if (holdsManifest(packaged))
        return packaged;
#ifdef MP_EXTENSION_DIST_DIR
    const QString dist = QDir::cleanPath(QDir::fromNativeSeparators(QString::fromUtf8(MP_EXTENSION_DIST_DIR)));
    if (holdsManifest(dist))
        return dist;
#endif
    return packaged;
}

bool runsFromTemporaryPlace(const QString &appDir)
{
#if defined(Q_OS_MACOS)
    const QString dir = QDir::cleanPath(QDir::fromNativeSeparators(appDir));
    return dir.startsWith(QStringLiteral("/Volumes/")) || dir.contains(QStringLiteral("/AppTranslocation/"));
#else
    Q_UNUSED(appDir);
    return false;
#endif
}

} // namespace mirantepages::platform
