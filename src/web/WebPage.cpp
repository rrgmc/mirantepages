// Adapted from mirante-core src/web/WebPage.cpp.
#include "web/WebPage.h"

#include "web/LoginDialog.h"

#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace mirantepages {

WebPage::WebPage(QWebEngineProfile *profile, QObject *parent)
    : QWebEnginePage(profile, parent)
{
    // A failed load shows the PageArea's own message, not Chromium's page.
    settings()->setAttribute(QWebEngineSettings::ErrorPageEnabled, false);

    connect(this, &QWebEnginePage::newWindowRequested, this, [this](QWebEngineNewWindowRequest &request) {
        if (classifyNewWindow(request.destination()) == NewWindow::TemporaryTab) {
            emit newTabRequested(request);
            return;
        }
        // The dialog belongs to the window that shows this page, so it stays
        // on top of it and closes with it.
        QWidget *owner = nullptr;
        if (QWebEngineView *view = QWebEngineView::forPage(this))
            owner = view->window();
        auto *dialog = new LoginDialog(this->profile(),request.requestedGeometry().size(), owner);
        request.openIn(dialog->page());
        dialog->show();
    });

    connect(this, &QWebEnginePage::permissionRequested, this, [this](QWebEnginePermission permission) {
        if (permissionHandling(permission.permissionType()) == PermissionHandling::Ask)
            emit permissionToAsk(permission);
        else
            permission.deny();
    });
}

PermissionHandling permissionHandling(QWebEnginePermission::PermissionType type)
{
    switch (type) {
    case QWebEnginePermission::PermissionType::ClipboardReadWrite:
    case QWebEnginePermission::PermissionType::Notifications:
        return PermissionHandling::Ask;
    default:
        break;
    }
    return PermissionHandling::Deny;
}

NewWindow classifyNewWindow(QWebEngineNewWindowRequest::DestinationType destination)
{
    switch (destination) {
    case QWebEngineNewWindowRequest::InNewDialog:
        return NewWindow::LoginPopup;
    case QWebEngineNewWindowRequest::InNewWindow:
    case QWebEngineNewWindowRequest::InNewTab:
    case QWebEngineNewWindowRequest::InNewBackgroundTab:
        break;
    }
    return NewWindow::TemporaryTab;
}

} // namespace mirantepages
