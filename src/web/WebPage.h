// Adapted from mirante-core src/web/WebPage.h.
#pragma once

#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEnginePermission>

class QWebEngineProfile;

namespace mirantepages {

// The page of a web tab or of a sign-in dialog. It opens sign-in popups in
// a LoginDialog, hands other new tabs and windows to its view as temporary
// tabs, and denies the permissions that are never asked. See
// docs/web-views.md#page-behaviour.
class WebPage : public QWebEnginePage {
    Q_OBJECT
public:
    // The profile must outlive the page.
    explicit WebPage(QWebEngineProfile *profile, QObject *parent = nullptr);

signals:
    // A permission that the user decides on: the clipboard or
    // notifications. The PageArea showing the page asks in its bar.
    void permissionToAsk(QWebEnginePermission permission);
    // A link or script asked for a new tab or window that is not a sign-in
    // popup. A receiver opens a temporary tab and calls request.openIn()
    // with its page before returning. Without one, the request is dropped.
    void newTabRequested(QWebEngineNewWindowRequest &request);
};

// Whether a permission is asked or denied without asking. Pure, for tests.
enum class PermissionHandling { Ask, Deny };
PermissionHandling permissionHandling(QWebEnginePermission::PermissionType type);

// How a request for a new window is handled: a window with features, such
// as an OAuth sign-in window (InNewDialog), opens in a LoginDialog; new
// tabs, background tabs and plain windows open as temporary tabs. Pure, for
// tests.
enum class NewWindow { LoginPopup, TemporaryTab };
NewWindow classifyNewWindow(QWebEngineNewWindowRequest::DestinationType destination);

} // namespace mirantepages
