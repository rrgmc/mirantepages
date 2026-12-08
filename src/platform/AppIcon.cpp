// Adapted from mirante-core src/platform/Platform.cpp, its setAppIcon().
#include "platform/AppIcon.h"

#include <QApplication>
#include <QIcon>
#include <QString>

namespace mirantepages::platform {

void setAppIcon()
{
#if !defined(Q_OS_MACOS)
    // The sizes that tools/make-icons.mjs draws for the window icon.
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256, 512})
        icon.addFile(QStringLiteral(":/app/mirantepages-%1.png").arg(size), QSize(size, size));
    QApplication::setWindowIcon(icon);
#endif
}

} // namespace mirantepages::platform
