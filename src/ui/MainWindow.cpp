// Adapted from mirante-core src/ui/MainWindow.cpp.
#include "ui/MainWindow.h"

#include "Version.h"
#include "bridge/ExtensionServer.h"
#include "bridge/Protocol.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/GroupFilter.h"
#include "core/Model.h"
#include "core/SamePage.h"
#include "core/Store.h"
#include "kinds/ItemView.h"
#include "kinds/KindRegistry.h"
#include "platform/ActiveSpace.h"
#include "platform/CurrentDesktop.h"
#include "platform/Foreground.h"
#include "platform/GlobalHotkey.h"
#include "platform/LoginItem.h"
#include "platform/Shortcuts.h"
#include "platform/TitleBarColour.h"
#include "platform/Tray.h"
#include "web/PageFreezer.h"
#include "web/PageUnloader.h"
#include "web/PluginAccounts.h"
#include "web/PluginSecrets.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"
#include "bridge/BrowserOpener.h"
#include "plugins/PluginLibrary.h"
#include "ui/AccountDialog.h"
#include "ui/ColourDot.h"
#include "ui/Breadcrumb.h"
#include "ui/ConflictBar.h"
#include "ui/WindowPlaceLog.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/ImageIcons.h"
#include "ui/ItemIcons.h"
#include "ui/ItemShortcuts.h"
#include "ui/FavoritesView.h"
#include "ui/InboxView.h"
#include "ui/LineIcons.h"
#include "ui/MainToolBar.h"
#include "ui/NewItemMenu.h"
#include "ui/PluginNoticeBar.h"
#include "ui/PluginsDialog.h"
#include "ui/DownloadsWindow.h"
#include "ui/DuplicatesDialog.h"
#include "ui/ProfilesDialog.h"
#include "ui/Recent.h"
#include "ui/RecentView.h"
#include "ui/FrameColour.h"
#include "ui/SettingsDialog.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/Switcher.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/TabHistory.h"
#include "ui/Tints.h"
#include "ui/TrashView.h"
#include "ui/UndoBar.h"
#include "ui/UpdateBar.h"
#include "ui/UpdateChecks.h"
#include "ui/WindowPlacement.h"

#include <QAbstractItemView>
#include <QAction>
#include <QShortcut>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDataStream>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QMoveEvent>
#include <QStyleHints>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPointer>
#include <QScreen>
#include <QSessionManager>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

// The first widget's size in a QSplitter::saveState(), or 0. The state starts
// with a marker and a version, then the sizes, as Qt has written it since Qt 4.
int splitterFirstSize(const QByteArray &state)
{
    QDataStream stream(state);
    stream.setVersion(QDataStream::Qt_5_0);
    qint32 marker = 0;
    qint32 version = 0;
    QList<int> sizes;
    stream >> marker >> version >> sizes;
    return stream.status() == QDataStream::Ok && marker == 0xff ? sizes.value(0) : 0;
}

// How long after the window shows its unloaded pages start to load, in
// milliseconds: enough for macOS to draw the window first.
constexpr int resumeDelay = 50;

// The sample workspace, compiled into the app.
const QString sampleWorkspace = QStringLiteral(":/sample");

bool isSample(const QString &folder) { return folder.startsWith(QLatin1Char(':')); }

// Sees the application's Quit event before Qt closes the windows for it.
// When onQuit returns false, the quit stops.
class QuitWatcher : public QObject {
public:
    QuitWatcher(std::function<bool()> onQuit, QObject *parent) : QObject(parent), onQuit(std::move(onQuit)) {}

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Quit && watched == QCoreApplication::instance() && !onQuit()) {
            event->ignore();
            return true;
        }
        return false;
    }

private:
    std::function<bool()> onQuit;
};

} // namespace

struct MainWindow::Private {
    Private(MainWindow *q, Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds)
        : q(q), model(model), store(store), settings(settings), kinds(kinds)
    {
    }

    MainWindow *q;
    Model &model;
    Store &store;
    DeviceSettings &settings;
    const KindRegistry &kinds;

    QString workspace;   // the open folder; empty when none is open
    // Why the last folder was refused, shown above the store's problems until
    // another workspace opens.
    QString refusal;
    std::function<bool(const QString &)> confirm;
    // For File > New Workspace…: the folder, from a title and a start
    // folder, and the name, from a title and a suggested name.
    std::function<QString(const QString &, const QString &)> chooseFolder;
    std::function<QString(const QString &, const QString &)> askName;
    // For File > Show Workspace Folder.
    std::function<void(const QString &)> openFolder;

    EntityActions *actions = nullptr;
    // The toolbar's group filter, made before the views that follow it.
    GroupFilter *groupFilter = nullptr;
    WebServices web;
    ItemIcons *itemIcons = nullptr;
    // The items opened on this computer, for Recent.
    RecentlyOpened *recentlyOpened = nullptr;
    OpenTabsState lastShown;   // what was shown at the last tabsChanged, so only a change records
    // What the page area showed, for Back and Forward, and whether a move
    // through it is showing an entry, which it must not add again.
    TabHistory *tabHistory = nullptr;
    bool movingInHistory = false;
    // The two views and tabs shown last, for Switch to Last Tab: what shows
    // now and what showed before it.
    OpenTabsState shownNow;
    OpenTabsState shownBefore;
    QAction *lastTabAction = nullptr;
    QAction *backAction = nullptr;
    QAction *forwardAction = nullptr;
    // The browser extension's server and the host's registration, for
    // Settings…; either may be null.
    ExtensionServer *extensionServer = nullptr;
    platform::HostRegistration *hostRegistration = nullptr;
    std::unique_ptr<PageServices> services;   // made with the actions
    QSplitter *splitter = nullptr;
    Sidebar *sidebar = nullptr;
    QFrame *warningBar = nullptr;
    QLabel *warningLabel = nullptr;
    UndoBar *undoBar = nullptr;
    UpdateBar *updateBar = nullptr;
    // The plugins of this computer, from main(); null in most tests.
    PluginLibrary *plugins = nullptr;
    PluginSecrets *pluginSecrets = nullptr;
    PluginAccounts *pluginAccounts = nullptr;
    QPointer<AccountDialog> accountDialog;
    PluginNoticeBar *pluginNoticeBar = nullptr;
    QPointer<PluginsDialog> pluginsDialog;
    // The Downloads window, made at its first use.
    QPointer<DownloadsWindow> downloadsWindow;
    QPointer<DuplicatesDialog> duplicatesDialog;
    // The notice of the workspace's plugins waits for the library to finish
    // reading, once per opening of a workspace.
    bool pluginNoticePending = false;
    // Whether plugins were on at the library's last change: turning them on
    // with a workspace open shows its notice then.
    bool pluginsWereOn = false;
    // The update checks, which main() makes and tests may; null without them.
    UpdateChecks *updates = nullptr;
    QAction *checkForUpdatesAction = nullptr;
    TabArea *area = nullptr;
    // While tabs close and open for a workspace change, nothing is saved.
    bool holdSaving = false;
    // The app is quitting: everything was saved before any window closed,
    // and the windows close in no fixed order without saving again.
    bool quitting = false;
    QAction *showClosedAction = nullptr;
    QAction *showSidebarAction = nullptr;
    MainToolBar *toolBar = nullptr;
    // The splitter's state from before the sidebar was hidden, so the
    // sidebar's width is kept while it is hidden.
    QByteArray shownSplitterState;
    int shownSidebarWidth = 0;
    QAction *newGroupAction = nullptr;
    QAction *findDuplicatesAction = nullptr;
    QAction *manageProfilesAction = nullptr;
    // File > Plugins…: shown only with a plugin library, enabled only while
    // plugins are on.
    QAction *pluginsAction = nullptr;
    QAction *showFolderAction = nullptr;
    QAction *goToAction = nullptr;
    // The Ctrl+K switcher, made at its first use.
    QPointer<Switcher> switcher;

    // Freezes the pages while the window is minimised or the app is hidden.
    // See decision 0029.
    PageFreezer *freezer = nullptr;
    bool appHidden = false;

    // The tray and the global hotkey, which main() starts and tests do not.
    // See docs/ui.md#tray-and-global-hotkey.
    platform::GlobalHotkey *hotkey = nullptr;
    ItemShortcutKeys *itemKeys = nullptr;
    platform::Tray *tray = nullptr;
    // Why the hotkey could not be registered, for Settings…; empty if it was.
    QString hotkeyError;
    // A tray exists, so the app does not quit with its last window.
    bool trayPresent = false;
    // The app is hidden to the tray: its pages are frozen.
    bool inTray = false;
    // Started at sign-in, hidden until called.
    bool startedHidden = false;
    // Runs from the window showing again to its unloaded pages loading.
    QTimer resumeTimer;
    bool offersStartAtSignIn = false;
    // The web data folder given with --web-data; empty for the usual one.
    QString ownWebDataFolder;
    int trayAttempts = 0;
    // Where a window was when it was hidden to the tray.
    struct WindowPlace
    {
        QRect normalGeometry;
        Qt::WindowStates state;
    };
    struct HiddenWindow
    {
        QPointer<QWidget> window;
        WindowPlace place;
    };
    // The main window's place when it was hidden to the tray.
    std::optional<WindowPlace> trayPlace;
    // The monitor setup, as windowplacement::setupKey() names it, that the
    // window was last placed on or saved for. See decision 0101.
    QString placementSetup;
    // The log of the window's places, if main() asked for one; and when the
    // window was last brought to the front, as moves soon after go in it.
    WindowPlaceLog *placeLog = nullptr;
    QElapsedTimer broughtToFront;

    void logPlace(const QString &event)
    {
        if (placeLog)
            placeLog->record(event);
    }
    // The other windows hidden with the main window, shown again with it.
    QList<HiddenWindow> hiddenWithWindow;
    // The main window closed for good: the quit that follows saves nothing.
    bool closed = false;

    QWidget *buildWarningBar()
    {
        warningBar = new QFrame;
        warningBar->setObjectName(QStringLiteral("warningBar"));
        warningBar->setFrameShape(QFrame::NoFrame);
        warningBar->setAutoFillBackground(true);
        // Dark text on amber, so a warning is noticed.
        QPalette palette = warningBar->palette();
        palette.setColor(QPalette::Window, tints::problemFill());
        palette.setColor(QPalette::WindowText, tints::problemText());
        palette.setColor(QPalette::ButtonText, tints::problemText());
        warningBar->setPalette(palette);

        warningLabel = new QLabel(warningBar);
        warningLabel->setWordWrap(true);
        warningLabel->setTextFormat(Qt::PlainText);
        warningLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

        auto *close = new QToolButton(warningBar);
        close->setText(QStringLiteral("✕"));
        close->setToolTip(MainWindow::tr("Hide this warning"));
        close->setAutoRaise(true);
        QObject::connect(close, &QToolButton::clicked, warningBar, &QWidget::hide);

        auto *layout = new QHBoxLayout(warningBar);
        layout->setContentsMargins(8, 4, 4, 4);
        layout->addWidget(warningLabel, 1);
        layout->addWidget(close, 0, Qt::AlignTop);
        warningBar->hide();
        return warningBar;
    }

    // The bars, then the tab area, which is made with the services.
    QWidget *buildContent()
    {
        auto *content = new QWidget;
        auto *layout = new QVBoxLayout(content);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(buildWarningBar());
        auto *conflictBar = new ConflictBar(store, model, content);
        conflictBar->setObjectName(QStringLiteral("conflictBar"));
        layout->addWidget(conflictBar);
        undoBar = new UndoBar(content);
        undoBar->setObjectName(QStringLiteral("undoBar"));
        layout->addWidget(undoBar);
        updateBar = new UpdateBar(content);
        layout->addWidget(updateBar);
        pluginNoticeBar = new PluginNoticeBar(content);
        pluginNoticeBar->setObjectName(QStringLiteral("pluginNoticeBar"));
        layout->addWidget(pluginNoticeBar);
        QObject::connect(pluginNoticeBar, &PluginNoticeBar::pluginsRequested, q, [this] { q->showPlugins(); });
        return content;
    }

    void addArea(QWidget *content)
    {
        area = new TabArea(*services, content);
        area->setObjectName(QStringLiteral("tabArea"));
        static_cast<QVBoxLayout *>(content->layout())->addWidget(area, 1);
        QObject::connect(area, &TabArea::tabsChanged, q, [this] {
            saveOpenTabs();
            const OpenTabsState shown = openTabsState();
            sidebar->setOpen(shown.current, shown.currentItem);
            recordOpened(shown);
            if (!holdSaving && !movingInHistory)
                tabHistory->visit(shown);
            if (!holdSaving)
                rememberShown(shown);
        });
        // The breadcrumb's group, project or task, or Show in Sidebar.
        QObject::connect(area, &TabArea::revealRequested, q, [this](const QString &id) {
            if (!sidebar->isVisibleTo(q))
                showSidebar(true);
            sidebar->reveal(id);
        });
    }

    // The toolbar across the top. Its Sidebar button follows showSidebar().
    // See docs/ui.md#toolbar.
    void buildToolBar()
    {
        toolBar = new MainToolBar(model, *groupFilter, q);
        q->addToolBar(Qt::TopToolBarArea, toolBar);
        toolBar->setSidebarShown(sidebar->isVisibleTo(q));
        QObject::connect(toolBar, &MainToolBar::sidebarToggled, q, [this](bool on) { showSidebar(on); });
        QObject::connect(toolBar, &MainToolBar::goToRequested, q, [this] { showSwitcher(); });
        QObject::connect(toolBar, &MainToolBar::backRequested, q, &MainWindow::goBack);
        QObject::connect(toolBar, &MainToolBar::forwardRequested, q, &MainWindow::goForward);
        QObject::connect(toolBar, &MainToolBar::inboxRequested, q, &MainWindow::openInbox);
        QObject::connect(toolBar, &MainToolBar::settingsRequested, q, [this] { showSettings(); });
        QObject::connect(toolBar, &MainToolBar::downloadsRequested, q, &MainWindow::showDownloads);
        QObject::connect(toolBar, &MainToolBar::groupFilterChosen, q, &MainWindow::chooseGroupFilter);
        toolBar->setNewMenuFiller([this](QMenu *menu) { fillNewMenu(menu); });
    }

    // The toolbar's New menu: pages in the shown tab group, then the
    // entities of the sidebar's + menu, placed by the shown tab group, else
    // by the sidebar's current row.
    void fillNewMenu(QMenu *menu)
    {
        const QPointer<TabGroupView> view = area->currentTabGroupView();
        // A focus tab group makes web pages and notes only.
        const QStringList only = view && view->isFocus()
            ? QStringList{QStringLiteral("web"), QStringLiteral("markdown")}
            : QStringList();
        NewItemMenu::fill(
            menu, kinds,
            [view](const NewItemChoice &choice) {
                if (view)
                    view->addChoice(choice);
            },
            only, view != nullptr);
        menu->addSeparator();
        if (view)
            actions->fillAddMenu(menu, SidebarModel::Kind::TabGroup, view->tabGroupId());
        else
            actions->fillAddMenu(menu, sidebar->currentKind(), sidebar->currentId());
    }

    static WindowPlace placeOf(const QWidget *window)
    {
        return {window->normalGeometry(), window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen)};
    }

    // Puts a window hidden to the tray back where it was hidden. A monitor
    // that is switched off, or taken by a KVM switch, leaves the system: it
    // moves every window to another monitor, and moves back only the shown
    // ones when the monitor returns. Without its monitor, the window stays
    // where the system put it. Not restoreGeometry(), which finds the monitor
    // by its place in the list of screens, and that changes when a monitor
    // leaves and returns.
    static void returnToPlace(QWidget *window, const WindowPlace &place)
    {
        if (!place.normalGeometry.isValid() || !QGuiApplication::screenAt(place.normalGeometry.center()))
            return;
        // Setting the geometry ends the maximised state, so it is set again.
        window->setGeometry(place.normalGeometry);
        window->setWindowState((window->windowState() & ~(Qt::WindowMaximized | Qt::WindowFullScreen)) | place.state);
    }

    // The monitor setup there is now.
    static QString currentSetup()
    {
        QList<QRect> screens;
        const QList<QScreen *> all = QGuiApplication::screens();
        for (const QScreen *screen : all)
            screens << screen->geometry();
        return windowplacement::setupKey(screens);
    }

    // Puts the window where it was saved for this monitor setup, else for the
    // setup saved last, kept on the screens there are. Not restoreGeometry(),
    // which finds the monitor by its place in the list of screens, and that
    // changes when a monitor leaves and returns. The first time, with no
    // place saved, the saveGeometry() bytes of version 1.11.1 and earlier are
    // read instead. See decision 0101.
    void restorePlace(bool first)
    {
        const QString setup = currentSetup();
        placementSetup = setup;
        std::optional<SavedWindowPlace> place = settings.windowPlace(setup);
        if (!place)
            place = settings.windowPlace(settings.lastWindowSetup());
        if (!place) {
            if (const QByteArray old = settings.oldWindowGeometry(); first && !old.isEmpty())
                q->restoreGeometry(old);
            return;
        }
        // The primary screen first: a window on no screen goes there.
        QList<QRect> available;
        const QScreen *primary = QGuiApplication::primaryScreen();
        if (primary)
            available << primary->availableGeometry();
        const QList<QScreen *> all = QGuiApplication::screens();
        for (const QScreen *screen : all) {
            if (screen != primary)
                available << screen->availableGeometry();
        }
        // A window not created yet has no frame: a title bar is allowed for,
        // as restoreGeometry() does.
        const QWindow *handle = q->windowHandle();
        const QMargins frame = handle && handle->frameMargins() != QMargins()
                                   ? handle->frameMargins()
                                   : QMargins(0, q->style()->pixelMetric(QStyle::PM_TitleBarHeight), 0, 0);
        // A maximised window keeps its normal geometry aside: that one is set
        // first, then the window is maximised again.
        q->setWindowState(q->windowState() & ~(Qt::WindowMaximized | Qt::WindowFullScreen));
        q->setGeometry(windowplacement::placed(place->normalGeometry, available, frame));
        if (place->maximized)
            q->setWindowState(q->windowState() | Qt::WindowMaximized);
        logPlace(QStringLiteral("placed for the monitor setup %1").arg(setup));
    }

    // Saves the window's place for this monitor setup. Hidden to the tray,
    // that is the place it was hidden at. Hidden after the monitor setup
    // changed, nothing is saved: the system may have moved the window, and
    // the place saved before stays right for the setup it was saved for.
    void savePlace()
    {
        const QString setup = currentSetup();
        SavedWindowPlace place{q->normalGeometry(), q->isMaximized()};
        if (!q->isVisible()) {
            if (setup != placementSetup) {
                logPlace(QStringLiteral("place not saved: the monitor setup changed while hidden"));
                return;
            }
            if (trayPlace)
                place = {trayPlace->normalGeometry, trayPlace->state.testFlag(Qt::WindowMaximized)};
        }
        placementSetup = setup;
        settings.setWindowPlace(setup, place);
    }

    static void raiseWindow(QWidget *window)
    {
        // Not showNormal(), which would end the maximised state too.
        window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
        window->show();
        window->raise();
        window->activateWindow();
    }

    // The window is hidden while it is minimised or the app is hidden. Its
    // pages freeze while it is hidden, and thaw when it shows again. Hidden
    // long enough, they unload (decision 0064).
    void updateFreezing()
    {
        const bool hidden = appHidden || inTray || q->isMinimized();
        if (hidden)
            freezer->freeze(q);
        else
            freezer->thaw(q);
        if (web.unloader)
            tellUnloader(hidden);
    }

    // Loading a page can take longer than showing the window. So unloaded
    // pages load again only once the window is on the screen (decision 0113).
    void tellUnloader(bool hidden)
    {
        resumeTimer.stop();
        if (hidden || !web.unloader->hasUnloaded())
            web.unloader->setHidden(hidden);
        else
            resumeTimer.start(resumeDelay);
    }

    void setAppHidden(bool hidden)
    {
        if (hidden == appHidden)
            return;
        appHidden = hidden;
        updateFreezing();
    }

    // Hidden to the tray, or back. Coming back shows the Dock icon on macOS,
    // thaws the pages and shows the windows hidden with the main window.
    void setInTray(bool on)
    {
        if (on == inTray)
            return;
        inTray = on;
        if (!on && tray)
            tray->setDockIconVisible(true);
        updateFreezing();
        if (!on) {
            const QList<HiddenWindow> others = std::exchange(hiddenWithWindow, {});
            for (const HiddenWindow &other : others) {
                if (!other.window)
                    continue;
                returnToPlace(other.window, other.place);
                other.window->show();
            }
        }
    }

    // What of the app uses the keys, for the item dialog and the keys of
    // items: the global hotkey, or the name of an action or shortcut of this
    // window or its children; empty when nothing. See
    // docs/ui.md#item-shortcuts.
    QString appKeyUser(const QKeySequence &keys) const
    {
        if (keys.isEmpty())
            return {};
        const QString standard = platform::defaultGlobalHotkey().toString(QKeySequence::PortableText);
        if (QKeySequence::fromString(settings.globalHotkey(standard), QKeySequence::PortableText) == keys)
            return MainWindow::tr("the global hotkey");
        const QList<QAction *> windowActions = q->findChildren<QAction *>();
        for (const QAction *action : windowActions) {
            if (!action->shortcuts().contains(keys))
                continue;
            const QString name = action->iconText();
            return name.isEmpty() ? MainWindow::tr("a command of its own") : name;
        }
        const QList<QShortcut *> shortcuts = q->findChildren<QShortcut *>();
        for (const QShortcut *shortcut : shortcuts) {
            if (!ItemShortcutKeys::isItemShortcut(shortcut) && shortcut->keys().contains(keys))
                return MainWindow::tr("a command of its own");
        }
        return {};
    }

    // Adapted from mirante-core src/ui/MainWindow.cpp, as the functions below.
    // Registers the global hotkey from the device settings, if it has
    // started. A problem shows in Settings….
    void registerHotkey()
    {
        if (!hotkey)
            return;
        hotkeyError.clear();
        const QString standard = platform::defaultGlobalHotkey().toString(QKeySequence::PortableText);
        hotkey->setShortcut(QKeySequence::fromString(settings.globalHotkey(standard), QKeySequence::PortableText),
                            &hotkeyError);
        if (!hotkeyError.isEmpty())
            qWarning("%s", qPrintable(hotkeyError));
    }

    // Makes the tray icon and its menu. At sign-in the app can start before
    // the taskbar, so a missing tray is tried again for a minute.
    void createTray()
    {
        if (!platform::Tray::isAvailable()) {
            if (++trayAttempts < 30)
                QTimer::singleShot(2000, q, [this] { createTray(); });
            else if (startedHidden && !q->isVisible())
                q->showMinimized();   // no tray to wait in, so the taskbar holds it
            return;
        }
        auto *menu = new QMenu(q);
        menu->addAction(MainWindow::tr("Show %1").arg(QStringLiteral(MP_APP_NAME)), q, &MainWindow::bringToFront);
        menu->addAction(MainWindow::tr("Settings…"), q, [this] {
            q->bringToFront();
            if (!QApplication::activeModalWidget())
                showSettings();
        });
        menu->addSeparator();
        // Under a modal dialog, which may hold unsaved input, the dialog comes
        // to the front instead.
        menu->addAction(MainWindow::tr("Quit"), q, [this] {
            if (QApplication::activeModalWidget())
                q->bringToFront();
            else
                QApplication::quit();
        });
        tray = new platform::Tray(QApplication::windowIcon(), QIcon(QStringLiteral(":/app/mirantepages-tray.svg")),
                                  q->shownAppName(), menu, q);
        QObject::connect(tray, &platform::Tray::triggered, q, [this] { toggleFromTray(); });
        QObject::connect(tray, &platform::Tray::reopened, q, &MainWindow::reopen);
        // A click on the Dock icon of the app in front hides it, when the
        // setting is on. A modal dialog stays, as with the hotkey.
        QObject::connect(tray, &platform::Tray::dockClickedInFront, q, [this] {
            if (!q->reopen() && settings.dockClickHides() && !QApplication::activeModalWidget())
                q->hideToTray();
        });
        q->setTrayPresent(true);
        // A hidden start shows no Dock icon on macOS.
        if (startedHidden && !q->isVisible())
            tray->setDockIconVisible(false);
    }

    // A click on the tray icon. Where the click takes the foreground, as on
    // Windows, the app cannot tell whether it was in front, so a window that
    // shows on the current desktop hides.
    void toggleFromTray()
    {
        if (!platform::trayClickTakesForeground()) {
            q->toggleVisible();
            return;
        }
        if (q->isVisible() && !q->isMinimized() && platform::isOnCurrentDesktop(q)
            && !QApplication::activeModalWidget())
            q->hideToTray();
        else
            q->bringToFront();
    }

    // Turns starting at sign-in on or off after Settings…, and tells the user
    // when the system refused, or on macOS still needs their approval.
    void setStartAtSignIn(bool on)
    {
        QString error;
        if (!platform::loginitem::setEnabled(on, &error)) {
            QMessageBox::warning(q, MainWindow::tr("Settings"),
                                 MainWindow::tr("%1 could not change whether it starts at sign-in. %2")
                                     .arg(QStringLiteral(MP_APP_NAME), error));
        } else if (on && platform::loginitem::needsApproval()) {
            const auto answer = QMessageBox::information(
                q, MainWindow::tr("Settings"),
                MainWindow::tr("macOS starts %1 at sign-in only after you allow it in System Settings > General > "
                               "Login Items. Open System Settings now?")
                    .arg(QStringLiteral(MP_APP_NAME)),
                QMessageBox::Open | QMessageBox::Cancel, QMessageBox::Open);
            if (answer == QMessageBox::Open)
                platform::loginitem::openSystemSettings();
        }
    }

    // Escape in the sidebar: the shown page takes the focus, in the widget
    // that last had it, else the first one that takes it. Nothing for the
    // Inbox, the Trash or the empty state.
    void focusPage()
    {
        TabGroupView *view = area->currentTabGroupView();
        ItemView *page = view ? view->currentView() : nullptr;
        if (!page)
            return;
        QWidget *target = page->focusWidget();
        if (!target) {
            for (QWidget *child : page->findChildren<QWidget *>()) {
                if (child->isVisible() && (child->focusPolicy() & Qt::TabFocus)) {
                    target = child;
                    break;
                }
            }
        }
        (target ? target : page)->setFocus(Qt::ShortcutFocusReason);
    }

    // View > Focus Page: the keyboard focus goes to the body of what the
    // page area shows: the current tab's page or note, else the list of the
    // Inbox, Favorites or the Trash, or an Inbox preview's page.
    void focusBody()
    {
        if (TabGroupView *view = area->currentTabGroupView()) {
            if (ItemView *page = view->currentView())
                page->focusBody();
            return;
        }
        QWidget *shown = area->view(area->currentTab());
        if (!shown)
            return;
        for (ItemView *page : shown->findChildren<ItemView *>()) {
            if (page->isVisible()) {
                page->focusBody();
                return;
            }
        }
        for (QAbstractItemView *list : shown->findChildren<QAbstractItemView *>()) {
            if (list->isVisible()) {
                list->setFocus(Qt::ShortcutFocusReason);
                return;
            }
        }
        shown->setFocus(Qt::ShortcutFocusReason);
    }

    // Go To…: the switcher over the main window.
    void showSwitcher()
    {
        if (!switcher) {
            switcher = new Switcher(model, kinds, q);
            switcher->setItemIcons(itemIcons);
            switcher->setGroupFilter(groupFilter);
            switcher->setObjectName(QStringLiteral("switcher"));
            // The window comes to the front with the chosen tab group, as
            // for the extension's openInApp.
            // A focus tab group opens itself; an item opens in its home.
            QObject::connect(switcher, &Switcher::activated, q, [this](const SwitcherEntry &entry) {
                if (entry.kind == SwitcherEntry::Kind::Task) {
                    focusTaskInSidebar(entry);
                    raiseWindow(q);
                    return;
                }
                if (entry.kind == SwitcherEntry::Kind::FocusGroup)
                    q->openFocusGroup(entry.id);
                else
                    q->openTabGroup(entry.tabGroupId,
                                    entry.kind == SwitcherEntry::Kind::Item ? entry.id : QString());
                // The chosen row shows in the sidebar, with its parents
                // expanded, even while the sidebar is hidden.
                showClosedTaskOf(entry);
                sidebar->reveal(entry.id);
                raiseWindow(q);
            });
            // A new or reloaded workspace makes the listed entries stale.
            QObject::connect(&model, &Model::modelReset, switcher, &QWidget::hide);
        }
        switcher->popup(q);
    }

    // Turns on Show Done and Archived Tasks when the switcher's entry is a
    // done or archived task, or in one, so its row can be seen.
    void showClosedTaskOf(const SwitcherEntry &entry)
    {
        const Task *task = entry.kind == SwitcherEntry::Kind::Task ? model.task(entry.id)
                                                                   : model.taskOfTabGroup(entry.tabGroupId);
        if (task && task->isClosed() && !sidebar->showClosedTasks())
            sidebar->setShowClosedTasks(true);
    }

    // A task chosen in the switcher: the sidebar shows, with the task
    // selected and its parents expanded, and the tree takes the focus.
    // Nothing opens.
    void focusTaskInSidebar(const SwitcherEntry &entry)
    {
        if (!model.task(entry.id))
            return;
        if (!sidebar->isVisibleTo(q))
            showSidebar(true);
        showClosedTaskOf(entry);
        sidebar->reveal(entry.id);
        sidebar->focusTree();
    }

    // The open views write the edits they have not saved yet, such as a
    // note's last typing, before the store writes or leaves the workspace.
    void savePendingEdits() { area->savePending(); }

    // Before the main window closes or the app quits: the views' last edits,
    // then the store, then this computer's state of the workspace. Writes
    // that keep failing would be lost: the user decides. False when the user
    // keeps the window.
    bool saveBeforeClosing()
    {
        // Quitting cancels the downloads that run, so the user decides.
        if (const int active = web.downloads ? web.downloads->activeCount() : 0; active > 0
            && !confirm(active == 1
                            ? MainWindow::tr("A download is in progress. Quitting cancels it. Quit anyway?")
                            : MainWindow::tr("%1 downloads are in progress. Quitting cancels them. Quit anyway?")
                                  .arg(active)))
            return false;
        savePendingEdits();
        store.flush();
        if (store.hasUnsavedChanges() && !confirm(MainWindow::tr("Some changes could not be saved. Quit anyway?")))
            return false;
        savePlace();
        settings.setSplitterState(splitterState());
        settings.setSidebarShown(sidebar->isVisibleTo(q));
        saveSidebarState();
        saveOpenTabs();
        return true;
    }

    // The app was asked to quit, from the Dock, by logging out or at the end
    // of the session. Qt then closes the windows in no fixed order, so what
    // is shown is saved first, and nothing is saved while the windows close. False when the user keeps the app open.
    // Without a tray, Quit from the menu closes the main window first, which
    // saves there; with one, it quits through here.
    bool prepareToQuit()
    {
        // A window hidden to the tray, or not shown yet after a hidden
        // start, still saves; one that closed already saved.
        if (quitting || closed)
            return true;
        if (!saveBeforeClosing())
            return false;
        quitting = true;
        holdSaving = true;
        // Saving resumes if the quit was cancelled and the window stays,
        // shown or hidden to the tray.
        QTimer::singleShot(0, q, [this] {
            if (!closed) {
                quitting = false;
                holdSaving = false;
            }
        });
        return true;
    }

    // Whether the id names a tab group that can open: it exists, and its
    // task is not in the trash.
    // A tab group or focus tab group that the group filter hides does not
    // stay shown: the empty state shows, and its view stays open out of
    // sight. See docs/ui.md#group-filter.
    void hideFiltered()
    {
        const QString shown = area->currentTab();
        if (shown.isEmpty())
            return;
        if (model.tabGroup(shown) && !groupFilter->showsTabGroup(shown))
            area->hideCurrent();
        else if (const FocusGroup *focusGroup = model.focusGroup(shown);
                 focusGroup && !groupFilter->showsFocusGroup(*focusGroup))
            area->hideCurrent();
    }

    // Opening a tab group or focus tab group that the filter hides, as from
    // the extension or a link, shows all groups first, so its row can show.
    void widenFilterFor(const QString &id)
    {
        if (groupFilter->isAll())
            return;
        const FocusGroup *focusGroup = model.focusGroup(id);
        const bool hidden = focusGroup ? !groupFilter->showsFocusGroup(*focusGroup)
                                       : (model.tabGroup(id) && !groupFilter->showsTabGroup(id));
        if (hidden)
            q->chooseGroupFilter(QString());
    }

    bool canOpen(const QString &tabGroupId) const
    {
        const Task *task = model.taskOfTabGroup(tabGroupId);
        return model.tabGroup(tabGroupId) && task && !model.taskInTrash(task->id);
    }

    // F5. In the sidebar, it reveals the sidebar's selected row. Outside it,
    // it reveals the row of what the page area shows: the first selected row
    // of Favorites or Recent, the saved item of a temporary tab's page, else
    // the open row, which is the current tab's item, a focus tab group's
    // current item, or the view's own row. The sidebar's selected row is
    // often left elsewhere, so it is not what the user looks at. With
    // neither, the selected row. An item of a focus tab group reveals its
    // home row, as Show in Sidebar does; an Inbox entry's item, which has
    // none, its row under the focus tab group.
    void showSelectedInSidebar()
    {
        const bool inSidebar = sidebar->isAncestorOf(QApplication::focusWidget());
        if (!sidebar->isVisibleTo(q))
            showSidebar(true);
        if (!inSidebar) {
            const QString shown = area->currentTab();
            QStringList ids;
            if (auto *favorites = qobject_cast<FavoritesView *>(area->view(shown)))
                ids = favorites->selectedIds();
            else if (auto *recent = qobject_cast<RecentView *>(area->view(shown)))
                ids = recent->selectedIds();
            if (!ids.isEmpty() && sidebar->model()->indexOf(ids.constFirst()).isValid()) {
                sidebar->reveal(ids.constFirst());
                return;
            }
            if (revealSavedTemporaryPage())
                return;
            if (sidebar->revealOpen())
                return;
        }
        sidebar->revealFocused();
    }

    // A temporary tab whose page is saved as an item: the item's row, one of
    // the shown tab group's first, else the first in the sidebar's order
    // that has a row. False for an item tab, or a page saved nowhere.
    bool revealSavedTemporaryPage()
    {
        TabGroupView *view = area->currentTabGroupView();
        if (!view || !view->currentItemId().isEmpty())
            return false;
        QStringList ids = samepage::savedItems(model, view->currentAddress());
        const TabGroup *shown = model.tabGroup(view->tabGroupId());
        std::stable_partition(ids.begin(), ids.end(), [shown](const QString &id) {
            return shown && std::any_of(shown->items.begin(), shown->items.end(),
                                        [&id](const Item &item) { return item.id == id; });
        });
        for (const QString &id : std::as_const(ids)) {
            if (sidebar->model()->indexOf(id).isValid()) {
                sidebar->reveal(id);
                return true;
            }
        }
        return false;
    }

    // What is shown, as DeviceSettings keeps it.
    OpenTabsState openTabsState() const
    {
        OpenTabsState state;
        state.current = area->currentTab();
        if (TabGroupView *view = area->currentTabGroupView())
            state.currentItem = view->currentItemId();
        return state;
    }

    // The item of the tab shown, for Recent's Opened tab, when what is shown
    // changed: another view, or another tab. Only items of tab groups, and
    // not while the window restores what it showed.
    void recordOpened(const OpenTabsState &shown)
    {
        const bool same = shown.current == lastShown.current && shown.currentItem == lastShown.currentItem;
        lastShown = shown;
        if (same || holdSaving || shown.currentItem.isEmpty() || !model.item(shown.currentItem))
            return;
        recentlyOpened->record(shown.currentItem);
    }

    void saveOpenTabs()
    {
        if (!holdSaving && !workspace.isEmpty())
            settings.setOpenTabs(workspace, openTabsState());
    }

    // After a workspace opens: what it showed last, a tab group or a focus
    // tab group at its current item, the Inbox, Favorites or the Trash. The tab groups
    // shown before it are not opened again (decision 0038); the focus tab
    // groups are open already.
    void restoreOpenTabs()
    {
        holdSaving = true;
        tabHistory->clear();
        shownNow = shownBefore = OpenTabsState();
        showState(settings.openTabs(workspace), false);
        // What was restored is not an opening, even if a later signal reports it.
        lastShown = openTabsState();
        holdSaving = false;
        saveOpenTabs();
        // Back, and Switch to Last Tab, start from what was restored.
        tabHistory->visit(lastShown);
        rememberShown(lastShown);
        lastTabAction->setEnabled(false);
    }

    // Whether a view of the state can still show: the Inbox, Favorites,
    // Recent and the Trash always can; a tab group while it is in the
    // workspace and out of the trash; a focus tab group while it exists.
    bool canShow(const OpenTabsState &state) const
    {
        static const QStringList views{kInboxId, kTrashId, kFavoritesId, kRecentId};
        return views.contains(state.current) || canOpen(state.current) || model.focusGroup(state.current);
    }

    // Shows the state's view, at its item. widen shows all groups if the
    // group filter hides it; what is restored at the start is hidden after,
    // by hideFiltered().
    void showState(const OpenTabsState &state, bool widen)
    {
        if (state.current == kInboxId)
            q->openInbox();
        else if (state.current == kTrashId)
            q->openTrash();
        else if (state.current == kFavoritesId)
            q->openFavorites();
        else if (state.current == kRecentId)
            q->openRecent();
        else if (canOpen(state.current)) {
            if (widen)
                widenFilterFor(state.current);
            area->openTabGroup(state.current, state.currentItem);
        } else if (model.focusGroup(state.current)) {
            if (widen)
                widenFilterFor(state.current);
            area->openFocusGroup(state.current, state.currentItem);
        }
    }

    // Back or Forward: the entry found shows without being added again; if
    // it shows another item, as when its item was removed, that replaces it.
    void moveInHistory(bool back)
    {
        const auto accept = [this](const OpenTabsState &state) { return canShow(state); };
        const std::optional<OpenTabsState> target = back ? tabHistory->back(accept) : tabHistory->forward(accept);
        if (!target)
            return;
        movingInHistory = true;
        showState(*target, true);
        movingInHistory = false;
        tabHistory->replaceCurrent(openTabsState());
    }

    // Keeps the last two distinct things shown, so Switch to Last Tab
    // swaps them.
    void rememberShown(const OpenTabsState &shown)
    {
        if (shown.current.isEmpty()
            || (shown.current == shownNow.current && shown.currentItem == shownNow.currentItem))
            return;
        shownBefore = shownNow;
        shownNow = shown;
        if (lastTabAction)
            lastTabAction->setEnabled(!shownBefore.current.isEmpty());
    }

    void switchToLastTab()
    {
        if (shownBefore.current.isEmpty() || !canShow(shownBefore))
            return;
        showState(shownBefore, true);
    }

    void updateHistoryActions()
    {
        const bool back = tabHistory->canGoBack();
        const bool forward = tabHistory->canGoForward();
        backAction->setEnabled(back);
        forwardAction->setEnabled(forward);
        toolBar->setHistory(back, forward);
    }

    // History > Changed and Opened: the items of Recent's tabs, at most
    // historyMenuRows, then Show All, which opens Recent at that tab. Built
    // each time the menu opens. See docs/ui.md#the-history-menu.
    static constexpr int historyMenuRows = 20;

    void fillHistoryMenu(QMenu *menu, RecentView::Tab tab)
    {
        menu->clear();
        const std::vector<recent::Entry> entries = tab == RecentView::Tab::Changed
            ? recent::changed(model, kinds, groupFilter)
            : recent::opened(model, kinds, recentlyOpened->items(), groupFilter);
        int rows = 0;
        for (const recent::Entry &entry : entries) {
            if (rows++ == historyMenuRows)
                break;
            QString title = entry.title;
            // & would mark a mnemonic.
            title.replace(QLatin1Char('&'), QStringLiteral("&&"));
            QAction *action = menu->addAction(title);
            if (const Item *item = model.item(entry.itemId))
                action->setIcon(itemIcons ? itemIcons->icon(*item) : QIcon());
            action->setToolTip(entry.address.isEmpty() ? entry.where : entry.where + QLatin1Char('\n') + entry.address);
            const QString tabGroupId = entry.tabGroupId;
            const QString itemId = entry.itemId;
            QObject::connect(action, &QAction::triggered, q, [this, tabGroupId, itemId] {
                q->openTabGroup(tabGroupId, itemId);
                sidebar->reveal(itemId);
            });
        }
        if (entries.empty())
            menu->addAction(tab == RecentView::Tab::Changed ? MainWindow::tr("No Changed Items")
                                                            : MainWindow::tr("No Opened Items"))
                ->setEnabled(false);
        menu->addSeparator();
        QAction *all = menu->addAction(MainWindow::tr("Show All"));
        QObject::connect(all, &QAction::triggered, q, [this, tab] {
            q->openRecent();
            if (auto *view = qobject_cast<RecentView *>(area->view(kRecentId)))
                view->setCurrentTab(tab);
        });
    }

    // Manage Profiles…: the dialog edits the workspace's profiles. The
    // deleted profiles' logins on this computer go with them.
    void manageProfiles()
    {
        ProfilesDialog dialog(model.workspace(), q);
        if (ProfileManager *profiles = web.profiles)
            dialog.setClearData([profiles](const QString &id) { profiles->clearProfile(id); });
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (!store.canChange(store::workspaceFileName())) {
            QMessageBox::information(q, QGuiApplication::applicationDisplayName(),
                                     MainWindow::tr("The workspace file cannot be changed now."));
            return;
        }
        // Only the profiles come from the dialog. The rest of the workspace
        // may have changed while it was open, as from another computer.
        const WorkspaceInfo edited = dialog.value();
        WorkspaceInfo info = model.workspace();
        info.profiles = edited.profiles;
        info.defaultProfile = edited.defaultProfile;
        model.setWorkspace(info);
        if (ProfileManager *profiles = web.profiles) {
            for (const QString &id : dialog.removedProfiles())
                profiles->removeProfile(id);
        }
    }

    // The open workspace's plugin list, for the library's states, the
    // Plugins dialog and the plugin tabs' bars. Called when a workspace
    // opens and whenever the model's workspace changes, as after sync.
    void updateWorkspacePlugins()
    {
        if (plugins)
            plugins->setWorkspacePlugins(model.workspace().plugins);
    }

    // The folders a debugging folder must stay outside: the open workspace
    // and the recent ones.
    void updateKnownWorkspaces()
    {
        if (!plugins)
            return;
        QStringList dirs = settings.recentWorkspaces();
        if (!workspace.isEmpty() && !isSample(workspace))
            dirs.prepend(workspace);
        plugins->setKnownWorkspaces(dirs);
    }

    // The notice of plugins missing or out of date, once per opening of a
    // workspace, after the library has read the installed plugins. While
    // plugins are off it is not shown, and turning them off hides it.
    void showPluginNoticeWhenRead()
    {
        if (!plugins || !plugins->isEnabled()) {
            pluginNoticePending = false;
            pluginNoticeBar->hide();
            return;
        }
        if (!pluginNoticePending) {
            // A bar on show follows the library, so installing or updating
            // what it names hides it. A closed bar stays closed.
            if (!pluginNoticeBar->isHidden())
                pluginNoticeBar->showFor(plugins->workspaceUses());
            return;
        }
        if (plugins->isReading())
            return;
        pluginNoticePending = false;
        pluginNoticeBar->showFor(plugins->workspaceUses());
    }

    // Settings…, on its General tab or on Plugins. The Extension tab shows
    // when the window has its server and registration. The pool
    // takes its limit at once, and the unloader its delay; tab groups read the other count when they
    // start loading. The hotkey is registered again, and starting at
    // sign-in changes in the system only when it was changed.
    void showSettings(bool onPlugins = false)
    {
        SettingsDialog dialog(settings, q, hostRegistration, extensionServer, plugins);
        if (onPlugins)
            dialog.showPluginsTab();
        dialog.setHotkeyError(hotkeyError);
        dialog.setTrayAvailable(trayPresent);
        if (offersStartAtSignIn)
            dialog.setStartAtSignIn(platform::loginitem::isEnabled());
        if (trayPresent && platform::Tray::reportsDockClicks())
            dialog.offerDockClickHides();
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (web.pool)
            web.pool->setLimit(settings.hiddenPageLimit());
        if (web.unloader)
            web.unloader->setDelay(settings.unloadHiddenAfter() * 60 * 1000);
        itemIcons->setPageIconsShown(settings.pageIcons());
        if (web.profiles) {
            web.profiles->setAskWhereToSave(settings.askWhereToSave());
            web.profiles->setDownloadFolder(settings.downloadFolder());
        }
        for (ItemView *view : q->findChildren<ItemView *>())
            view->settingsChanged();
        // Unknown follows the system again.
        QGuiApplication::styleHints()->setColorScheme(settings.appearance());
        applyWindowColour();
        // The dialog has closed, so a hotkey that could not be registered is
        // told here.
        registerHotkey();
        if (!hotkeyError.isEmpty())
            QMessageBox::warning(q, MainWindow::tr("Settings"), hotkeyError);
        // An item's keys that became the global hotkey are left to it.
        if (itemKeys)
            itemKeys->refresh();
        if (dialog.offersStartAtSignIn() && dialog.startAtSignIn() != platform::loginitem::isEnabled())
            setStartAtSignIn(dialog.startAtSignIn());
    }

    // The window colour of Settings, on the window's frame. See
    // docs/ui.md#window-colour.
    void applyWindowColour()
    {
        const QColor colour(settings.windowColour());   // invalid when empty
        toolBar->setFrameColour(colour);
        sidebar->setFrameColour(colour, settings.windowColourOnTree());
        // Within the window on Windows and Linux; on macOS it is the system's.
        QMenuBar *bar = q->menuBar();
        bar->setAutoFillBackground(colour.isValid());
        bar->setPalette(colour.isValid() ? framecolour::palette(QApplication::palette(), colour) : QPalette());
        platform::setTitleBarColour(q, colour, colour.isValid() ? framecolour::textOn(colour) : QColor());
    }

    // Before the main window goes: its views, while the services they use
    // still exist.
    void deleteViews()
    {
        holdSaving = true;
        delete q->takeCentralWidget();
    }

    // The toolbar's Downloads button follows the list: it shows once a
    // download starts in this run, with the progress of those that run.
    void followDownloads()
    {
        DownloadList *list = web.downloads;
        if (!list)
            return;
        const auto update = [this, list] {
            toolBar->setDownloads(list->hasSessionDownloads(), list->activeCount(), list->activeProgress());
        };
        for (auto signal : {&DownloadList::added, &DownloadList::changed, &DownloadList::removed})
            QObject::connect(list, signal, q, update);
        update();
    }

    void buildMenus()
    {
        QMenuBar *bar = q->menuBar();

        QMenu *file = bar->addMenu(MainWindow::tr("&File"));
        // Adapted from mirante-core src/ui/MainWindow.cpp, the New Workspace
        // action.
        QAction *newWorkspace = file->addAction(MainWindow::tr("&New Workspace…"));
        newWorkspace->setObjectName(QStringLiteral("newWorkspaceAction"));
        newWorkspace->setShortcut(QKeySequence::New);
        QObject::connect(newWorkspace, &QAction::triggered, q, [this] { promptNewWorkspace(); });
        QAction *open = file->addAction(MainWindow::tr("&Open Workspace…"));
        open->setShortcut(QKeySequence::Open);
        QObject::connect(open, &QAction::triggered, q, [this] {
            const QString start = isSample(workspace) ? QString() : workspace;
            const QString path = QFileDialog::getOpenFileName(
                q, MainWindow::tr("Open Workspace"), start,
                MainWindow::tr("Mirante Pages workspace (%1)").arg(store::workspaceFileName()));
            if (!path.isEmpty())
                q->openWorkspace(path);
        });
        // Built each time it is shown, from the device settings.
        QMenu *recentMenu = file->addMenu(MainWindow::tr("Open &Recent"));
        QObject::connect(recentMenu, &QMenu::aboutToShow, q, [this, recentMenu] {
            recentMenu->clear();
            const QStringList folders = settings.recentWorkspaces();
            for (const QString &folder : folders) {
                QAction *action = recentMenu->addAction(QDir::toNativeSeparators(folder));
                QObject::connect(action, &QAction::triggered, q, [this, folder] { q->openWorkspace(folder); });
            }
            if (folders.isEmpty())
                recentMenu->addAction(MainWindow::tr("No Recent Workspaces"))->setEnabled(false);
            recentMenu->addSeparator();
            QAction *clear = recentMenu->addAction(MainWindow::tr("Clear Recent"));
            clear->setEnabled(!folders.isEmpty());
            QObject::connect(clear, &QAction::triggered, q, [this] { settings.clearRecentWorkspaces(); });
        });
        // Adapted from mirante-core src/ui/MainWindow.cpp, the Show Folder
        // action. The sample, built into the app, has no folder to show.
        showFolderAction = file->addAction(MainWindow::tr("Show Workspace &Folder"));
        showFolderAction->setObjectName(QStringLiteral("showWorkspaceFolder"));
        showFolderAction->setEnabled(false);   // until a workspace folder opens
        QObject::connect(showFolderAction, &QAction::triggered, q, [this] {
            if (!workspace.isEmpty() && !isSample(workspace))
                openFolder(workspace);
        });
        file->addSeparator();
        newGroupAction = file->addAction(MainWindow::tr("New &Group…"));
        newGroupAction->setObjectName(QStringLiteral("newGroup"));
        newGroupAction->setEnabled(false);   // until a workspace opens
        QObject::connect(newGroupAction, &QAction::triggered, q, [this] { actions->newGroup(); });
        // See docs/ui.md#duplicate-pages.
        findDuplicatesAction = file->addAction(MainWindow::tr("Find &Duplicate Pages…"));
        findDuplicatesAction->setObjectName(QStringLiteral("findDuplicatesAction"));
        findDuplicatesAction->setEnabled(false);   // until a workspace opens
        QObject::connect(findDuplicatesAction, &QAction::triggered, q, &MainWindow::showDuplicates);
        file->addSeparator();
        QAction *preferences = file->addAction(MainWindow::tr("Se&ttings…"));
        preferences->setObjectName(QStringLiteral("settingsAction"));
        preferences->setMenuRole(QAction::PreferencesRole);
        preferences->setShortcut(QKeySequence::Preferences);
        QObject::connect(preferences, &QAction::triggered, q, [this] { showSettings(); });
        pluginsAction = file->addAction(MainWindow::tr("Pl&ugins…"));
        pluginsAction->setObjectName(QStringLiteral("pluginsAction"));
        // Stays in the File menu on macOS, where Settings… moves to the
        // application menu.
        pluginsAction->setMenuRole(QAction::NoRole);
        pluginsAction->setVisible(false);   // until setPlugins()
        QObject::connect(pluginsAction, &QAction::triggered, q, [this] { q->showPlugins(); });
        file->addSeparator();
        QAction *quit = file->addAction(MainWindow::tr("&Quit"));
        quit->setShortcut(QKeySequence::Quit);
        quit->setMenuRole(QAction::QuitRole);
        // With a tray, closing may only hide the window, so Quit quits.
        QObject::connect(quit, &QAction::triggered, q, [this] {
            if (trayPresent)
                QApplication::quit();
            else
                q->close();
        });

        // The View menu, in groups: what the window shows, where to go,
        // where the keyboard focus goes, then the sidebar's tree, all of it
        // and the selected row. See docs/ui.md#the-view-menu.
        QMenu *view = bar->addMenu(MainWindow::tr("&View"));
        showSidebarAction = view->addAction(MainWindow::tr("&Sidebar"));
        showSidebarAction->setObjectName(QStringLiteral("showSidebar"));
        showSidebarAction->setCheckable(true);
        showSidebarAction->setChecked(sidebar->isVisibleTo(q));
        // F4, at the user's request, instead of Mirante's Ctrl+B.
        showSidebarAction->setShortcut(QKeySequence(Qt::Key_F4));
        QObject::connect(showSidebarAction, &QAction::triggered, q, [this](bool on) { showSidebar(on); });
        showClosedAction = view->addAction(MainWindow::tr("Show &Done and Archived Tasks"));
        showClosedAction->setObjectName(QStringLiteral("showClosedTasks"));
        showClosedAction->setCheckable(true);
        showClosedAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H));
        QObject::connect(showClosedAction, &QAction::toggled, q,
                         [this](bool on) { sidebar->setShowClosedTasks(on); });
        QObject::connect(sidebar, &Sidebar::showClosedTasksChanged, q, [this](bool on) {
            const QSignalBlocker blocker(showClosedAction);
            showClosedAction->setChecked(on);
        });
        // The group filter: Choose Group… opens the toolbar's group box, so
        // the arrow keys and Return pick a group; Show All Groups clears the
        // filter. See docs/ui.md#group-filter.
        QAction *chooseGroup = view->addAction(MainWindow::tr("Choose &Group…"));
        chooseGroup->setObjectName(QStringLiteral("chooseGroupAction"));
        chooseGroup->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
        QObject::connect(chooseGroup, &QAction::triggered, q, [this] {
            QComboBox *box = toolBar->groupBox();
            box->setFocus(Qt::ShortcutFocusReason);
            box->showPopup();
        });
        QAction *allGroups = view->addAction(MainWindow::tr("Show &All Groups"));
        allGroups->setObjectName(QStringLiteral("allGroupsAction"));
        allGroups->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_0));
        QObject::connect(allGroups, &QAction::triggered, q, [this] { q->chooseGroupFilter(QString()); });

        view->addSeparator();
        // In every window, also while a page has the focus.
        goToAction = view->addAction(MainWindow::tr("&Go To…"));
        goToAction->setObjectName(QStringLiteral("goToAction"));
        goToAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
        goToAction->setShortcutContext(Qt::ApplicationShortcut);
        QObject::connect(goToAction, &QAction::triggered, q, [this] { showSwitcher(); });
        // The Inbox, Favorites, Recent and the Trash, as their sidebar rows open them, in
        // their order in the sidebar. Ctrl+1 to 9 show the tabs of a tab group.
        const auto addOpen = [&](const char *name, const QString &text, const QKeySequence &keys,
                                 void (MainWindow::*open)()) {
            QAction *action = view->addAction(text);
            action->setObjectName(QString::fromLatin1(name));
            action->setShortcut(keys);
            QObject::connect(action, &QAction::triggered, q, open);
        };
        addOpen("openInboxAction", MainWindow::tr("Go to &Inbox"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_1),
               &MainWindow::openInbox);
        addOpen("openFavoritesAction", MainWindow::tr("Go to F&avorites"),
               QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_2), &MainWindow::openFavorites);
        addOpen("openRecentAction", MainWindow::tr("Go to &Recent"), platform::openRecentKey(), &MainWindow::openRecent);
        addOpen("openTrashAction", MainWindow::tr("Go to &Trash"), platform::openTrashKey(), &MainWindow::openTrash);
        // In every window, as Go To… is. See docs/ui.md#downloads.
        QAction *downloadsAction = view->addAction(MainWindow::tr("&Downloads"));
        downloadsAction->setObjectName(QStringLiteral("downloadsAction"));
        downloadsAction->setShortcut(platform::downloadsKey());
        downloadsAction->setShortcutContext(Qt::ApplicationShortcut);
        downloadsAction->setEnabled(web.downloads != nullptr);
        QObject::connect(downloadsAction, &QAction::triggered, q, &MainWindow::showDownloads);

        view->addSeparator();
        QAction *showSelected = view->addAction(MainWindow::tr("Show Se&lected in Sidebar"));
        showSelected->setObjectName(QStringLiteral("showSelectedAction"));
        showSelected->setShortcut(QKeySequence(Qt::Key_F5));
        QObject::connect(showSelected, &QAction::triggered, q, [this] { showSelectedInSidebar(); });
        QAction *focusSidebar = view->addAction(MainWindow::tr("&Focus Sidebar"));
        focusSidebar->setObjectName(QStringLiteral("focusSidebarAction"));
        focusSidebar->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E));
        QObject::connect(focusSidebar, &QAction::triggered, q, [this] {
            if (!sidebar->isVisibleTo(q))
                showSidebar(true);
            sidebar->focusTree();
        });
        QAction *focusPageAction = view->addAction(MainWindow::tr("Focus &Page"));
        focusPageAction->setObjectName(QStringLiteral("focusPageAction"));
        focusPageAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_B));
        QObject::connect(focusPageAction, &QAction::triggered, q, [this] { focusBody(); });

        view->addSeparator();
        QAction *expand = view->addAction(MainWindow::tr("&Expand All"));
        expand->setObjectName(QStringLiteral("expandAllAction"));
        expand->setShortcut(QKeySequence(Qt::Key_F7));
        QObject::connect(expand, &QAction::triggered, q, [this] { sidebar->expandAll(); });
        QAction *collapse = view->addAction(MainWindow::tr("&Collapse All"));
        collapse->setObjectName(QStringLiteral("collapseAllAction"));
        collapse->setShortcut(QKeySequence(Qt::Key_F8));
        QObject::connect(collapse, &QAction::triggered, q, [this] { sidebar->collapseAll(); });
        QAction *collapseOthers = view->addAction(MainWindow::tr("Collapse All &but Selected"));
        collapseOthers->setObjectName(QStringLiteral("collapseAllButSelectedAction"));
        collapseOthers->setShortcut(QKeySequence(Qt::Key_F6));
        QObject::connect(collapseOthers, &QAction::triggered, q, [this] { sidebar->collapseAllButFocused(); });

        view->addSeparator();
        QAction *expandUnder = view->addAction(MainWindow::tr("Expand Selected &Row"));
        expandUnder->setObjectName(QStringLiteral("expandSelectedAction"));
        expandUnder->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F7));
        QObject::connect(expandUnder, &QAction::triggered, q,
                         [this] { sidebar->setFocusedSubtreeExpanded(true); });
        QAction *collapseUnder = view->addAction(MainWindow::tr("Collapse Selected R&ow"));
        collapseUnder->setObjectName(QStringLiteral("collapseSelectedAction"));
        collapseUnder->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F8));
        QObject::connect(collapseUnder, &QAction::triggered, q,
                         [this] { sidebar->setFocusedSubtreeExpanded(false); });

        // The History menu: Back and Forward through what the page area
        // showed, then the items of Recent's two tabs. See
        // docs/ui.md#the-history-menu.
        QMenu *history = bar->addMenu(MainWindow::tr("Hi&story"));
        history->setObjectName(QStringLiteral("historyMenu"));
        backAction = history->addAction(lineIcon(QStringLiteral("back")), MainWindow::tr("&Back"));
        backAction->setObjectName(QStringLiteral("historyBackAction"));
        backAction->setShortcut(platform::historyBackKey());
        backAction->setShortcutContext(Qt::ApplicationShortcut);
        QObject::connect(backAction, &QAction::triggered, q, &MainWindow::goBack);
        forwardAction = history->addAction(lineIcon(QStringLiteral("forward")), MainWindow::tr("&Forward"));
        forwardAction->setObjectName(QStringLiteral("historyForwardAction"));
        forwardAction->setShortcuts(platform::historyForwardKeys());
        forwardAction->setShortcutContext(Qt::ApplicationShortcut);
        QObject::connect(forwardAction, &QAction::triggered, q, &MainWindow::goForward);
        // The left hand's way between two tabs. See docs/ui.md#switch-to-last-tab.
        lastTabAction = history->addAction(MainWindow::tr("Switch to &Last Tab"));
        lastTabAction->setObjectName(QStringLiteral("lastTabAction"));
        lastTabAction->setShortcut(platform::lastTabKey());
        lastTabAction->setShortcutContext(Qt::ApplicationShortcut);
        lastTabAction->setEnabled(false);
        QObject::connect(lastTabAction, &QAction::triggered, q, &MainWindow::switchToLastTab);
        history->addSeparator();
        QMenu *changedMenu = history->addMenu(MainWindow::tr("&Changed"));
        changedMenu->setObjectName(QStringLiteral("historyChangedMenu"));
        changedMenu->setToolTipsVisible(true);
        QObject::connect(changedMenu, &QMenu::aboutToShow, q,
                         [this, changedMenu] { fillHistoryMenu(changedMenu, RecentView::Tab::Changed); });
        QMenu *openedMenu = history->addMenu(MainWindow::tr("&Opened"));
        openedMenu->setObjectName(QStringLiteral("historyOpenedMenu"));
        openedMenu->setToolTipsVisible(true);
        QObject::connect(openedMenu, &QMenu::aboutToShow, q,
                         [this, openedMenu] { fillHistoryMenu(openedMenu, RecentView::Tab::Opened); });
        updateHistoryActions();
        QObject::connect(tabHistory, &TabHistory::changed, q, [this] { updateHistoryActions(); });

        QMenu *profilesMenu = bar->addMenu(MainWindow::tr("&Profiles"));
        manageProfilesAction = profilesMenu->addAction(MainWindow::tr("&Manage Profiles…"));
        manageProfilesAction->setObjectName(QStringLiteral("manageProfilesAction"));
        manageProfilesAction->setEnabled(false);   // until a workspace opens
        QObject::connect(manageProfilesAction, &QAction::triggered, q, [this] { manageProfiles(); });

        QMenu *help = bar->addMenu(MainWindow::tr("&Help"));
        // In the application menu on macOS, as Mac apps have it.
        checkForUpdatesAction = help->addAction(MainWindow::tr("Check for &Updates…"));
        checkForUpdatesAction->setObjectName(QStringLiteral("checkForUpdatesAction"));
        checkForUpdatesAction->setMenuRole(QAction::ApplicationSpecificRole);
        checkForUpdatesAction->setEnabled(false);   // until there are update checks
        QObject::connect(checkForUpdatesAction, &QAction::triggered, q, [this] {
            if (updates)
                updates->checkNow();
        });
        QAction *about = help->addAction(MainWindow::tr("&About %1").arg(QStringLiteral(MP_APP_NAME)));
        about->setMenuRole(QAction::AboutRole);
        QObject::connect(about, &QAction::triggered, q, [this] { showAbout(); });
    }

    // A manual check that found nothing to show says so; an automatic one
    // says nothing. Why a check failed is only logged.
    void connectUpdates()
    {
        QObject::connect(updates, &UpdateChecks::updateAvailable, q,
                         [this](const UpdateChecks::Update &update, bool) { updateBar->showUpdate(update); });
        QObject::connect(updates, &UpdateChecks::upToDate, q, [this] {
            QMessageBox::information(q, MainWindow::tr("Check for Updates"),
                                     MainWindow::tr("%1 %2 is the newest version.")
                                         .arg(QStringLiteral(MP_APP_NAME), QStringLiteral(MP_VERSION)));
        });
        QObject::connect(updates, &UpdateChecks::checkFailed, q, [this] {
            QMessageBox::information(q, MainWindow::tr("Check for Updates"),
                                     MainWindow::tr("%1 could not find out whether a newer version is out. Try "
                                                    "again later.")
                                         .arg(QStringLiteral(MP_APP_NAME)));
        });
        QObject::connect(updateBar, &UpdateBar::skipRequested, updates, &UpdateChecks::skip);
    }

    void showAbout()
    {
        QMessageBox::about(q, MainWindow::tr("About %1").arg(QStringLiteral(MP_APP_NAME)),
                           MainWindow::tr("<h3>%1 %2</h3><p>%3</p><p><a href=\"%4\">%4</a></p>"
                                          "<p>Released under the MIT License.</p><p>Qt %5</p>")
                               .arg(QStringLiteral(MP_APP_NAME), QStringLiteral(MP_VERSION),
                                    QStringLiteral(MP_DESCRIPTION), QStringLiteral(MP_HOMEPAGE),
                                    QString::fromLatin1(qVersion())));
    }

    // Chooses a folder. One that is already a workspace opens; any other is
    // made a workspace after asking for its name.
    void promptNewWorkspace()
    {
        const QString start = isSample(workspace) ? QString() : workspace;
        const QString folder = chooseFolder(MainWindow::tr("New Workspace: choose its folder"), start);
        if (folder.isEmpty())
            return;
        if (store::isWorkspace(folder))
            q->openWorkspace(folder);
        else
            promptCreate(folder);
    }

    // Adapted from mirante-core src/ui/MainWindow.cpp, promptCreate(). Asks
    // for a name, then makes the folder a workspace and opens it.
    void promptCreate(const QString &folder)
    {
        const QString name = askName(MainWindow::tr("New Workspace"), QDir(folder).dirName()).trimmed();
        if (!name.isEmpty())
            createWorkspace(folder, name);
    }

    // Adapted from mirante-core src/ui/MainWindow.cpp,
    // MainWindow::createWorkspace(), without the root dashboard. When the
    // folder cannot be made a workspace, the warning bar says why.
    bool createWorkspace(const QString &folder, const QString &name)
    {
        QString error;
        if (!store::createWorkspace(folder, name, &error)) {
            refuse(MainWindow::tr("The folder %1 cannot be made a workspace: %2.")
                       .arg(QDir::toNativeSeparators(folder), error));
            return false;
        }
        // When the user does not leave the open workspace, the folder is
        // left as it was, so a later New Workspace… asks again and adds the
        // group below.
        if (!q->openWorkspace(folder)) {
            QFile::remove(QDir(folder).filePath(store::workspaceFileName()));
            return false;
        }
        // A new workspace starts with one group, "Default", so the first
        // project has somewhere to go.
        if (model.groups().empty() && !store.isReadOnly()) {
            Group group = edits::newGroup(MainWindow::tr("Default"));
            group.order = 0;
            group.colour = groupcolours::palette().first();
            model.setGroup(group);
        }
        return true;
    }

    // The files the store could not read or write: how many, and the first
    // of them.
    QString problemsText() const
    {
        const std::vector<LoadProblem> problems = store.problems();
        if (problems.empty())
            return {};
        const LoadProblem &first = problems.front();
        if (problems.size() == 1)
            return MainWindow::tr("1 file could not be read or saved. %1: %2").arg(first.file, first.message);
        return MainWindow::tr("%1 files could not be read or saved. The first is %2: %3")
            .arg(QString::number(problems.size()), first.file, first.message);
    }

    // The warning bar: the refusal of the last folder, if any, then the
    // store's problems. Hidden when there are neither.
    void updateWarning()
    {
        QStringList lines;
        if (!refusal.isEmpty())
            lines << refusal;
        const QString problems = problemsText();
        if (!problems.isEmpty())
            lines << problems;
        warningLabel->setText(lines.join(QLatin1Char('\n')));
        warningBar->setVisible(!lines.isEmpty());
    }

    void refuse(const QString &text)
    {
        refusal = text;
        updateWarning();
    }

    QString workspaceName() const
    {
        if (!model.workspace().name.isEmpty())
            return model.workspace().name;
        return workspace.isEmpty() ? QString() : QDir(workspace).dirName();
    }

    // The sample is read-only: its changes stay in memory, and the title
    // says so.
    void updateTitle()
    {
        const QString name = workspaceName();
        const QString app = q->shownAppName();
        if (name.isEmpty())
            q->setWindowTitle(app);
        else if (!workspace.isEmpty() && store.isReadOnly())
            q->setWindowTitle(MainWindow::tr("%1 (read-only) - %2").arg(name, app));
        else
            q->setWindowTitle(MainWindow::tr("%1 - %2").arg(name, app));
    }

    // Shows or hides the sidebar, as in Mirante. While it is hidden, the
    // toolbar's Sidebar button brings it back.
    void showSidebar(bool show)
    {
        const bool shown = sidebar->isVisibleTo(q);
        if (!show && shown) {
            shownSplitterState = splitter->saveState();
            shownSidebarWidth = splitter->sizes().value(0);
        }
        if (showSidebarAction)
            showSidebarAction->setChecked(show);
        if (toolBar)
            toolBar->setSidebarShown(show);
        sidebar->setVisible(show);
        // The splitter does not keep the width of a sidebar hidden before
        // the window was first laid out, so it is given back here.
        if (show && !shown && shownSidebarWidth > 0) {
            const QList<int> sizes = splitter->sizes();
            const int total = sizes.value(0) + sizes.value(1);
            if (total > shownSidebarWidth)
                splitter->setSizes({shownSidebarWidth, total - shownSidebarWidth});
        }
    }

    // The splitter's state to keep: while the sidebar is hidden, the state
    // from before, with its width.
    QByteArray splitterState() const
    {
        return sidebar->isVisibleTo(q) || shownSplitterState.isEmpty() ? splitter->saveState() : shownSplitterState;
    }

    void saveSidebarState()
    {
        if (!workspace.isEmpty())
            settings.setSidebarState(workspace, sidebar->state());
    }

    void applySidebarState()
    {
        const SidebarState state = settings.sidebarState(workspace);
        sidebar->setState(state);
        sidebar->setShowClosedTasks(state.showClosedTasks);
        const QSignalBlocker blocker(showClosedAction);
        showClosedAction->setChecked(sidebar->showClosedTasks());
    }
};

MainWindow::MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
                       WebServices web, QWidget *parent)
    : QMainWindow(parent), d(std::make_unique<Private>(this, model, store, settings, kinds))
{
    d->web = web;
    d->freezer = new PageFreezer(this);
    setWindowTitle(QStringLiteral(MP_APP_NAME));
    resize(1280, 800);
    setMinimumSize(720, 480);

    d->itemIcons = new ItemIcons(model, kinds, web.icons, this);
    d->recentlyOpened = new RecentlyOpened(settings, this);
    d->tabHistory = new TabHistory(this);
    d->itemIcons->setPageIconsShown(settings.pageIcons());
    d->groupFilter = new GroupFilter(model, this);
    d->sidebar = new Sidebar(model, kinds);
    d->sidebar->model()->setItemIcons(d->itemIcons);
    d->sidebar->model()->setGroupFilter(d->groupFilter);
    d->splitter = new QSplitter(Qt::Horizontal, this);
    d->splitter->setChildrenCollapsible(false);
    d->splitter->addWidget(d->sidebar);
    QWidget *content = d->buildContent();
    d->splitter->addWidget(content);
    d->splitter->setStretchFactor(0, 0);
    d->splitter->setStretchFactor(1, 1);
    d->splitter->setSizes({260, 1020});
    setCentralWidget(d->splitter);
    // A child made after the views, so it is deleted after the TrashView
    // that holds it.
    d->actions = new EntityActions(model, settings, kinds, this);
    d->actions->setParent(this);
    d->actions->setStore(&store);
    d->actions->setBrowserOpener(web.opener);
    d->actions->setItemIcons(d->itemIcons);
    d->actions->setGroupFilter(d->groupFilter);
    // An item's page view, in its focus tab group or its open tab group,
    // for Reload and Back to Saved in the sidebar.
    d->actions->setItemViews([this](const QString &itemId) { return d->area->itemView(itemId); });
    d->services =
        std::make_unique<PageServices>(PageServices{model, kinds, *d->actions, settings, web, d->itemIcons});
    d->addArea(content);
    d->buildToolBar();
    d->actions->setSavePending([this] { d->savePendingEdits(); });
    if (web.pool)
        web.pool->setLimit(settings.hiddenPageLimit());
    if (web.unloader)
        web.unloader->setDelay(settings.unloadHiddenAfter() * 60 * 1000);
    if (web.profiles) {
        web.profiles->setAskWhereToSave(settings.askWhereToSave());
        web.profiles->setDownloadFolder(settings.downloadFolder());
    }
    d->confirm = [this](const QString &question) {
        return QMessageBox::question(this, QGuiApplication::applicationDisplayName(), question) == QMessageBox::Yes;
    };
    d->chooseFolder = [this](const QString &title, const QString &start) {
        return QFileDialog::getExistingDirectory(this, title, start);
    };
    d->openFolder = [](const QString &folder) { QDesktopServices::openUrl(QUrl::fromLocalFile(folder)); };
    d->askName = [this](const QString &title, const QString &name) {
        bool ok = false;
        const QString answer = QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, name, &ok);
        return ok ? answer : QString();
    };

    // The window's place and size for these monitors, and the sidebar's
    // width, from the last session on this computer.
    d->restorePlace(true);
    const QByteArray splitterState = settings.splitterState();
    if (!splitterState.isEmpty())
        d->splitter->restoreState(splitterState);
    if (!settings.sidebarShown()) {
        d->showSidebar(false);
        // The splitter is not laid out yet, so its sizes are not the saved ones.
        d->shownSidebarWidth = splitterFirstSize(splitterState);
    }

    d->buildMenus();
    d->applyWindowColour();
    d->followDownloads();

    // Keys that open items, in every window, after the window's own keys,
    // which they leave alone. See docs/ui.md#item-shortcuts.
    d->actions->setAppKeys([this](const QKeySequence &keys) { return d->appKeyUser(keys); });
    d->itemKeys = new ItemShortcutKeys(model, this);
    d->itemKeys->setAppUses([this](const QKeySequence &keys) { return !d->appKeyUser(keys).isEmpty(); });
    connect(d->itemKeys, &ItemShortcutKeys::openRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) {
                bringToFront();
                openTabGroup(tabGroupId, itemId);
                d->sidebar->reveal(itemId);
            });

    connect(d->sidebar, &Sidebar::tabGroupOpenRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) { openTabGroup(tabGroupId, itemId); });
    connect(d->sidebar, &Sidebar::focusGroupOpenRequested, this,
            [this](const QString &focusGroupId, const QString &itemId) { openFocusGroup(focusGroupId, itemId); });
    connect(d->sidebar, &Sidebar::inboxOpenRequested, this, &MainWindow::openInbox);
    connect(d->sidebar, &Sidebar::trashOpenRequested, this, &MainWindow::openTrash);
    connect(d->sidebar, &Sidebar::favoritesOpenRequested, this, &MainWindow::openFavorites);
    connect(d->sidebar, &Sidebar::recentOpenRequested, this, &MainWindow::openRecent);
    connect(d->sidebar, &Sidebar::hideRequested, this, [this] { d->showSidebar(false); });
    connect(d->sidebar, &Sidebar::pageFocusRequested, this, [this] { d->focusPage(); });

    // The sidebar's menus, keys and drops go to the EntityActions.
    EntityActions *actions = d->actions;
    d->sidebar->setMenuFiller([actions](QMenu *menu, SidebarModel::Kind kind, const QStringList &ids) {
        actions->fillRowsMenu(menu, kind, ids);
    });
    d->sidebar->setAddMenuFiller([actions](QMenu *menu, SidebarModel::Kind kind, const QString &id) {
        actions->fillAddMenu(menu, kind, id);
    });
    connect(d->sidebar, &Sidebar::removeRequested, actions, &EntityActions::removeRows);
    connect(d->sidebar, &Sidebar::editRequested, actions, &EntityActions::editRow);
    connect(d->sidebar, &Sidebar::moveRequested, actions, &EntityActions::moveRow);
    connect(d->sidebar, &Sidebar::tasksDoneRequested, actions, [actions](const QStringList &ids, bool done) {
        for (const QString &id : ids)
            actions->setState(id, done ? TaskState::Done : TaskState::Active);
    });
    connect(d->sidebar->model(), &SidebarModel::moveRequested, actions, &EntityActions::moveRow);
    connect(d->sidebar->model(), &SidebarModel::fileRequested, actions, &EntityActions::fileEntries);
    // Focus tab groups: FocusItem rows' menus and Delete name their focus
    // tab group, and drops add references. See docs/ui.md#focus.
    d->sidebar->setFocusMenuFiller([actions](QMenu *menu, SidebarModel::Kind kind, const QStringList &ids,
                                             const QString &focusGroupId) {
        actions->fillRowsMenu(menu, kind, ids, focusGroupId);
    });
    connect(d->sidebar, &Sidebar::removeFromFocusRequested, actions, &EntityActions::removeFromFocus);
    connect(d->sidebar->model(), &SidebarModel::addToFocusRequested, actions,
            [actions](const QStringList &itemIds, const QString &focusGroupId, const QString &beforeId) {
                actions->addToFocus(focusGroupId, itemIds, beforeId);
            });
    connect(actions, &EntityActions::revealRequested, d->sidebar, &Sidebar::reveal);

    // What the EntityActions ask of the window.
    // A group made while one group is shown is shown instead, so its row
    // can be seen.
    connect(actions, &EntityActions::created, this, [this](SidebarModel::Kind kind, const QString &id) {
        if (kind == SidebarModel::Kind::Group && !d->groupFilter->isAll())
            chooseGroupFilter(id);
        d->sidebar->reveal(id);
    });
    // What the filter hides does not stay shown.
    connect(d->groupFilter, &GroupFilter::changed, this, [this] { d->hideFiltered(); });
    // Nor what moves out of the chosen group: a project moved to another
    // group, a task moved to a project of another group, or a focus tab
    // group given another group, here or on another computer.
    connect(&model, &Model::projectChanged, this, [this] { d->hideFiltered(); });
    connect(&model, &Model::taskChanged, this, [this] { d->hideFiltered(); });
    connect(&model, &Model::focusGroupChanged, this, [this] { d->hideFiltered(); });
    connect(actions, &EntityActions::openTabGroupRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) { openTabGroup(tabGroupId, itemId); });
    connect(actions, &EntityActions::openFocusGroupRequested, this,
            [this](const QString &focusGroupId, const QString &itemId) { openFocusGroup(focusGroupId, itemId); });
    connect(actions, &EntityActions::openInboxRequested, this, &MainWindow::openInbox);
    connect(actions, &EntityActions::openInboxEntryRequested, this, [this](const QString &entryId) {
        openInbox();
        if (auto *inbox = qobject_cast<InboxView *>(d->area->view(kInboxId)))
            inbox->setSelectedIds({entryId});
    });
    connect(actions, &EntityActions::openFavoritesRequested, this, &MainWindow::openFavorites);
    connect(actions, &EntityActions::openRecentRequested, this, &MainWindow::openRecent);
    connect(actions, &EntityActions::openTrashRequested, this, &MainWindow::openTrash);
    connect(actions, &EntityActions::collapseOtherTasksRequested, d->sidebar, &Sidebar::collapseOtherTasks);
    connect(actions, &EntityActions::tabGroupsExpansionRequested, d->sidebar, &Sidebar::setTabGroupsExpanded);
    connect(actions, &EntityActions::childrenExpansionRequested, d->sidebar, &Sidebar::setChildrenExpanded);
    connect(actions, &EntityActions::undoOffered, d->undoBar, &UndoBar::showMessage);
    connect(d->undoBar, &UndoBar::undoRequested, actions, &EntityActions::undo);

    // A quit from outside the window, such as from the Dock or at logout,
    // saves before Qt closes the windows. At the end of the session the
    // state is saved too, in case the app is not asked to quit.
    qApp->installEventFilter(new QuitWatcher([this] { return d->prepareToQuit(); }, this));
#ifndef QT_NO_SESSIONMANAGER
    connect(qApp, &QGuiApplication::commitDataRequest, this, [this](QSessionManager &) {
        // Also while hidden to the tray; a closed window saved already.
        if (d->closed || d->quitting)
            return;
        d->savePendingEdits();
        d->store.flush();
        d->saveSidebarState();
        d->saveOpenTabs();
    });
#endif

    d->resumeTimer.setSingleShot(true);
    connect(&d->resumeTimer, &QTimer::timeout, this, [this] { d->web.unloader->setHidden(false); });

    // Hide on macOS hides every window without minimising it.
    connect(qApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) { d->setAppHidden(state == Qt::ApplicationHidden); });

    connect(&store, &Store::problemsChanged, this, [this] { d->updateWarning(); });
    connect(&model, &Model::modelReset, this, [this] { d->updateTitle(); });
    connect(&model, &Model::workspaceChanged, this, [this] {
        d->updateTitle();
        d->updateWorkspacePlugins();
    });
    connect(&model, &Model::modelReset, this, [this] { d->updateWorkspacePlugins(); });
}

MainWindow::~MainWindow()
{
    // The server outlives the window, and with it the filter.
    if (d->extensionServer)
        d->extensionServer->handler().setGroupFilter(nullptr);
    d->deleteViews();
}

bool MainWindow::openWorkspace(const QString &path)
{
    // The path of workspace.mirantepages stands for its folder.
    const QFileInfo info(path);
    const QString folder = info.isFile() ? info.absolutePath() : path;
    if (folder.isEmpty() || !QDir(folder).exists()) {
        d->settings.removeRecentWorkspace(folder);
        d->refuse(tr("The workspace folder %1 does not exist.").arg(QDir::toNativeSeparators(folder)));
        return false;
    }
    const QString absolute = isSample(folder) ? folder : QDir(folder).absolutePath();

    // The sidebar state and the shown view of the workspace being left, and its
    // pending changes, with the views' last edits.
    d->saveSidebarState();
    d->saveOpenTabs();
    d->savePendingEdits();
    d->store.flush();
    // Writes that keep failing are lost once the store leaves the folder.
    if (d->store.hasUnsavedChanges()
        && !d->confirm(tr("Some changes could not be saved. Open the other workspace anyway?")))
        return false;
    // A refused folder leaves the model and the open tabs as they are. While
    // the model changes under the open views, and until the next workspace's
    // tabs are restored, nothing is saved: the saved state of the workspace
    // left must not take the new model's changes.
    d->holdSaving = true;
    const LoadResult result = d->store.open(absolute);
    if (!result.opened) {
        d->holdSaving = false;
        d->refuse(result.error);
        return false;
    }
    // The views close after what is shown was saved. The next workspace
    // brings back its own.
    d->area->closeAll();
    d->workspace = absolute;
    d->actions->setWorkspaceDir(absolute);
    d->recentlyOpened->setWorkspace(absolute);
    d->lastShown = {};
    d->itemIcons->images().setWorkspace(absolute);
    // A removal in the workspace left cannot be undone here.
    d->undoBar->hide();
    d->newGroupAction->setEnabled(true);
    d->findDuplicatesAction->setEnabled(true);
    // Duplicate Pages lists the copies of one workspace only.
    if (d->duplicatesDialog)
        d->duplicatesDialog->close();
    d->manageProfilesAction->setEnabled(true);
    d->showFolderAction->setEnabled(!isSample(absolute));
    if (isSample(absolute)) {
        // The next start opens the sample again, which is not a recent folder.
        d->settings.setLastWorkspace(QString());
    } else {
        d->settings.setLastWorkspace(absolute);
        d->settings.addRecentWorkspace(absolute);
    }
    d->applySidebarState();
    d->refusal.clear();
    d->updateWarning();
    d->updateTitle();
    // Each workspace keeps its own web logins, chosen before any page asks
    // for a profile.
    if (d->web.profiles)
        d->web.profiles->setWorkspace(d->model.workspace().id);
    // Plugin secrets are kept per workspace; a page reads the id when it
    // loads.
    if (d->pluginSecrets)
        d->pluginSecrets->setWorkspace(d->model.workspace().id);
    // The plugins learn the workspace's list and folders before any plugin
    // tab loads.
    d->updateKnownWorkspaces();
    d->updateWorkspacePlugins();
    d->pluginNoticeBar->hide();
    d->pluginNoticePending = true;
    d->showPluginNoticeWhenRead();
    // The focus tab groups load their pages, hidden, once the profiles are
    // the workspace's (decision 0056).
    d->area->openAllFocusGroups();
    // The workspace's group filter, before what was shown, which it may hide.
    d->groupFilter->setGroupId(d->settings.groupFilter(absolute));
    d->restoreOpenTabs();
    d->hideFiltered();
    return true;
}

void MainWindow::openSampleWorkspace() { openWorkspace(sampleWorkspace); }

void MainWindow::openStartWorkspace(const QString &requested)
{
    const QString last = d->settings.lastWorkspace();
    QString start = requested;
    if (start.isEmpty() && !last.isEmpty() && store::isWorkspace(last))
        start = last;
    if (start.isEmpty()) {
        openSampleWorkspace();
        return;
    }
    if (openWorkspace(start))
        return;
    // Opening the sample replaces the warning, so the refusal is shown again,
    // before any problems of the sample. The sample stands in for this start
    // only: the last workspace stays as it was.
    const QString refusal = d->refusal;
    openSampleWorkspace();
    d->refuse(refusal);
    d->settings.setLastWorkspace(last);
}

QString MainWindow::workspace() const { return d->workspace; }

void MainWindow::openTabGroup(const QString &tabGroupId, const QString &itemId)
{
    // A tab group of a task in the trash does not open.
    if (!d->canOpen(tabGroupId))
        return;
    d->widenFilterFor(tabGroupId);
    d->area->openTabGroup(tabGroupId, itemId);
}

void MainWindow::openFocusGroup(const QString &focusGroupId, const QString &itemId)
{
    d->widenFilterFor(focusGroupId);
    d->area->openFocusGroup(focusGroupId, itemId);
}

void MainWindow::addOpenedPages(const QList<QUrl> &urls)
{
    bringToFront();
    const QStringList added = d->actions->addPagesTo(urls);
    if (added.isEmpty())
        return;
    if (const TabGroup *tabGroup = d->model.tabGroupOfItem(added.first())) {
        openTabGroup(tabGroup->id, added.first());
        d->sidebar->reveal(added.first());
        return;
    }
    // Added to the Inbox: its list shows, with the new entries selected.
    QStringList entryIds;
    for (const InboxEntry *entry : d->model.inboxEntries()) {
        if (added.contains(entry->item.id))
            entryIds << entry->id;
    }
    openInbox();
    if (auto *inbox = qobject_cast<InboxView *>(d->area->view(kInboxId)))
        inbox->setSelectedIds(entryIds);
}

void MainWindow::openInbox()
{
    if (d->area->view(kInboxId)) {
        d->area->setCurrentTab(kInboxId);
        return;
    }
    auto *inbox = new InboxView(d->model, d->kinds);
    inbox->setPageServices(d->services.get());
    inbox->setGroupFilter(d->groupFilter);
    connect(inbox, &InboxView::moveRequested, d->actions, &EntityActions::fileEntriesTo);
    connect(inbox, &InboxView::newTabGroupRequested, d->actions,
            [this](const QStringList &entryIds) { d->actions->newTabGroupFromEntries(entryIds); });
    connect(inbox, &InboxView::removeRequested, d->actions, &EntityActions::removeEntries);
    d->area->addTab(kInboxId, inbox, lineIcon(QStringLiteral("inbox")), tr("Inbox"));
}

// The trash shows in the page area, like the Inbox. See decision 0025.
void MainWindow::openTrash()
{
    if (d->area->view(kTrashId)) {
        d->area->setCurrentTab(kTrashId);
        return;
    }
    auto *trash = new TrashView(d->model, *d->actions);
    trash->setGroupFilter(d->groupFilter);
    d->area->addTab(kTrashId, trash, lineIcon(QStringLiteral("trash")), tr("Trash"));
}

// Favorites show in the page area, like the Trash. An item opens in its tab
// group, and its row is selected in the sidebar, with its parents expanded,
// as the switcher does.
void MainWindow::openFavorites()
{
    if (d->area->view(kFavoritesId)) {
        d->area->setCurrentTab(kFavoritesId);
        return;
    }
    auto *favorites = new FavoritesView(d->model, d->kinds, *d->actions);
    favorites->setItemIcons(d->itemIcons);
    favorites->setGroupFilter(d->groupFilter);
    connect(favorites, &FavoritesView::openRequested, this, [this](const QString &tabGroupId, const QString &itemId) {
        openTabGroup(tabGroupId, itemId);
        d->sidebar->reveal(itemId);
    });
    connect(favorites, &FavoritesView::revealRequested, d->sidebar, &Sidebar::reveal);
    d->area->addTab(kFavoritesId, favorites, lineIcon(QStringLiteral("star")), tr("Favorites"));
}

// Recent shows in the page area, like Favorites, at its Changed tab. An item
// opens in its tab group, and its row is selected in the sidebar.
void MainWindow::openRecent()
{
    if (d->area->view(kRecentId)) {
        d->area->setCurrentTab(kRecentId);
        return;
    }
    auto *recent = new RecentView(d->model, d->kinds, *d->actions, *d->recentlyOpened);
    recent->setItemIcons(d->itemIcons);
    recent->setGroupFilter(d->groupFilter);
    connect(recent, &RecentView::openRequested, this, [this](const QString &tabGroupId, const QString &itemId) {
        openTabGroup(tabGroupId, itemId);
        d->sidebar->reveal(itemId);
    });
    connect(recent, &RecentView::revealRequested, d->sidebar, &Sidebar::reveal);
    d->area->addTab(kRecentId, recent, lineIcon(QStringLiteral("recent")), tr("Recent"));
}

void MainWindow::goBack() { d->moveInHistory(true); }

void MainWindow::goForward() { d->moveInHistory(false); }

void MainWindow::switchToLastTab() { d->switchToLastTab(); }

TabHistory *MainWindow::tabHistory() const { return d->tabHistory; }

// Closing drops the view. Nothing in the workspace changes.
void MainWindow::closeTab(const QString &id) { d->area->closeTab(id); }

QStringList MainWindow::openTabs() const { return d->area->openTabs(); }

QString MainWindow::currentTab() const { return d->area->currentTab(); }

Sidebar *MainWindow::sidebar() const { return d->sidebar; }

Breadcrumb *MainWindow::breadcrumb() const { return d->area->breadcrumb(); }

EntityActions *MainWindow::entityActions() const { return d->actions; }

GroupFilter *MainWindow::groupFilter() const { return d->groupFilter; }

void MainWindow::chooseGroupFilter(const QString &groupId)
{
    d->groupFilter->setGroupId(groupId);
    d->settings.setGroupFilter(d->workspace, d->groupFilter->groupId());
}

TabArea *MainWindow::tabArea() const { return d->area; }

TabGroupView *MainWindow::tabGroupView(const QString &tabGroupId) const
{
    return d->area->tabGroupView(tabGroupId);
}

QString MainWindow::warningText() const { return d->warningBar->isHidden() ? QString() : d->warningLabel->text(); }

void MainWindow::setConfirm(std::function<bool(const QString &question)> confirm) { d->confirm = std::move(confirm); }

void MainWindow::setChooseFolder(std::function<QString(const QString &title, const QString &start)> choose)
{
    d->chooseFolder = std::move(choose);
}

void MainWindow::setAskName(std::function<QString(const QString &title, const QString &name)> ask)
{
    d->askName = std::move(ask);
}

void MainWindow::setFolderOpener(std::function<void(const QString &folder)> opener)
{
    d->openFolder = std::move(opener);
}

void MainWindow::setExtension(ExtensionServer *server, platform::HostRegistration *registration)
{
    if (d->extensionServer) {
        disconnect(d->extensionServer, nullptr, this, nullptr);
        d->extensionServer->handler().setGroupFilter(nullptr);
    }
    d->extensionServer = server;
    d->hostRegistration = registration;
    if (!server)
        return;
    // The extension lists, and adds to, only what the filter shows.
    server->handler().setGroupFilter(d->groupFilter);
    // openInApp from the extension: the tab group shows, at the item when
    // one is given, or the Inbox with the entry selected, and the window
    // comes to the front.
    connect(server, &ExtensionServer::openInAppRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) {
                openTabGroup(tabGroupId, itemId);
                if (!itemId.isEmpty())
                    d->sidebar->reveal(itemId);
                bringToFront();
            });
    // Pages the extension saved in a tab group: the first one's row shows
    // in the sidebar, selected, with its parents expanded. Nothing opens.
    connect(server, &ExtensionServer::itemsAdded, this, [this](const QString &, const QStringList &itemIds) {
        d->sidebar->reveal(itemIds.constFirst());
    });
    connect(server, &ExtensionServer::openInboxRequested, this, [this](const QString &entryId) {
        openInbox();
        if (auto *inbox = qobject_cast<InboxView *>(d->area->view(kInboxId)); inbox && !entryId.isEmpty())
            inbox->setSelectedIds({entryId});
        bringToFront();
    });
}

void MainWindow::setPlugins(PluginLibrary *library, PluginSecrets *secrets, PluginAccounts *accounts)
{
    Q_ASSERT(!d->plugins);
    d->plugins = library;
    d->pluginSecrets = secrets;
    d->pluginAccounts = accounts;
    if (secrets && !d->workspace.isEmpty())
        secrets->setWorkspace(d->model.workspace().id);
    d->actions->setPluginLibrary(library);
    d->itemIcons->setPluginLibrary(library);
    if (!library)
        return;
    connect(library, &PluginLibrary::used, d->actions, &EntityActions::raiseWorkspacePlugin);
    d->pluginsWereOn = library->isEnabled();
    d->pluginsAction->setVisible(true);
    d->pluginsAction->setEnabled(library->isEnabled());
    connect(library, &PluginLibrary::changed, this, [this] {
        const bool on = d->plugins->isEnabled();
        d->pluginsAction->setEnabled(on);
        if (on && !d->pluginsWereOn && !d->workspace.isEmpty())
            d->pluginNoticePending = true;
        d->pluginsWereOn = on;
        d->showPluginNoticeWhenRead();
    });
    d->updateKnownWorkspaces();
    d->updateWorkspacePlugins();
    d->showPluginNoticeWhenRead();
}

void MainWindow::showPluginSettings() { d->showSettings(true); }

void MainWindow::showPlugins()
{
    if (!d->plugins || !d->plugins->isEnabled())
        return;
    if (!d->pluginsDialog) {
        d->pluginsDialog = new PluginsDialog(*d->plugins, d->pluginSecrets, d->actions,
                                             [this](const QUrl &url) { openUntrustedUrl(url); }, this);
        d->pluginsDialog->setAccounts(d->pluginAccounts);
        d->pluginsDialog->setAttribute(Qt::WA_DeleteOnClose);
    }
    d->pluginsDialog->show();
    d->pluginsDialog->raise();
    d->pluginsDialog->activateWindow();
}

// Not run with exec(): the call came from a page, whose bridge may go while
// the dialog is open.
bool MainWindow::requestAccount(const AccountRequest &request, std::function<void(bool)> done)
{
    if (!d->pluginAccounts || d->accountDialog || QApplication::activeModalWidget())
        return false;
    d->accountDialog = new AccountDialog(*d->pluginAccounts, request, this);
    d->accountDialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(d->accountDialog, &QDialog::finished, this,
            [done = std::move(done)](int result) { done(result == QDialog::Accepted); });
    d->accountDialog->open();
    return true;
}

// One Duplicate Pages window, which does not block this one; a second use
// brings it to the front. See docs/ui.md#duplicate-pages.
void MainWindow::showDuplicates()
{
    if (!d->duplicatesDialog) {
        d->duplicatesDialog = new DuplicatesDialog(d->model, d->kinds, *d->actions, this);
        d->duplicatesDialog->setAttribute(Qt::WA_DeleteOnClose);
        d->duplicatesDialog->setItemIcons(d->itemIcons);
        d->duplicatesDialog->setGroupFilter(d->groupFilter);
        connect(d->duplicatesDialog, &DuplicatesDialog::openRequested, this,
                [this](const QString &tabGroupId, const QString &itemId) {
                    openTabGroup(tabGroupId, itemId);
                    d->sidebar->reveal(itemId);
                });
        connect(d->duplicatesDialog, &DuplicatesDialog::openInboxRequested, this, [this](const QString &entryId) {
            openInbox();
            if (auto *inbox = qobject_cast<InboxView *>(d->area->view(kInboxId)))
                inbox->setSelectedIds({entryId});
        });
    }
    d->duplicatesDialog->show();
    d->duplicatesDialog->raise();
    d->duplicatesDialog->activateWindow();
}

void MainWindow::showDownloads()
{
    if (!d->web.downloads)
        return;
    if (!d->downloadsWindow) {
        d->downloadsWindow = new DownloadsWindow(*d->web.downloads, this);
        // Open Downloads Folder opens the folder that Settings chose.
        if (ProfileManager *profiles = d->web.profiles)
            d->downloadsWindow->setFolderSource([profiles] { return profiles->downloadFolder(); });
        // Centred on the main window at first.
        d->downloadsWindow->move(geometry().center() - d->downloadsWindow->rect().center());
    }
    if (d->downloadsWindow->isMinimized())
        d->downloadsWindow->showNormal();
    d->downloadsWindow->show();
    d->downloadsWindow->raise();
    d->downloadsWindow->activateWindow();
}

void MainWindow::openUntrustedUrl(const QUrl &url)
{
    if (url.scheme() != QStringLiteral("https") || url.host().isEmpty())
        return;
    // The host as it is sent, in ASCII, so a name made of look-alike
    // letters shows as what it is.
    const QString question = tr("Open %1 in the browser?").arg(url.host(QUrl::EncodeUnicode));
    if (!d->confirm(question))
        return;
    if (d->web.opener)
        d->web.opener->open({url});
    else
        QDesktopServices::openUrl(url);
}

void MainWindow::setUpdateChecks(UpdateChecks *updates)
{
    Q_ASSERT(!d->updates);
    d->updates = updates;
    if (!updates)
        return;
    d->checkForUpdatesAction->setEnabled(true);
    d->connectUpdates();
}

void MainWindow::bringToFront()
{
    // Windows hidden to the tray come back on the current desktop.
    QList<QWidget *> hidden;
    if (!isVisible())
        hidden << this;
    for (const Private::HiddenWindow &other : std::as_const(d->hiddenWithWindow)) {
        if (other.window)
            hidden << other.window.data();
    }
    platform::showOnActiveSpace(hidden);
    // On macOS a window left open on another desktop comes to this one.
    platform::bringToActiveSpace(this);
    d->logPlace(QStringLiteral("bringing to the front"));
    if (d->inTray && Private::currentSetup() != d->placementSetup) {
        // The monitors changed while the window was hidden: it goes where it
        // was saved for these.
        d->trayPlace.reset();
        d->restorePlace(false);
    } else if (d->inTray && d->trayPlace) {
        const QRect before = geometry();
        Private::returnToPlace(this, *std::exchange(d->trayPlace, std::nullopt));
        if (geometry() != before)
            d->logPlace(QStringLiteral("returned to the place it was hidden at"));
    }
    d->setInTray(false);
    Private::raiseWindow(this);
    // On Windows the window, with its dialogs, comes to the current virtual
    // desktop.
    platform::moveToCurrentDesktop(this);
    if (d->placeLog) {
        d->logPlace(QStringLiteral("brought to the front"));
        d->broughtToFront.start();
        QTimer::singleShot(2000, this, [this] { d->logPlace(QStringLiteral("2 s after it was brought to the front")); });
    }
    if (QWidget *modal = QApplication::activeModalWidget()) {
        modal->raise();
        modal->activateWindow();
    }
}

void MainWindow::setOwnWebDataFolder(const QString &folder)
{
    d->ownWebDataFolder = folder;
    d->updateTitle();
    if (d->tray)
        d->tray->setToolTip(shownAppName());
}

QString MainWindow::shownAppName() const
{
    if (d->ownWebDataFolder.isEmpty())
        return QStringLiteral(MP_APP_NAME);
    return tr("%1 (%2)").arg(QStringLiteral(MP_APP_NAME), QDir::toNativeSeparators(d->ownWebDataFolder));
}

void MainWindow::startTrayAndHotkey()
{
    // The system keeps one sign-in item for the app, which starts the usual
    // instance; one with its own web data folder leaves it alone.
    d->offersStartAtSignIn = platform::loginitem::isSupported() && d->ownWebDataFolder.isEmpty();
    d->hotkey = new platform::GlobalHotkey(this);
    connect(d->hotkey, &platform::GlobalHotkey::activated, this, &MainWindow::toggleVisible);
    d->registerHotkey();
    d->createTray();
}

void MainWindow::startHidden()
{
    d->startedHidden = true;
    d->trayPlace = Private::placeOf(this);
    d->logPlace(QStringLiteral("started hidden"));
    d->setInTray(true);
    if (d->tray)
        d->tray->setDockIconVisible(false);
}

void MainWindow::setTrayPresent(bool present)
{
    d->trayPresent = present;
    QApplication::setQuitOnLastWindowClosed(!present);
}

bool MainWindow::isInTray() const { return d->inTray; }

QString MainWindow::hotkeyError() const { return d->hotkeyError; }

void MainWindow::hideToTray()
{
    if (!d->trayPresent) {
        showMinimized();
        return;
    }
    // What a quit would save, in case the app ends while hidden.
    d->savePendingEdits();
    d->store.flush();
    d->trayPlace = Private::placeOf(this);
    d->logPlace(QStringLiteral("hiding to the tray"));
    d->savePlace();
    d->settings.setSplitterState(d->splitterState());
    d->settings.setSidebarShown(d->sidebar->isVisibleTo(this));
    d->saveSidebarState();
    d->saveOpenTabs();
    const QWidgetList windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows) {
        const Qt::WindowType type = window->windowType();
        if (window != this && window->isVisible() && (type == Qt::Window || type == Qt::Dialog)) {
            d->hiddenWithWindow << Private::HiddenWindow{window, Private::placeOf(window)};
            window->hide();
        }
    }
    hide();
    if (d->tray)
        d->tray->setDockIconVisible(false);
    d->setInTray(true);
}

void MainWindow::toggleVisible()
{
    // A modal dialog stays with its window, so it only comes to the front.
    if (isVisible() && !isMinimized() && platform::appIsInFront() && !QApplication::activeModalWidget())
        hideToTray();
    else
        bringToFront();
}

// The tray handles macOS's reopen event in place of AppKit, which would restore
// a minimised window itself.
bool MainWindow::reopen()
{
    if (isVisible() && !isMinimized())
        return false;
    bringToFront();
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // With a tray the app does not quit with its last window. A close hides
    // it to the tray when the user chose so, and quits it otherwise; the quit
    // saves, then closes this window again.
    if (d->trayPresent && !d->quitting) {
        event->ignore();
        if (d->settings.closeToTray())
            hideToTray();
        else
            QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
        return;
    }
    // Changes still waiting for the write delay are written now, and what is
    // shown, so it comes back at the next start. A quit saved all this before
    // any window closed.
    if (!d->quitting && !d->saveBeforeClosing()) {
        event->ignore();
        return;
    }
    d->holdSaving = d->quitting;
    d->closed = true;
    QMainWindow::closeEvent(event);
}

// A window shown while hidden to the tray, as by the extension, brings the
// app back from the tray.
void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    d->setInTray(false);
    d->applyWindowColour();
    d->logPlace(QStringLiteral("shown"));
}

// The window-place log records the moves the user does not make: those while
// the window is hidden, and those soon after it comes to the front.
void MainWindow::moveEvent(QMoveEvent *event)
{
    QMainWindow::moveEvent(event);
    if (d->placeLog && (!isVisible() || (d->broughtToFront.isValid() && d->broughtToFront.elapsed() < 5000)))
        d->logPlace(QStringLiteral("moved from (%1,%2)").arg(event->oldPos().x()).arg(event->oldPos().y()));
}

void MainWindow::setWindowPlaceLog(const QString &path)
{
    delete d->placeLog;
    d->placeLog = new WindowPlaceLog(path, this, 256 * 1024, this);
    d->logPlace(QStringLiteral("log started"));
}

// The breadcrumb follows the palette in its TabArea. Minimising the window
// freezes its pages, and restoring it thaws them.
void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange)
        d->updateFreezing();
    if (event->type() == QEvent::ApplicationPaletteChange && d->toolBar)
        d->applyWindowColour();
}

} // namespace mirantepages
