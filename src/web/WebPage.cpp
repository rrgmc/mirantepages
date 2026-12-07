// Adapted from mirante-core src/web/WebPage.cpp.
#include "web/WebPage.h"

#include "web/LoginDialog.h"

#include <QPointer>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>

#include <utility>
#include <vector>

namespace mirantepages {

namespace {

const char *const kUsersName = "mirantepagesPageUsers";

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
