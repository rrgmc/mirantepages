#include "kinds/plugin/PluginView.h"

#include "kinds/ItemContext.h"
#include "kinds/plugin/PluginBridge.h"
#include "kinds/plugin/PluginPlaceholder.h"
#include "plugins/PluginLibrary.h"
#include "web/PluginPage.h"
#include "web/PluginProfiles.h"

#include <QAction>
#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QStackedLayout>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEngineView>

namespace mirantepages {

namespace {

const QString kPlugin = QStringLiteral("plugin");

// How much of the highlight colour is mixed into the window colour of the
// version bar, as UpdateBar does.
constexpr qreal kTintStrength = 0.15;

QColor mix(const QColor &a, const QColor &b, qreal amount)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * amount),
                            float(a.greenF() + (b.greenF() - a.greenF()) * amount),
                            float(a.blueF() + (b.blueF() - a.blueF()) * amount));
}

} // namespace

struct PluginView::Private {
    PluginView *q;
    ItemContext &context;
    PluginServices services;

    QFrame *versionBar = nullptr;
    QLabel *versionText = nullptr;
    QPushButton *versionGet = nullptr;
    QStackedLayout *stack = nullptr;
    QWidget *blank = nullptr;   // the page's place while unloaded
    PluginPlaceholder *placeholder = nullptr;

    // While a page is loaded; all null otherwise. The page is the web
    // view's child, the channel the page's, the bridge the channel's.
    QWebEngineView *webView = nullptr;
    // Inside load(), which emits loadedChanged(true) itself, last.
    bool inLoadCall = false;
    PluginPage *page = nullptr;
    QWebChannel *channel = nullptr;
    PluginBridge *bridge = nullptr;
    PluginSnapshotPtr running;   // the snapshot the page loaded
    QPointer<QWebEngineView> devTools;   // Inspect's window, top level, owned here

    // load() was called and unload() not since: the page, or the
    // placeholder that stands for it, shows.
    bool loaded = false;
    bool loadPending = false;   // load() still owes its loadFinished()
    bool versionBarClosed = false;   // until the next load
    // load() asks the library, which may emit changed() on the way.
    bool inLoad = false;

    Private(PluginView *view, ItemContext &itemContext, PluginServices pluginServices)
        : q(view), context(itemContext), services(std::move(pluginServices))
    {
    }

    QString pluginId() const { return context.config().value(kPlugin).toString(); }

    PluginLibrary *library() const { return services.library; }

    // Whether a page can be asked for: plugins on and read, and profiles
    // to show it in.
    bool canLoad() const
    {
        PluginLibrary *lib = library();
        return lib && lib->isEnabled() && !lib->isReading() && services.profiles;
    }

    // The snapshot that runs for the plugin now, without reading; null when
    // it does not run, or while plugins are off or still being read.
    PluginSnapshotPtr runningNow() const
    {
        if (!canLoad())
            return nullptr;
        const std::optional<PluginEntry> entry = library()->find(pluginId());
        return entry && entry->state == PluginState::Runs ? entry->snapshot : nullptr;
    }

    void build()
    {
        buildVersionBar();
        blank = new QWidget(q);
        blank->setObjectName(QStringLiteral("unloadedPage"));
        placeholder = new PluginPlaceholder(q);
        stack = new QStackedLayout;
        stack->addWidget(blank);
        stack->addWidget(placeholder);

        auto *layout = new QVBoxLayout(q);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(versionBar);
        layout->addLayout(stack, 1);
    }

    void buildVersionBar()
    {
        versionBar = new QFrame(q);
        versionBar->setObjectName(QStringLiteral("pluginVersionBar"));
        versionBar->setFrameShape(QFrame::NoFrame);
        versionBar->setBackgroundRole(QPalette::Window);
        versionBar->setAutoFillBackground(true);
        QPalette palette = versionBar->palette();
        const QPalette base = QApplication::palette();
        palette.setColor(QPalette::Window,
                         mix(base.color(QPalette::Window), base.color(QPalette::Highlight), kTintStrength));
        versionBar->setPalette(palette);

        versionText = new QLabel(versionBar);
        versionText->setObjectName(QStringLiteral("pluginVersionText"));
        versionText->setWordWrap(true);
        versionText->setTextFormat(Qt::PlainText);

        versionGet = new QPushButton(tr("Get New Version"), versionBar);
        versionGet->setObjectName(QStringLiteral("pluginVersionGet"));
        versionGet->setAutoDefault(false);
        QObject::connect(versionGet, &QPushButton::clicked, q, [this] {
            if (running && running->manifest.updateUrl.isValid())
                context.openInBrowser({running->manifest.updateUrl});
        });

        auto *close = new QToolButton(versionBar);
        close->setObjectName(QStringLiteral("pluginVersionClose"));
        close->setText(QStringLiteral("✕"));
        close->setToolTip(tr("Hide this message"));
        close->setAutoRaise(true);
        QObject::connect(close, &QToolButton::clicked, q, [this] {
            versionBarClosed = true;
            versionBar->hide();
        });

        auto *layout = new QHBoxLayout(versionBar);
        layout->setContentsMargins(8, 4, 4, 4);
        layout->addWidget(versionText, 1);
        layout->addWidget(versionGet);
        layout->addWidget(close);
        versionBar->hide();
    }

    static QString tr(const char *text) { return PluginView::tr(text); }

    // The bar shows while a page is loaded and the workspace's list has a
    // newer version than the one it runs.
    void updateVersionBar()
    {
        std::optional<PluginVersion> newer;
        if (page && running && library())
            newer = library()->newerInWorkspace(running->manifest.id);
        if (!newer || versionBarClosed) {
            versionBar->hide();
            return;
        }
        versionText->setText(tr("This workspace uses version %1. This computer has %2.")
                                 .arg(newer->toString(), running->manifest.version.toString()));
        versionGet->setVisible(running->manifest.updateUrl.isValid() && !running->manifest.updateUrl.isEmpty());
        versionBar->show();
    }

    // Fills the placeholder for why the plugin does not run, in the order
    // of docs/plans/m7-plugins.md#d-kinds.
    void fillPlaceholder()
    {
        const QString id = pluginId();
        PluginLibrary *lib = library();
        const auto showPlugins = [this] {
            if (services.showPlugins)
                services.showPlugins();
        };

        if (lib && !lib->isEnabled()) {
            placeholder->setName(id);
            placeholder->setReason(tr("Plugins are turned off in Settings."));
            placeholder->setAction(tr("Settings…"), [this] {
                if (services.showSettings)
                    services.showSettings();
            });
            return;
        }
        if (lib && lib->isReading()) {
            placeholder->setName(id);
            placeholder->setReason(tr("Loading plugins…"));
            placeholder->setAction({}, {});
            return;
        }

        const std::optional<PluginEntry> entry = lib ? lib->find(id) : std::nullopt;
        if (!entry) {
            // The workspace's list may name a plugin this computer lacks.
            std::optional<WorkspacePlugin> listed;
            if (lib) {
                for (const PluginLibrary::WorkspaceUse &use : lib->workspaceUses()) {
                    if (use.entry.id == id) {
                        listed = use.entry;
                        break;
                    }
                }
            }
            if (!listed) {
                placeholder->setName(id);
                placeholder->setReason(tr("%1 is not installed on this computer.").arg(id));
                placeholder->setAction(tr("Plugins…"), showPlugins);
                return;
            }
            const QString name = listed->name.isEmpty() ? id : listed->name;
            placeholder->setName(name);
            placeholder->setReason(tr("%1 is not installed on this computer.").arg(name));
            // From synced data, so the address is opened only after asking.
            const QUrl updateUrl(listed->updateUrl);
            // Offered only for an address openUntrustedUrl() opens.
            if (updateUrl.scheme() == QLatin1String("https") && !updateUrl.host().isEmpty()) {
                placeholder->setAction(tr("Get New Version"), [this, updateUrl] {
                    if (services.openUntrustedUrl)
                        services.openUntrustedUrl(updateUrl);
                });
            } else {
                placeholder->setAction(tr("Plugins…"), showPlugins);
            }
            return;
        }

        const bool named = entry->snapshot && entry->snapshot->error.isEmpty()
                           && !entry->snapshot->manifest.name.isEmpty();
        placeholder->setName(named ? entry->snapshot->manifest.name : id);
        QString reason = pluginStateReason(*entry);
        // A plugin that runs, with nothing to show it in: only tests leave
        // the profiles out.
        if (reason.isEmpty())
            reason = tr("%1 cannot be shown here.").arg(placeholder->name());
        placeholder->setReason(reason);
        placeholder->setAction(tr("Plugins…"), showPlugins);
    }

    void showPlaceholder()
    {
        fillPlaceholder();
        stack->setCurrentWidget(placeholder);
        updateVersionBar();
    }

    // Makes the page of snapshot and starts loading it.
    void makePage(const PluginSnapshotPtr &snapshot)
    {
        const QString id = snapshot->manifest.id;
        running = snapshot;
        versionBarClosed = false;

        webView = new QWebEngineView(q);
        webView->setObjectName(QStringLiteral("pluginWebView"));
        const bool debugging = snapshot->source == PluginSnapshot::Source::Debugging;
        // The page is the view's child, so it goes before its profile does.
        page = new PluginPage(services.profiles->profile(id), id, debugging, webView);
        channel = new QWebChannel(page);
        bridge = new PluginBridge(context, snapshot, services, channel);
        bridge->setShown([view = q] { return view->isVisible() && !view->window()->isMinimized(); });
        channel->registerObject(QStringLiteral("mirante"), bridge);
        page->setWebChannel(channel);
        webView->setPage(page);
        QObject::connect(page, &QWebEnginePage::loadFinished, q, [this] {
            if (loadPending) {
                loadPending = false;
                emit q->loadFinished();
            }
        });
        stack->addWidget(webView);
        stack->setCurrentWidget(webView);
        loadPending = true;
        page->load(page->entryUrl());
        updateVersionBar();
        pageHeldChanged();
    }

    // Whether the view holds a page changed while it stays loaded: the tab
    // group view puts it in the pool of hidden pages, or takes it out, since
    // a placeholder takes no memory worth unloading.
    void pageHeldChanged()
    {
        if (loaded && !inLoadCall)
            emit q->loadedChanged(true);
    }

    // Drops the page, its channel and its bridge, later, since a call of
    // the bridge may have led here. Inspect's window goes with them.
    void dropPage()
    {
        delete devTools;
        if (!webView)
            return;
        QWebEngineView *old = webView;
        QObject::disconnect(page, nullptr, q, nullptr);
        bridge->close();
        webView = nullptr;
        page = nullptr;
        channel = nullptr;
        bridge = nullptr;
        running = nullptr;
        stack->removeWidget(old);
        old->hide();
        old->deleteLater();
        pageHeldChanged();
    }

    // load() owes its loadFinished() at once: there is no page to wait for.
    void finishSoon()
    {
        loadPending = false;
        QMetaObject::invokeMethod(q, [view = q] { emit view->loadFinished(); }, Qt::QueuedConnection);
    }

    // The snapshot to load, read again for a debugging folder. Never the
    // entry's snapshot directly: the scheme serves what snapshotForLoad()
    // gave out last, so after an install only it gives the new files.
    PluginSnapshotPtr snapshotForLoad()
    {
        if (!canLoad())
            return nullptr;
        // It may emit changed(), which this view then ignores.
        inLoad = true;
        PluginSnapshotPtr snapshot = library()->snapshotForLoad(pluginId());
        inLoad = false;
        return snapshot;
    }

    // The library changed: follow the plugin's new state.
    void libraryChanged()
    {
        if (inLoad)
            return;
        const PluginSnapshotPtr now = runningNow();
        if (page && now == running) {
            updateVersionBar();
            return;
        }
        if (!loaded)
            return;
        if (!page && !now) {
            // The reason may have changed, such as reading that ended.
            showPlaceholder();
            return;
        }
        // It stopped running, runs another snapshot, or runs now where the
        // placeholder showed.
        const bool pending = loadPending;
        if (now && !q->isVisible()) {
            // Showing the tab loads it.
            becomeUnloaded(pending);
            return;
        }
        dropPage();
        if (const PluginSnapshotPtr snapshot = now ? snapshotForLoad() : nullptr) {
            makePage(snapshot);
            // Only a load() still waiting is owed a loadFinished().
            loadPending = pending;
            return;
        }
        showPlaceholder();
        if (pending)
            finishSoon();
    }

    void becomeUnloaded(bool pending)
    {
        // Not loaded first, so dropping the page tells nothing of its own.
        loaded = false;
        dropPage();
        stack->setCurrentWidget(blank);
        versionBar->hide();
        if (pending) {
            loadPending = false;
            emit q->loadFinished();
        }
        emit q->loadedChanged(false);
    }

    void openInspect()
    {
        if (!page || !services.profiles)
            return;
        if (!devTools) {
            devTools = new QWebEngineView;
            devTools->setAttribute(Qt::WA_DeleteOnClose);
            devTools->setObjectName(QStringLiteral("pluginDevTools"));
            // Never the plugin's profile, whose interceptor would block
            // devtools://.
            auto *devPage = new QWebEnginePage(services.profiles->devToolsProfile(), devTools);
            devTools->setPage(devPage);
            page->setDevToolsPage(devPage);
            const QString name = running ? running->manifest.name : pluginId();
            devTools->setWindowTitle(tr("Inspect %1").arg(name));
            devTools->resize(900, 640);
        }
        devTools->show();
        devTools->raise();
        devTools->activateWindow();
    }
};

PluginView::PluginView(ItemContext &context, const PluginServices &services, QWidget *parent)
    : ItemView(parent), d(new Private(this, context, services))
{
    d->build();
    if (d->library())
        connect(d->library(), &PluginLibrary::changed, this, [this] { d->libraryChanged(); });
}

PluginView::~PluginView()
{
    // Inspect's window has no parent. The page goes before d does, so none
    // of its signals reaches a connection that uses d.
    delete d->devTools;
    if (d->page) {
        QObject::disconnect(d->page, nullptr, this, nullptr);
        d->bridge->close();
    }
    delete d->webView;
}

bool PluginView::isLoaded() const { return d->loaded; }

bool PluginView::holdsPage() const { return d->loaded && d->webView; }

void PluginView::load()
{
    if (d->loaded) {
        // A load still running ends with its own loadFinished().
        if (!d->loadPending)
            d->finishSoon();
        return;
    }
    d->loaded = true;
    // Reads a debugging folder again.
    const PluginSnapshotPtr snapshot = d->snapshotForLoad();
    if (snapshot) {
        d->inLoadCall = true;
        d->makePage(snapshot);
        d->inLoadCall = false;
    } else {
        // The placeholder counts as loaded, so staged loading moves on.
        d->showPlaceholder();
        d->finishSoon();
    }
    // Last: the view may be unloaded from here on.
    emit loadedChanged(true);
}

void PluginView::unload()
{
    if (!d->loaded)
        return;
    d->becomeUnloaded(d->loadPending);
}

void PluginView::reload()
{
    if (!d->loaded)
        return;
    // A debugging folder is read again, and a changed one gives a new page,
    // with a bridge that knows its version. A placeholder tries again, as
    // after fixing a debugging folder.
    const bool debugging = d->running && d->running->source == PluginSnapshot::Source::Debugging;
    if (d->page && !debugging) {
        d->page->triggerAction(QWebEnginePage::Reload);
        return;
    }
    const PluginSnapshotPtr snapshot = d->snapshotForLoad();
    if (d->page && snapshot == d->running) {
        d->page->triggerAction(QWebEnginePage::Reload);
        return;
    }
    const bool pending = d->loadPending;
    d->dropPage();
    if (snapshot) {
        d->makePage(snapshot);
        // Only a load() still waiting is owed a loadFinished().
        d->loadPending = pending;
        return;
    }
    d->showPlaceholder();
    if (pending)
        d->finishSoon();
}

void PluginView::configChanged()
{
    if (d->bridge)
        d->bridge->configChanged();
}

void PluginView::tabListChanged()
{
    if (d->bridge)
        d->bridge->tabListChanged();
}

void PluginView::fillTabMenu(QMenu *menu)
{
    if (!d->page || !d->running || d->running->source != PluginSnapshot::Source::Debugging)
        return;
    QAction *inspect = menu->addAction(tr("Inspect"));
    inspect->setObjectName(QStringLiteral("pluginInspectAction"));
    connect(inspect, &QAction::triggered, this, [this] { d->openInspect(); });
}

} // namespace mirantepages
