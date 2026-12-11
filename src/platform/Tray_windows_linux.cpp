// Adapted from mirante-core src/platform/Tray.cpp. The Windows and Linux part;
// macOS has its own in Tray_macos.mm.
#include "platform/Tray.h"

#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

namespace mirantepages::platform {

struct Tray::Private
{
    QSystemTrayIcon *icon = nullptr;
};

bool Tray::isAvailable() { return QSystemTrayIcon::isSystemTrayAvailable(); }

bool Tray::reportsDockClicks() { return false; }

Tray::Tray(const QIcon &icon, const QIcon &monochromeIcon, const QString &toolTip, QMenu *menu,
           QObject *parent)
    : QObject(parent)
    , d(std::make_unique<Private>())
{
    Q_UNUSED(monochromeIcon);
    d->icon = new QSystemTrayIcon(icon, this);
    d->icon->setToolTip(toolTip);
    d->icon->setContextMenu(menu);
    connect(d->icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            emit triggered();
    });
    d->icon->show();
}

Tray::~Tray() = default;

void Tray::setToolTip(const QString &toolTip) { d->icon->setToolTip(toolTip); }

void Tray::setDockIconVisible(bool visible) { Q_UNUSED(visible); }

} // namespace mirantepages::platform

