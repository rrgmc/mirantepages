// The toolbar is adapted from mirante-core src/web/WebPanel.cpp.
#include "kinds/web/WebView.h"

#include "kinds/ItemContext.h"
#include "kinds/ItemKind.h"
#include "kinds/web/AddressField.h"
#include "kinds/web/BusyIndicators.h"
#include "kinds/web/CopyAddressButton.h"
#include "kinds/web/FindBar.h"
#include "web/ChromeVersion.h"
#include "web/MobileMode.h"
#include "web/PageArea.h"
#include "web/WebPage.h"

#include <QAction>
#include <QDate>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QKeySequence>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QRegularExpression>
#include <QStackedLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineHistory>
#include <QWebEngineContextMenuRequest>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEngineView>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>

namespace mirantepages {

namespace {

const QString kUrl = QStringLiteral("url");
const QString kZoom = QStringLiteral("zoom");

// Chrome's zoom steps.
constexpr double kZoomSteps[] = {0.25, 0.33, 0.5, 0.67, 0.75, 0.8, 0.9, 1.0, 1.1,
                                 1.25, 1.5,  1.75, 2.0, 2.5, 3.0, 4.0, 5.0};
constexpr double kMinZoom = kZoomSteps[0];
constexpr double kMaxZoom = kZoomSteps[std::size(kZoomSteps) - 1];
// Steps closer than this to the zoom count as the zoom itself.
constexpr double kZoomEpsilon = 0.001;

bool sameZoom(double a, double b) { return std::abs(a - b) < kZoomEpsilon; }

// The zoom kept in a config: 1 when missing or not a number, else within
// Chrome's range.
double zoomOf(const QJsonObject &config)
{
    const double zoom = config.value(kZoom).toDouble(1.0);
    if (!std::isfinite(zoom) || zoom <= 0)
        return 1.0;
    return std::clamp(zoom, kMinZoom, kMaxZoom);
}

// Whether an address can be a saved address: http or https with a host.
bool isPageAddress(const QUrl &url)
{
    return (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"))
        && !url.host().isEmpty();
}

// The address as Chromium shows it: without the fragment, without the
// scheme's default port, and with "/" for an empty path.
QUrl comparable(const QUrl &url)
{
    QUrl result = url.adjusted(QUrl::RemoveFragment | QUrl::NormalizePathSegments);
    if ((result.scheme() == QLatin1String("https") && result.port() == 443)
        || (result.scheme() == QLatin1String("http") && result.port() == 80))
        result.setPort(-1);
    if (!result.host().isEmpty() && result.path().isEmpty())
        result.setPath(QStringLiteral("/"));
    return result;
}

QToolButton *toolButton(QWidget *parent, const QString &objectName, const QString &text, const QString &toolTip)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setText(text);
    button->setToolTip(toolTip);
    button->setAutoRaise(true);
    return button;
}

QString withKeys(const QString &text, const QKeySequence &keys)
{
    return QStringLiteral("%1 (%2)").arg(text, keys.toString(QKeySequence::NativeText));
}

} // namespace

struct WebView::Private {
    explicit Private(ItemContext &context)
        : context(context)
    {
    }

    WebView *q = nullptr;
    ItemContext &context;

    // The toolbar has no parent until the tab group view takes it, and the
    // view deletes it, wherever it is by then.
    QPointer<QWidget> toolbar;
    QToolButton *back = nullptr;
    QToolButton *forward = nullptr;
    QToolButton *reload = nullptr;
    SpinningIcon *reloadSpinner = nullptr;   // turns the Reload icon while loading
    AddressField *address = nullptr;
    CopyAddressButton *copyAddress = nullptr;
    QToolButton *savePage = nullptr;
    std::function<bool(const QUrl &)> confirmSave;
    QToolButton *backToSaved = nullptr;
    QToolButton *browser = nullptr;

    FindBar *findBar = nullptr;
    BusyBar *busyBar = nullptr;   // along the top, while loading
    QStackedLayout *stack = nullptr;
    QWidget *blank = nullptr;   // the empty page area while unloaded
    PageArea *area = nullptr;   // nullptr while unloaded

    QUrl lastUrl;               // the current address at the last unload
    QString lastTitle;          // the page's title at the last unload
    double zoom = 1.0;
    bool mobile = false;        // the site's mobile version
    bool newerChrome = false;   // reports a newer Chrome version
    bool loading = false;       // the page is loading
    int refreshSeconds = 0;     // config.refresh: reloads on its own every so often; 0 for never
    QTimer *refreshTimer = nullptr;   // single shot, from the end of the last load
    bool loadPending = false;   // load() still owes its loadFinished()

    QUrl savedUrl() const
    {
        const QString text = context.config().value(kUrl).toString();
        return text.isEmpty() ? QUrl() : QUrl(text);
    }

    QUrl currentUrl() const
    {
        if (area) {
            const QUrl url = area->page()->url();
            return url.isEmpty() ? area->page()->requestedUrl() : url;
        }
        return lastUrl.isEmpty() ? savedUrl() : lastUrl;
    }

    void build()
    {
        busyBar = new BusyBar(q);
        findBar = new FindBar(q);
        blank = new QWidget(q);
        blank->setObjectName(QStringLiteral("unloadedPage"));
        stack = new QStackedLayout;
        stack->addWidget(blank);

        auto *layout = new QVBoxLayout(q);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(busyBar);
        layout->addWidget(findBar);
        layout->addLayout(stack, 1);

        buildToolbar();
        buildShortcuts();
    }

    void buildToolbar()
    {
        toolbar = new QWidget;
        toolbar->setObjectName(QStringLiteral("webToolbar"));

        back = toolButton(toolbar, QStringLiteral("backButton"), tr("Back"), tr("Back"));
        back->setIcon(context.lineIcon(QStringLiteral("back")));
        forward = toolButton(toolbar, QStringLiteral("forwardButton"), tr("Forward"), tr("Forward"));
        forward->setIcon(context.lineIcon(QStringLiteral("forward")));
        reload = toolButton(toolbar, QStringLiteral("reloadButton"), tr("Reload"), tr("Reload"));
        reloadSpinner = new SpinningIcon(reload, context.lineIcon(QStringLiteral("reload")));

        address = new AddressField(toolbar);
        address->setObjectName(QStringLiteral("address"));
        copyAddress = new CopyAddressButton(context, [this] { return currentUrl(); }, toolbar);

        savePage = toolButton(toolbar, QStringLiteral("savePageButton"), tr("Save this page"),
                              tr("Make this page the saved address"));
        savePage->setIcon(context.lineIcon(QStringLiteral("save-page")));
        savePage->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        backToSaved = toolButton(toolbar, QStringLiteral("backToSavedButton"), tr("Back to saved"),
                                 tr("Load the saved address"));
        backToSaved->setIcon(context.lineIcon(QStringLiteral("saved")));
        backToSaved->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        savePage->hide();
        backToSaved->hide();

        browser = toolButton(toolbar, QStringLiteral("browserButton"), tr("Open in Browser"),
                             withKeys(tr("Open in Browser"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O)));
        browser->setIcon(context.lineIcon(QStringLiteral("browser")));

        auto *layout = new QHBoxLayout(toolbar);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);
        layout->addWidget(back);
        layout->addWidget(forward);
        layout->addWidget(reload);
        layout->addWidget(address, 1);
        layout->addWidget(copyAddress);
        layout->addWidget(savePage);
        layout->addWidget(backToSaved);
        layout->addWidget(browser);

        QObject::connect(back, &QToolButton::clicked, q, [this] {
            if (area)
                area->view()->back();
        });
        QObject::connect(forward, &QToolButton::clicked, q, [this] {
            if (area)
                area->view()->forward();
        });
        QObject::connect(reload, &QToolButton::clicked, q, [this] { reloadOrStop(); });
        QObject::connect(address, &AddressField::addressEntered, q,
                         [this](const QString &text) { loadTyped(text); });
        QObject::connect(savePage, &QToolButton::clicked, q, [this] { saveCurrent(); });
        QObject::connect(backToSaved, &QToolButton::clicked, q, [this] { loadSaved(); });
        QObject::connect(browser, &QToolButton::clicked, q, [this] { openInBrowser(); });
    }

    // Actions on the view and on its toolbar, so they work while the focus
    // is in either, and only in this tab.
    void addShortcut(const QString &objectName, const QList<QKeySequence> &keys, std::function<void()> run)
    {
        auto *action = new QAction(q);
        action->setObjectName(objectName);
        action->setShortcuts(keys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        q->addAction(action);
        toolbar->addAction(action);
        QObject::connect(action, &QAction::triggered, q, std::move(run));
    }

    void buildShortcuts()
    {
        addShortcut(QStringLiteral("findAction"), {QKeySequence::Find}, [this] { findBar->openBar(); });
        addShortcut(QStringLiteral("zoomInAction"),
                    {QKeySequence(QKeySequence::ZoomIn), QKeySequence(Qt::CTRL | Qt::Key_Equal)},
                    [this] { zoomIn(); });
        addShortcut(QStringLiteral("zoomOutAction"), {QKeySequence(QKeySequence::ZoomOut)},
                    [this] { zoomOut(); });
        addShortcut(QStringLiteral("zoomResetAction"), {QKeySequence(Qt::CTRL | Qt::Key_0)},
                    [this] { setZoom(1.0); });
        addShortcut(QStringLiteral("openInBrowserAction"), {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O)},
                    [this] { openInBrowser(); });
    }

    // Makes the page area if there is none. Returns whether it made one.
    // The caller emits loadedChanged(true) after its last use of the area,
    // through announceLoaded(): a receiver, such as the view pool with a
    // limit of 0, may unload the view at once.
    bool ensureArea()
    {
        if (area)
            return false;
        area = new PageArea(context.profile(), q);
        area->setObjectName(QStringLiteral("pageArea"));
        stack->addWidget(area);
        stack->setCurrentWidget(area);

        WebPage *page = area->page();
        page->setZoomFactor(zoom);
        applyIdentity();
        QObject::connect(page, &WebPage::newTabRequested, q,
                         [this](QWebEngineNewWindowRequest &request) { context.openNewWindow(request); });
        QObject::connect(page, &WebPage::browserRequested, q,
                         [this](const QUrl &url) { context.openInBrowser({url}); });
        area->view()->setContextMenuPolicy(Qt::CustomContextMenu);
        QObject::connect(area->view(), &QWidget::customContextMenuRequested, q,
                         [this](const QPoint &pos) { showPageMenu(pos); });
        QObject::connect(page, &QWebEnginePage::urlChanged, q, [this] { updateToolbar(); });
        QObject::connect(page, &QWebEnginePage::loadingChanged, q,
                         [this](const QWebEngineLoadingInfo &info) { loadingChanged(info); });
        QObject::connect(page, &QWebEnginePage::loadFinished, q, [this](bool ok) { finished(ok); });
        QObject::connect(page, &QWebEnginePage::iconChanged, q, [this](const QIcon &icon) {
            if (!icon.isNull())
                context.setPageIcon(icon);
        });
        findBar->setPage(page);
        return true;
    }

    void announceLoaded(bool made)
    {
        if (made)
            emit q->loadedChanged(true);
    }

    void loadingChanged(const QWebEngineLoadingInfo &info)
    {
        switch (info.status()) {
        case QWebEngineLoadingInfo::LoadStartedStatus:
            loading = true;
            break;
        case QWebEngineLoadingInfo::LoadSucceededStatus:
            loading = false;
            takeFirstAddress(info.url());
            break;
        case QWebEngineLoadingInfo::LoadStoppedStatus:
        case QWebEngineLoadingInfo::LoadFailedStatus:
            loading = false;
            break;
        }
        restartRefresh();
        updateToolbar();
    }

    void finished(bool ok)
    {
        if (ok) {
            const QString title = area->page()->title();
            if (!title.isEmpty())
                context.setPageTitle(title);
        }
        // Chromium may reset the zoom when the page goes to another site.
        if (!sameZoom(area->page()->zoomFactor(), zoom))
            area->page()->setZoomFactor(zoom);
        updateToolbar();
        if (loadPending) {
            loadPending = false;
            emit q->loadFinished();
        }
    }

    // An item without a saved address takes the first page loaded in it
    // (decision 0026).
    void takeFirstAddress(const QUrl &url)
    {
        if (context.isTemporary() || !savedUrl().isEmpty() || !isPageAddress(url))
            return;
        QJsonObject config = context.config();
        config.insert(kUrl, url.toString());
        context.updateConfig(config);
    }

    void reloadOrStop()
    {
        if (!area)
            q->load();
        else if (loading)
            area->page()->triggerAction(QWebEnginePage::Stop);
        else
            area->reload();
    }

    void loadTyped(const QString &text)
    {
        const QUrl url = typedAddress(text);
        if (url.isEmpty())
            return;
        const bool made = ensureArea();
        area->page()->load(url);
        area->view()->setFocus(Qt::OtherFocusReason);
        updateToolbar();
        announceLoaded(made);
    }

    void loadSaved()
    {
        const QUrl saved = savedUrl();
        if (saved.isEmpty())
            return;
        const bool made = ensureArea();
        area->page()->load(saved);
        updateToolbar();
        announceLoaded(made);
    }

    void saveCurrent()
    {
        const QUrl current = currentUrl();
        if (!isPageAddress(current))
            return;
        if (confirmSave && !confirmSave(current))
            return;
        QJsonObject config = context.config();
        config.insert(kUrl, current.toString());
        context.updateConfig(config);
        updateButtons();
    }

    // Chromium's menu for the page, adapted. See adaptPageMenu().
    void showPageMenu(const QPoint &pos)
    {
        if (!area)
            return;
        QWebEngineView *view = area->view();
        const QWebEngineContextMenuRequest *request = view->lastContextMenuRequest();
        if (!request)
            return;
        QMenu *menu = view->createStandardContextMenu();
        menu->setAttribute(Qt::WA_DeleteOnClose);
        std::function<void()> addLink;
        if (context.canAddLink()) {
            const QUrl link = request->linkUrl();
            addLink = [this, link] { context.addLink(link); };
        }
        adaptPageMenu(menu, area->page()->action(QWebEnginePage::OpenLinkInNewWindow), request->linkUrl(), addLink);
        menu->popup(view->mapToGlobal(pos));
    }

    void openInBrowser()
    {
        const QUrl current = currentUrl();
        if (!current.isEmpty())
            context.openInBrowser({current});
    }

    void setZoom(double value)
    {
        applyZoom(value);
        QJsonObject config = context.config();
        const QJsonObject stored = config;
        if (sameZoom(zoom, 1.0))
            config.remove(kZoom);
        else
            config.insert(kZoom, zoom);
        if (config != stored)
            context.updateConfig(config);
    }

    void applyZoom(double value)
    {
        zoom = std::clamp(value, kMinZoom, kMaxZoom);
        if (area) {
            area->page()->setZoomFactor(zoom);
            area->setColumnWidth(mobile ? mobileColumnWidth(zoom) : 0);
        }
    }

    // Puts the page in the mobile or desktop version, and makes it report a
    // newer Chrome version or the engine's, before its next load.
    void applyIdentity()
    {
        area->page()->setMobile(mobile);
        area->page()->setChromeMajor(newerChrome ? estimatedStableChromeMajor(QDate::currentDate()) : 0);
        area->setColumnWidth(mobile ? mobileColumnWidth(zoom) : 0);
    }

    // Switches the version or the reported Chrome version, and reloads a
    // page that has an address so the site sees the change. An unloaded
    // view only keeps the values.
    void setIdentity(bool mobileValue, bool newerChromeValue)
    {
        mobile = mobileValue;
        newerChrome = newerChromeValue;
        if (!area)
            return;
        applyIdentity();
        // A first load that has not reached the page yet has nothing to
        // reload: load its address again instead.
        const QUrl url = currentUrl();
        if (url.isEmpty())
            return;
        if (area->page()->url().isEmpty())
            area->page()->load(url);
        else
            area->reload(true);
    }

    void updateToolbar()
    {
        QWebEngineHistory *history = area ? area->page()->history() : nullptr;
        back->setEnabled(history && history->canGoBack());
        forward->setEnabled(history && history->canGoForward());
        // While the page loads, the Reload icon turns and a stripe runs
        // along the top; a click on Reload then stops the load.
        reloadSpinner->setSpinning(loading);
        busyBar->setBusy(loading);
        reload->setText(loading ? tr("Stop") : tr("Reload"));
        reload->setToolTip(loading ? tr("Stop") : tr("Reload"));
        const QUrl current = currentUrl();
        address->setAddress(current.toDisplayString());
        copyAddress->setEnabled(!current.isEmpty());
        browser->setEnabled(!current.isEmpty());
        updateButtons();
    }

    // Whether an item's page is away from its saved address.
    bool isAway() const
    {
        const QUrl current = currentUrl();
        const QUrl saved = savedUrl();
        return !context.isTemporary() && !saved.isEmpty() && !current.isEmpty() && !sameAddress(current, saved);
    }

    // Save this page and Back to saved show for an item whose page is away
    // from its saved address. A page that cannot be saved, such as a local
    // file, can still go back.
    void updateButtons()
    {
        const QUrl current = currentUrl();
        const bool away = isAway();
        backToSaved->setVisible(away);
        savePage->setVisible(away && isPageAddress(current));
    }

    // The automatic reload counts from the end of the page's last load, any
    // load, so following a link starts the wait again. It waits while the
    // page loads and while it is unloaded. See docs/item-kinds.md#web-page.
    void restartRefresh()
    {
        if (refreshSeconds > 0 && area && !loading)
            refreshTimer->start(refreshSeconds * 1000);
        else
            refreshTimer->stop();
    }

    // A loaded page reloads. One that is frozen, as in a minimised window,
    // waits for the next turn, so the reload does not wake it.
    void refreshDue()
    {
        if (!area || loading)
            return;
        if (area->page()->lifecycleState() != QWebEnginePage::LifecycleState::Active) {
            restartRefresh();
            return;
        }
        area->reload();
    }

    // Deletes the page area. Its page may report on its way out, so it is
    // cut off first. It goes later, not now: unload() may run inside Qt
    // WebEngine's handling of the page, as when the view pool unloads a tab
    // that openRequest() has just handed a new page, and Qt still uses the
    // page when that returns. Until then it stays a hidden child of the view,
    // so it still goes before the view's profile.
    void dropArea()
    {
        refreshTimer->stop();
        if (!area)
            return;
        PageArea *old = area;
        area = nullptr;
        findBar->setPage(nullptr);
        QObject::disconnect(old->page(), nullptr, q, nullptr);
        QObject::disconnect(old->view(), nullptr, q, nullptr);
        old->hide();
        old->deleteLater();
    }

    void zoomIn()
    {
        for (double step : kZoomSteps) {
            if (step > zoom + kZoomEpsilon) {
                setZoom(step);
                return;
            }
        }
    }

    void zoomOut()
    {
        for (auto it = std::rbegin(kZoomSteps); it != std::rend(kZoomSteps); ++it) {
            if (*it < zoom - kZoomEpsilon) {
                setZoom(*it);
                return;
            }
        }
    }
};

WebView::WebView(ItemContext &context, QWidget *parent)
    : ItemView(parent), d(std::make_unique<Private>(context))
{
    d->q = this;
    d->zoom = zoomOf(context.config());
    d->mobile = showsMobileVersion(context.config());
    d->newerChrome = mirantepages::reportsNewerChrome(context.config());
    d->refreshSeconds = autoRefreshSeconds(context.config());
    d->confirmSave = [this](const QUrl &address) {
        QMessageBox box(QMessageBox::Question, tr("Save This Page"),
                        tr("Make this page the saved address?"), QMessageBox::Save | QMessageBox::Cancel, window());
        box.setInformativeText(address.toDisplayString());
        box.setDefaultButton(QMessageBox::Save);
        return box.exec() == QMessageBox::Save;
    };
    d->refreshTimer = new QTimer(this);
    d->refreshTimer->setSingleShot(true);
    connect(d->refreshTimer, &QTimer::timeout, this, [this] { d->refreshDue(); });
    d->build();
    d->updateToolbar();
}

WebView::~WebView()
{
    delete d->toolbar.data();
    // The page's signals use d, so it goes before d does.
    d->dropArea();
}

QWidget *WebView::toolbar() const { return d->toolbar; }

// A new saved address changes only the buttons; a new zoom applies; a new
// version or reported Chrome version reloads the page; a new automatic
// reload waits its full time from now.
void WebView::configChanged()
{
    const QJsonObject config = d->context.config();
    const double zoom = zoomOf(config);
    if (!sameZoom(zoom, d->zoom))
        d->applyZoom(zoom);
    const bool mobile = showsMobileVersion(config);
    const bool newerChrome = mirantepages::reportsNewerChrome(config);
    if (mobile != d->mobile || newerChrome != d->newerChrome)
        d->setIdentity(mobile, newerChrome);
    const int refresh = autoRefreshSeconds(config);
    if (refresh != d->refreshSeconds) {
        d->refreshSeconds = refresh;
        d->restartRefresh();
    }
    d->updateToolbar();
}

bool WebView::isHeavy() const { return true; }

bool WebView::isLoaded() const { return d->area != nullptr; }

void WebView::load()
{
    if (d->area) {
        // A load still running ends with its own loadFinished().
        if (d->loadPending)
            return;
        // Already loaded: there is nothing to wait for.
        QMetaObject::invokeMethod(this, [this] { emit loadFinished(); }, Qt::QueuedConnection);
        return;
    }
    const QUrl url = d->lastUrl.isEmpty() ? d->savedUrl() : d->lastUrl;
    d->lastUrl.clear();
    const bool made = d->ensureArea();
    if (url.isEmpty()) {
        // A page without an address loads nothing, and is done at once.
        QMetaObject::invokeMethod(this, [this] { emit loadFinished(); }, Qt::QueuedConnection);
    } else {
        d->loadPending = true;
        d->area->page()->load(url);
    }
    d->updateToolbar();
    // Last: the view may be unloaded from here on.
    d->announceLoaded(made);
}

void WebView::unload()
{
    if (!d->area)
        return;
    d->lastUrl = d->currentUrl();
    d->lastTitle = d->area->page()->title();
    d->stack->setCurrentWidget(d->blank);
    d->dropArea();
    d->loading = false;
    d->updateToolbar();
    if (d->loadPending) {
        d->loadPending = false;
        emit loadFinished();
    }
    emit loadedChanged(false);
}

QUrl WebView::currentUrl() const { return d->currentUrl(); }

QString WebView::pageTitle() const { return d->area ? d->area->page()->title() : d->lastTitle; }

bool WebView::isAwayFromSaved() const { return d->isAway(); }

// An unloaded page forgets the address it was unloaded at, so it loads the
// saved one when shown, without loading now.
void WebView::backToSaved()
{
    if (!d->isAway())
        return;
    if (!d->area) {
        d->lastUrl.clear();
        d->updateToolbar();
        return;
    }
    d->loadSaved();
}

void WebView::reload()
{
    if (d->area && !d->loading)
        d->area->reload();
}

bool WebView::openRequest(QWebEngineNewWindowRequest &request)
{
    const bool made = d->ensureArea();
    request.openIn(d->area->page());
    d->updateToolbar();
    // Last: the view may be unloaded from here on.
    d->announceLoaded(made);
    return true;
}

void WebView::focusAddress()
{
    d->address->setFocus(Qt::OtherFocusReason);
    d->address->selectAll();
}

// The page, not the address field or the find bar. An unloaded page has
// nothing to focus but the view.
void WebView::focusBody()
{
    if (d->area)
        d->area->view()->setFocus(Qt::ShortcutFocusReason);
    else
        setFocus(Qt::ShortcutFocusReason);
}

PageArea *WebView::pageArea() const { return d->area; }

QLineEdit *WebView::addressField() const { return d->address; }

QAbstractButton *WebView::savePageButton() const { return d->savePage; }

void WebView::setSaveConfirm(std::function<bool(const QUrl &)> confirm) { d->confirmSave = std::move(confirm); }

QAbstractButton *WebView::backToSavedButton() const { return d->backToSaved; }

double WebView::zoom() const { return d->zoom; }

bool WebView::isMobile() const { return d->mobile; }

bool WebView::reportsNewerChrome() const { return d->newerChrome; }

bool WebView::isAutoRefreshPending() const { return d->refreshTimer->isActive(); }

bool sameAddress(const QUrl &a, const QUrl &b) { return comparable(a) == comparable(b); }

QAction *adaptPageMenu(QMenu *menu, QAction *newWindow, const QUrl &link, const std::function<void()> &addLink)
{
    if (!menu || !newWindow)
        return nullptr;
    newWindow->setText(WebView::tr("Open Link in Browser"));
    const QList<QAction *> actions = menu->actions();
    const qsizetype index = actions.indexOf(newWindow);
    if (index < 0 || !addLink || !isPageAddress(link))
        return nullptr;
    auto *add = new QAction(WebView::tr("Add Link to Tab Group"), menu);
    QObject::connect(add, &QAction::triggered, menu, [addLink] { addLink(); });
    menu->insertAction(index + 1 < actions.size() ? actions[index + 1] : nullptr, add);
    return add;
}

QUrl typedAddress(const QString &text)
{
    const QString typed = text.trimmed();
    static const QRegularExpression space(QStringLiteral("\\s"));
    if (typed.isEmpty() || typed.contains(space))
        return {};

    // A scheme followed by "//", such as "https://", or one that is not a
    // port, such as "mailto:".
    static const QRegularExpression withScheme(QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*:(?!\\d+(/|$))"));
    if (withScheme.match(typed).hasMatch()) {
        const QUrl url(typed, QUrl::StrictMode);
        return url.isValid() && isPageAddress(url) ? url : QUrl();
    }

    // "example.com/a", "localhost:8080" or "intranet:8080/a": a host with a
    // dot, localhost, an IPv6 address or a port. A single word is no
    // address.
    const QUrl url(QStringLiteral("https://") + typed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty())
        return {};
    const QString host = url.host();
    if (!host.contains(QLatin1Char('.')) && host != QLatin1String("localhost") && !host.contains(QLatin1Char(':'))
        && url.port() == -1)
        return {};
    return url;
}

} // namespace mirantepages
