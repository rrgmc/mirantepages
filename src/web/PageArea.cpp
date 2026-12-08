// Adapted from mirante-core src/web/PageArea.cpp.
#include "web/PageArea.h"

#include "web/WebPage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QStackedLayout>
#include <QVBoxLayout>
#include <QWebEngineLoadingInfo>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <QtDebug>

#include <algorithm>
#include <deque>

namespace mirantepages {

namespace {

// Chromium's code for a load that was stopped, for example by a new load or
// by a download. It is not a failure to show.
constexpr int kAbortedErrorCode = -3;

// Whether a failed load shows the failure message instead of the page.
// Chromium's network errors, such as a host that does not resolve, have
// negative codes. A positive code is an HTTP status, such as 404: the server
// sent a page, which Chrome shows, so the area shows it too.
bool showsFailure(QWebEngineLoadingInfo::ErrorDomain domain, int code)
{
    if (domain == QWebEngineLoadingInfo::HttpStatusCodeDomain)
        return false;
    return code < 0 && code != kAbortedErrorCode;
}

QString permissionQuestion(const QWebEnginePermission &permission)
{
    const QUrl origin = permission.origin();
    const QString site = origin.host().isEmpty() ? origin.toDisplayString() : origin.host();
    if (permission.permissionType() == QWebEnginePermission::PermissionType::Notifications)
        return PageArea::tr("%1 wants to show notifications.").arg(site);
    return PageArea::tr("%1 wants to read and write the clipboard.").arg(site);
}

// Holds the view, at full width or in a centred column of a set width, on
// the window's background colour.
class Column : public QWidget {
public:
    explicit Column(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("pageColumn"));
        setAutoFillBackground(true);
        setBackgroundRole(QPalette::Window);
    }

    void setView(QWidget *widget)
    {
        view = widget;
        place();
    }

    int columnWidth() const { return pixels; }
    void setColumnWidth(int value)
    {
        pixels = std::max(0, value);
        place();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        place();
    }

private:
    void place()
    {
        if (!view)
            return;
        const QRect area = rect();
        const int width = pixels > 0 ? std::min(pixels, area.width()) : area.width();
        view->setGeometry(area.x() + (area.width() - width) / 2, area.y(), width, area.height());
    }

    QWidget *view = nullptr;
    int pixels = 0;   // 0: full width
};

} // namespace

struct PageArea::Private {
    PageArea *q = nullptr;
    WebPage *page = nullptr;
    QWebEngineView *view = nullptr;
    Column *column = nullptr;

    // The permission bar asks about the first waiting permission.
    QFrame *permissionBar = nullptr;
    QLabel *permissionText = nullptr;
    std::deque<QWebEnginePermission> waiting;

    QStackedLayout *stack = nullptr;
    QWidget *failure = nullptr;
    QLabel *failureText = nullptr;
    QUrl failedUrl;

    void buildPermissionBar()
    {
        permissionBar = new QFrame(q);
        permissionBar->setObjectName(QStringLiteral("permissionBar"));
        permissionBar->setFrameShape(QFrame::StyledPanel);
        permissionBar->setAutoFillBackground(true);
        permissionBar->setBackgroundRole(QPalette::AlternateBase);

        permissionText = new QLabel(permissionBar);
        permissionText->setObjectName(QStringLiteral("permissionText"));
        permissionText->setWordWrap(true);

        auto *allow = new QPushButton(tr("Allow"), permissionBar);
        allow->setObjectName(QStringLiteral("allowPermission"));
        QObject::connect(allow, &QPushButton::clicked, q, [this] { answer(true); });

        auto *deny = new QPushButton(tr("Deny"), permissionBar);
        deny->setObjectName(QStringLiteral("denyPermission"));
        QObject::connect(deny, &QPushButton::clicked, q, [this] { answer(false); });

        auto *layout = new QHBoxLayout(permissionBar);
        layout->setContentsMargins(6, 2, 6, 2);
        layout->addWidget(permissionText, 1);
        layout->addWidget(allow);
        layout->addWidget(deny);
        permissionBar->hide();
    }

    void buildFailure()
    {
        failure = new QWidget(q);
        failure->setObjectName(QStringLiteral("loadFailure"));

        failureText = new QLabel(failure);
        failureText->setObjectName(QStringLiteral("failureText"));
        failureText->setAlignment(Qt::AlignCenter);
        failureText->setWordWrap(true);
        failureText->setTextInteractionFlags(Qt::TextSelectableByMouse);

        auto *reloadButton = new QPushButton(tr("Reload"), failure);
        reloadButton->setObjectName(QStringLiteral("failureReload"));
        QObject::connect(reloadButton, &QPushButton::clicked, q, [this] { q->reload(); });

        auto *layout = new QVBoxLayout(failure);
        layout->addStretch(1);
        layout->addWidget(failureText);
        layout->addWidget(reloadButton, 0, Qt::AlignHCenter);
        layout->addStretch(1);
    }

    void ask(const QWebEnginePermission &permission)
    {
        waiting.push_back(permission);
        showNext();
    }

    // Shows the first waiting permission that is still valid, or hides the
    // bar. A permission becomes invalid when its page goes away.
    void showNext()
    {
        while (!waiting.empty() && !waiting.front().isValid())
            waiting.pop_front();
        if (waiting.empty()) {
            permissionBar->hide();
            return;
        }
        permissionText->setText(permissionQuestion(waiting.front()));
        permissionBar->show();
    }

    // The profile keeps the answer, so the same site is not asked again.
    void answer(bool allow)
    {
        if (waiting.empty())
            return;
        QWebEnginePermission permission = waiting.front();
        waiting.pop_front();
        if (permission.isValid()) {
            if (allow)
                permission.grant();
            else
                permission.deny();
        }
        showNext();
    }

    void showMessage(const QUrl &url, const QString &text)
    {
        failedUrl = url;
        failureText->setText(text);
        stack->setCurrentWidget(failure);
    }

    void loadingChanged(const QWebEngineLoadingInfo &info)
    {
        switch (info.status()) {
        case QWebEngineLoadingInfo::LoadStartedStatus:
        case QWebEngineLoadingInfo::LoadSucceededStatus:
            stack->setCurrentWidget(column);
            break;
        case QWebEngineLoadingInfo::LoadFailedStatus: {
            qInfo().noquote() << "Load failed:" << info.url().toDisplayString() << "domain" << info.errorDomain()
                              << "code" << info.errorCode() << info.errorString();
            if (!showsFailure(info.errorDomain(), info.errorCode()))
                break;
            const QString reason =
                info.errorString().isEmpty() ? tr("Error %1").arg(info.errorCode()) : info.errorString();
            showMessage(info.url(), tr("Could not load %1\n%2").arg(info.url().toDisplayString(), reason));
            break;
        }
        case QWebEngineLoadingInfo::LoadStoppedStatus:
            break;
        }
    }
};

PageArea::PageArea(QWebEngineProfile *profile, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
    d->q = this;

    d->column = new Column(this);
    d->view = new QWebEngineView(d->column);
    d->column->setView(d->view);
    // The page is the view's child, so it goes before its profile does.
    d->page = new WebPage(profile ? profile : QWebEngineProfile::defaultProfile(), d->view);
    d->view->setPage(d->page);

    d->buildPermissionBar();
    d->buildFailure();

    d->stack = new QStackedLayout;
    d->stack->addWidget(d->column);
    d->stack->addWidget(d->failure);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->permissionBar);
    layout->addLayout(d->stack, 1);

    connect(d->page, &WebPage::permissionToAsk, this,
            [this](const QWebEnginePermission &permission) { d->ask(permission); });
    connect(d->page, &QWebEnginePage::loadingChanged, this,
            [this](const QWebEngineLoadingInfo &info) { d->loadingChanged(info); });
    // A page whose process ended, such as after a crash, would stay blank.
    connect(d->page, &QWebEnginePage::renderProcessTerminated, this,
            [this](QWebEnginePage::RenderProcessTerminationStatus status, int exitCode) {
                if (status == QWebEnginePage::NormalTerminationStatus)
                    return;
                qWarning().noquote() << "Page process ended:" << d->page->url().toDisplayString() << "status"
                                     << status << "exit code" << exitCode;
                d->showMessage(d->page->url(), tr("The page stopped.\n%1").arg(d->page->url().toDisplayString()));
            });
}

// The page may report while it goes, and the lambdas above use d. So the
// page is cut off and deleted, with its view, while d is still there.
PageArea::~PageArea()
{
    disconnect(d->page, nullptr, this, nullptr);
    delete d->view;
    d->view = nullptr;
    d->page = nullptr;
}

WebPage *PageArea::page() const { return d->page; }

QWebEngineView *PageArea::view() const { return d->view; }

void PageArea::reload(bool bypassCache)
{
    if (d->stack->currentWidget() == d->failure && d->failedUrl.isValid())
        d->page->load(d->failedUrl);
    else
        d->page->triggerAction(bypassCache ? QWebEnginePage::ReloadAndBypassCache : QWebEnginePage::Reload);
}

void PageArea::setColumnWidth(int pixels) { d->column->setColumnWidth(pixels); }

int PageArea::columnWidth() const { return d->column->columnWidth(); }

bool PageArea::showsMessage() const { return d->stack->currentWidget() == d->failure; }

QString PageArea::messageText() const { return showsMessage() ? d->failureText->text() : QString(); }

} // namespace mirantepages
