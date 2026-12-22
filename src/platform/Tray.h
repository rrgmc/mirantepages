// Adapted from mirante-core src/platform/Tray.h.
#pragma once

#include <QObject>
#include <QString>

#include <memory>

class QIcon;
class QMenu;

namespace mirantepages::platform {

// The icon in the Windows notification area, the macOS menu bar or the Linux
// system tray. See docs/ui.md#tray-and-global-hotkey.
//
// On macOS it is a native NSStatusItem, in Tray_macos.mm. Qt 6.8's QSystemTrayIcon
// aborts on macOS 27 when the icon is clicked: it reads the click count of an
// event that is no longer a mouse event. Mirante found this on Qt 6.8, and
// Qt 6.12 fixes it, so Qt 6.10 still needs the native item. Elsewhere it wraps
// QSystemTrayIcon, in Tray_windows_linux.cpp.
class Tray : public QObject
{
    Q_OBJECT

public:
    // False where there is no tray, for example GNOME without an extension, or
    // at sign-in before the taskbar has started.
    static bool isAvailable();
    // True where dockClickedInFront() can be sent: macOS only.
    static bool reportsDockClicks();

    // The menu must outlive the tray. The macOS menu bar shows monochromeIcon
    // as a template image: macOS draws its alpha in the menu bar's colour, so
    // it matches light and dark menu bars. Elsewhere the tray shows icon.
    Tray(const QIcon &icon, const QIcon &monochromeIcon, const QString &toolTip, QMenu *menu,
         QObject *parent = nullptr);
    ~Tray() override;

    // On macOS the tooltip shows only while the app is not hidden.
    void setToolTip(const QString &toolTip);

    // Shows or removes the Dock icon while the window is shown or hidden in the
    // menu bar. Showing it also brings the app to the front. An app the user
    // keeps in the Dock stays there, hidden as Command-H hides it, so the Dock
    // still shows that it runs. Does nothing outside macOS.
    void setDockIconVisible(bool visible);

signals:
    // A left click. On macOS a right click or a Control-click opens the menu
    // instead.
    void triggered();
    // macOS only: the app was opened again from the Finder or the Dock, or,
    // while hidden in the Dock, shown by Command-Tab. A second process does not
    // start there, so this is its way to bring the window back.
    void reopened();
    // macOS only: the Dock icon was clicked while the app was already the
    // active app, as opposed to a click that makes it active. Sent instead of
    // reopened() for that click. A reopen from the Finder while the app is
    // active counts too, as macOS sends the same event. See
    // docs/decisions/0082-a-dock-click-can-hide-the-app.md.
    void dockClickedInFront();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages::platform
