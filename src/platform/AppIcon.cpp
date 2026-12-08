// Adapted from mirante-core src/platform/Platform.cpp, its setAppIcon().
#include "platform/AppIcon.h"

#include <QApplication>
#include <QGuiApplication>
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
#if defined(Q_OS_LINUX)
    // Linux desktops match the windows to mirantepages.desktop, which the .deb
    // package installs, for the icon and the name in the dock.
    QGuiApplication::setDesktopFileName(QStringLiteral("mirantepages"));
#endif
}

} // namespace mirantepages::platform
