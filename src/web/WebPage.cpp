// Adapted from mirante-core src/web/WebPage.cpp.
#include "web/WebPage.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
WebPage::WebPage(QWebEngineProfile *profile, QObject *parent)
    : QWebEnginePage(profile, parent)
{
}

PermissionHandling permissionHandling(QWebEnginePermission::PermissionType) { return PermissionHandling::Deny; }

NewWindow classifyNewWindow(QWebEngineNewWindowRequest::DestinationType) { return NewWindow::TemporaryTab; }

} // namespace mirantepages
