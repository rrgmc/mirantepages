// Adapted from mirante-core src/web/WebPage.cpp.
#include "web/WebPage.h"

#include "web/ChromeVersion.h"
#include "web/EngineIdentity.h"
#include "web/LoginDialog.h"

#include <QGuiApplication>
#include <QPointer>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineView>

#include <utility>
#include <vector>

namespace mirantepages {

namespace {

const char *const kUsersName = "mirantepagesPageUsers";
const QString kIdentityScriptName = QStringLiteral("mirantepages-identity");

// Counts the WebPages of a profile. It is a child of the profile, so it
// goes with it.
class PageUsers : public QObject {
public:
    explicit PageUsers(QWebEngineProfile *profile)
        : QObject(profile)
    {
        setObjectName(QString::fromLatin1(kUsersName));
    }

    static PageUsers *of(const QWebEngineProfile *profile)
    {
        if (!profile)
            return nullptr;
        return dynamic_cast<PageUsers *>(
            profile->findChild<QObject *>(QString::fromLatin1(kUsersName), Qt::FindDirectChildrenOnly));
    }

    static PageUsers *ensure(QWebEngineProfile *profile)
    {
        PageUsers *users = of(profile);
        return users ? users : new PageUsers(profile);
    }

    void acquire() { ++count; }

    void release()
    {
        if (count > 0)
            --count;
        if (count > 0)
            return;
        // A callback may add a page, or wait again.
        auto pending = std::move(waiting);
        waiting.clear();
        for (auto &[context, done] : pending) {
            if (context)
                done();
        }
    }

    int count = 0;
    std::vector<std::pair<QPointer<QObject>, std::function<void()>>> waiting;
};

} // namespace

int pagesUsing(const QWebEngineProfile *profile)
{
    const PageUsers *users = PageUsers::of(profile);
    return users ? users->count : 0;
}

void whenUnused(QWebEngineProfile *profile, QObject *context, std::function<void()> done)
{
    if (!profile || !context || !done)
        return;
    PageUsers *users = PageUsers::ensure(profile);
    if (users->count == 0) {
        done();
        return;
    }
    users->waiting.emplace_back(context, std::move(done));
}

WebPage::WebPage(QWebEngineProfile *profile, QObject *parent)
    : QWebEnginePage(profile, parent)
{
    // The count drops once the page is fully destroyed: destroyed() comes
    // after QWebEnginePage's destructor has let go of the profile.
    if (PageUsers *users = PageUsers::ensure(this->profile())) {
        users->acquire();
        connect(this, &QObject::destroyed, users, [users] { users->release(); });
    }
    // A failed load shows the PageArea's own message, not Chromium's page.
    settings()->setAttribute(QWebEngineSettings::ErrorPageEnabled, false);

    connect(this, &QWebEnginePage::newWindowRequested, this, [this](QWebEngineNewWindowRequest &request) {
        switch (classifyNewWindow(request.destination())) {
        case NewWindow::Browser:
            // A window without an address yet, which a script fills in,
            // cannot go to the browser: it opens as a temporary tab.
            if (!request.requestedUrl().isEmpty()) {
                emit browserRequested(request.requestedUrl());
                return;
            }
            emit newTabRequested(request);
            return;
        case NewWindow::TemporaryTab:
            emit newTabRequested(request);
            return;
        case NewWindow::LoginPopup:
            break;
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

void WebPage::setMobile(bool on)
{
    if (on == identity.mobile)
        return;
    identity.mobile = on;
    applyIdentity();
}

bool WebPage::isMobile() const { return identity.mobile; }

void WebPage::setChromeMajor(int major)
{
    if (major <= engineChromeMajor())
        major = 0;
    if (major == identity.chromeMajor)
        return;
    identity.chromeMajor = major;
    applyIdentity();
}

int WebPage::chromeMajor() const { return identity.chromeMajor; }

void WebPage::applyIdentity()
{
    setUrlRequestInterceptor(nullptr);
    delete identityInterceptor;
    identityInterceptor = nullptr;
    for (const QWebEngineScript &script : scripts().find(kIdentityScriptName))
        scripts().remove(script);
    if (!identity.isPlain()) {
        const QString userAgent = identityUserAgent(profile()->httpUserAgent(), identity);
        const QStringList engineOrigins = engineIdentityOrigins(profile());
        identityInterceptor = new IdentityRequestInterceptor(userAgent, identity, engineOrigins, this);
        setUrlRequestInterceptor(identityInterceptor);
        QWebEngineScript script;
        script.setName(kIdentityScriptName);
        script.setSourceCode(identityScript(userAgent, identity, engineOrigins));
        script.setInjectionPoint(QWebEngineScript::DocumentCreation);
        script.setWorldId(QWebEngineScript::MainWorld);
        script.setRunsOnSubFrames(true);
        scripts().insert(script);
    }
    // Phones show no scroll bars beside the page.
    settings()->setAttribute(QWebEngineSettings::ShowScrollBars, !identity.mobile);
}

PermissionHandling permissionHandling(QWebEnginePermission::PermissionType type)
{
    switch (type) {
    case QWebEnginePermission::PermissionType::ClipboardReadWrite:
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
        return NewWindow::Browser;
    case QWebEngineNewWindowRequest::InNewTab:
    case QWebEngineNewWindowRequest::InNewBackgroundTab:
        break;
    }
    return NewWindow::TemporaryTab;
}

bool showsNewTab(QWebEngineNewWindowRequest::DestinationType destination, Qt::KeyboardModifiers modifiers)
{
    if (destination == QWebEngineNewWindowRequest::InNewBackgroundTab)
        return true;
    return !modifiers.testFlag(Qt::ShiftModifier);
}

bool showsNewTab(const QWebEngineNewWindowRequest &request)
{
    return showsNewTab(request.destination(), QGuiApplication::queryKeyboardModifiers());
}

} // namespace mirantepages
