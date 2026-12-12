// Adapted from mirante-core src/web/WebPage.h.
#pragma once

#include "web/PageIdentity.h"

#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEnginePermission>
#include <QUrl>

#include <functional>

class QWebEngineProfile;
class QWebEngineUrlRequestInterceptor;

namespace mirantepages {

// The page of a web tab or of a sign-in dialog. It opens sign-in popups in
// a LoginDialog, hands new windows to its view for the browser and new tabs
// as temporary tabs, and denies the permissions that are never asked. See
// docs/web-views.md#page-behaviour.
class WebPage : public QWebEnginePage {
    Q_OBJECT
public:
    // The profile must outlive the page.
    explicit WebPage(QWebEngineProfile *profile, QObject *parent = nullptr);

    // Shows the site's mobile version: the page sends Chrome on Android's
    // user agent, shows the same values to JavaScript and hides its scroll
    // bars. It takes effect at the next load; the caller reloads. See
    // docs/web-views.md#mobile-version.
    void setMobile(bool on);
    bool isMobile() const;
    // Reports this Chrome major version to sites, in the user agent and the
    // client hints, for this page only. A version that is not newer than
    // the engine's reports the engine's own. It takes effect at the next
    // load; the caller reloads. See docs/web-views.md#reported-chrome-version.
    void setChromeMajor(int major);
    int chromeMajor() const;   // 0 while the page reports the engine's

signals:
    // A permission that the user decides on: the clipboard or
    // notifications. The PageArea showing the page asks in its bar.
    void permissionToAsk(QWebEnginePermission permission);
    // A link or script asked for a new tab or background tab, or for a new
    // window without an address. A receiver opens a temporary tab and calls request.openIn()
    // with its page before returning. Without one, the request is dropped.
    void newTabRequested(QWebEngineNewWindowRequest &request);
    // A link asked for a new window, as Open Link in Browser in the page's
    // menu and Shift+click do. A receiver opens url in the browser. The
    // request itself is dropped, so the page opens no window.
    void browserRequested(const QUrl &url);

private:
    // Sets the interceptor and the script of the identity, or removes them
    // for a plain one.
    void applyIdentity();

    PageIdentity identity;
    // Set while the identity is not plain; a child of the page.
    QWebEngineUrlRequestInterceptor *identityInterceptor = nullptr;
};

// How many WebPages use the profile now, sign-in dialogs' pages included.
// A page counts from its construction until it is destroyed.
int pagesUsing(const QWebEngineProfile *profile);
// Calls done once no WebPage uses the profile: at once when none does now,
// else after the last one is destroyed. Nothing is called if context or the
// profile goes first. ProfileManager deletes a profile it released this way.
void whenUnused(QWebEngineProfile *profile, QObject *context, std::function<void()> done);

// Whether a permission is asked or denied without asking. Pure, for tests.
enum class PermissionHandling { Ask, Deny };
PermissionHandling permissionHandling(QWebEnginePermission::PermissionType type);

// How a request for a new window is handled: a window with features, such
// as an OAuth sign-in window (InNewDialog), opens in a LoginDialog; a plain
// window (InNewWindow) opens in the browser; new tabs and background tabs
// open as temporary tabs. Pure, for tests. See decision 0047.
enum class NewWindow { LoginPopup, Browser, TemporaryTab };
NewWindow classifyNewWindow(QWebEngineNewWindowRequest::DestinationType destination);

// Whether a temporary tab that a page opened becomes the current tab.
// Chromium asks for a background tab (InNewBackgroundTab) on a middle click
// or Ctrl+click on a link, and for a new tab (InNewTab) when Shift is added,
// as for a link with target="_blank". The app turns Shift around: a middle
// click shows the new tab, and Shift+middle click leaves it behind. A new
// tab without Shift, such as target="_blank", shows. Pure, for tests. See
// decision 0090.
bool showsNewTab(QWebEngineNewWindowRequest::DestinationType destination, Qt::KeyboardModifiers modifiers);

// showsNewTab() for a request, with the keys held now.
bool showsNewTab(const QWebEngineNewWindowRequest &request);

} // namespace mirantepages
