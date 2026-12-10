#include "platform/DockPins.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QVariantMap>

namespace mirantepages::platform {

namespace {

// The path with its links resolved when it exists, so a bundle reached
// through a link matches; otherwise only cleaned. A trailing slash goes.
QString comparablePath(const QString &path)
{
    if (path.isEmpty())
        return {};
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return QDir::cleanPath(canonical.isEmpty() ? path : canonical);
}

// The path of an entry's file-data, or an empty string.
QString entryPath(const QVariantMap &fileData)
{
    const QString text = fileData.value(QStringLiteral("_CFURLString")).toString();
    if (text.isEmpty())
        return {};
    // 0 marks a plain path; the Dock writes 15, a file URL.
    const int type = fileData.value(QStringLiteral("_CFURLStringType")).toInt();
    if (type == 0)
        return text;
    const QUrl url(text);
    return url.isLocalFile() ? url.toLocalFile() : QString();
}

} // namespace

bool dockKeepsApp(const QVariantList &persistentApps, const QString &bundleIdentifier, const QString &bundlePath)
{
    if (bundleIdentifier.isEmpty() || bundlePath.isEmpty())
        return false;
    const QString path = comparablePath(bundlePath);
    for (const QVariant &entry : persistentApps) {
        const QVariantMap tile = entry.toMap().value(QStringLiteral("tile-data")).toMap();
        if (tile.value(QStringLiteral("bundle-identifier")).toString() != bundleIdentifier)
            continue;
        const QString pinned = entryPath(tile.value(QStringLiteral("file-data")).toMap());
        if (!pinned.isEmpty() && comparablePath(pinned) == path)
            return true;
    }
    return false;
}

} // namespace mirantepages::platform
