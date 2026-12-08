// Adapted from mirante-core src/ui/MainWindow.cpp.
#include "ui/MainWindow.h"

#include "Version.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "core/Edits.h"
#include "core/GroupColours.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"
#include "platform/ActiveSpace.h"
#include "platform/Foreground.h"
#include "platform/GlobalHotkey.h"
#include "platform/LoginItem.h"
#include "platform/Shortcuts.h"
#include "platform/Tray.h"
#include "web/PageFreezer.h"
#include "web/ProfileManager.h"
#include "web/ViewPool.h"
#include "ui/ColourDot.h"
#include "ui/ConflictBar.h"
#include "ui/DetachedWindow.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/InboxView.h"
#include "ui/LineIcons.h"
#include "ui/ProfilesDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/Switcher.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/Tints.h"
#include "ui/TopTabBar.h"
#include "ui/TrashView.h"
#include "ui/UndoBar.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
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
#include <QSessionManager>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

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

// Sees a detached window's state changes, which minimise or restore it, and
// its Close event, before the window handles them.
class DetachedWatcher : public QObject {
public:
    DetachedWatcher(std::function<void(QWidget *)> onStateChange, std::function<void(QWidget *)> onClose,
                    QObject *parent)
        : QObject(parent), onStateChange(std::move(onStateChange)), onClose(std::move(onClose))
    {
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (auto *window = qobject_cast<QWidget *>(watched)) {
            if (event->type() == QEvent::WindowStateChange)
                onStateChange(window);
            else if (event->type() == QEvent::Close)
                onClose(window);
        }
        return false;
    }

private:
    std::function<void(QWidget *)> onStateChange;
    std::function<void(QWidget *)> onClose;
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

    EntityActions *actions = nullptr;
    WebServices web;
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
    TabArea *area = nullptr;
    // The detached windows, in the order made. Each is deleted with the
    // main window, before the services that its views use.
    QList<DetachedWindow *> detached;
    // Closed detached windows waiting for their deletion.
    QList<QPointer<DetachedWindow>> closing;
    // While tabs close and open for a workspace change, nothing is saved.
    bool holdSaving = false;
    // The app is quitting: everything was saved before any window closed,
    // and the windows close in no fixed order without saving again.
    bool quitting = false;
    QAction *showClosedAction = nullptr;
    QAction *showSidebarAction = nullptr;
    QToolButton *showSidebarButton = nullptr;   // before the top tabs while the sidebar is hidden
    // The splitter's state from before the sidebar was hidden, so the
    // sidebar's width is kept while it is hidden.
    QByteArray shownSplitterState;
    int shownSidebarWidth = 0;
    QAction *newGroupAction = nullptr;
    QAction *manageProfilesAction = nullptr;
    QAction *goToAction = nullptr;
    // The Ctrl+K switcher, made at its first use. It moves into the window
    // it shows over, and back to the main window before a detached window
    // that holds it closes.
    QPointer<Switcher> switcher;

    // Freezes the pages of hidden windows: minimised ones, and every window
    // while the app is hidden. See decision 0029.
    PageFreezer *freezer = nullptr;
    DetachedWatcher *detachedWatcher = nullptr;
    bool appHidden = false;

    // The tray and the global hotkey, which main() starts and tests do not.
    // See docs/ui.md#tray-and-global-hotkey.
    platform::GlobalHotkey *hotkey = nullptr;
    platform::Tray *tray = nullptr;
    // Why the hotkey could not be registered, for Settings…; empty if it was.
    QString hotkeyError;
    // A tray exists, so the app does not quit with its last window.
    bool trayPresent = false;
    // The app is hidden to the tray: its pages are frozen.
    bool inTray = false;
    // Started at sign-in, hidden until called.
    bool startedHidden = false;
    bool offersStartAtSignIn = false;
    int trayAttempts = 0;
    // The other windows hidden with the main window, shown again with it.
    QList<QPointer<QWidget>> hiddenWithWindow;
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
        return content;
    }

    void addArea(QWidget *content)
    {
        area = new TabArea(*services, true, content);
        area->setObjectName(QStringLiteral("tabArea"));
        // The button that brings back a hidden sidebar, before the tabs, as
        // in Mirante.
        showSidebarButton = new QToolButton;
        showSidebarButton->setObjectName(QStringLiteral("showSidebarButton"));
        showSidebarButton->setText(QStringLiteral("»"));
        showSidebarButton->setToolTip(MainWindow::tr("Show sidebar"));
        showSidebarButton->setAutoRaise(true);
        showSidebarButton->hide();
        area->setLeadingWidget(showSidebarButton);
        QObject::connect(showSidebarButton, &QToolButton::clicked, q, [this] { showSidebar(true); });
        static_cast<QVBoxLayout *>(content->layout())->addWidget(area, 1);
        connectArea(area);
    }

    // What every area asks of the main window.
    void connectArea(TabArea *tabArea)
    {
        QObject::connect(tabArea, &TabArea::tabsChanged, q, [this] { saveOpenTabs(); });
        QObject::connect(tabArea, &TabArea::detachRequested, q, [this](const QString &id) { q->detachTab(id); });
        QObject::connect(tabArea, &TabArea::moveToMainRequested, q, [this](const QString &id) { moveToMain(id); });
    }

    // The area that has the tab open, or nullptr.
    TabArea *areaOf(const QString &id) const
    {
        if (area->view(id))
            return area;
        for (DetachedWindow *window : detached) {
            if (window->tabArea()->view(id))
                return window->tabArea();
        }
        return nullptr;
    }

    QList<TabArea *> areas() const
    {
        QList<TabArea *> all{area};
        for (DetachedWindow *window : detached)
            all << window->tabArea();
        return all;
    }

    static void raiseWindow(QWidget *window)
    {
        if (window->isMinimized())
            window->showNormal();
        else
            window->show();
        window->raise();
        window->activateWindow();
    }

    DetachedWindow *makeDetached()
    {
        auto *window = new DetachedWindow(*services);
        detached.append(window);
        window->installEventFilter(detachedWatcher);
        connectArea(window->tabArea());
        QObject::connect(window, &DetachedWindow::closed, q, [this, window] { forget(window); });
        return window;
    }

    // A window is hidden while it is minimised, and every window while the
    // app is hidden. Its pages freeze while it is hidden, and thaw when it
    // shows again.
    void updateFreezing(QWidget *window)
    {
        if (appHidden || inTray || window->isMinimized())
            freezer->freeze(window);
        else
            freezer->thaw(window);
    }

    void updateFreezingAll()
    {
        updateFreezing(q);
        for (DetachedWindow *window : std::as_const(detached))
            updateFreezing(window);
    }

    void setAppHidden(bool hidden)
    {
        if (hidden == appHidden)
            return;
        appHidden = hidden;
        updateFreezingAll();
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
        updateFreezingAll();
        if (!on) {
            const QList<QPointer<QWidget>> others = std::exchange(hiddenWithWindow, {});
            for (const QPointer<QWidget> &other : others) {
                if (other)
                    other->show();
            }
        }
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
                                  QStringLiteral(MP_APP_NAME), menu, q);
        QObject::connect(tray, &platform::Tray::triggered, q, &MainWindow::toggleVisible);
        QObject::connect(tray, &platform::Tray::reopened, q, [this] {
            if (!q->isVisible())
                q->bringToFront();
        });
        q->setTrayPresent(true);
        // A hidden start shows no Dock icon on macOS.
        if (startedHidden && !q->isVisible())
            tray->setDockIconVisible(false);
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

    // A detached window about to close: its pages are no longer followed,
    // and the switcher, if it is there, goes back to the main window, so it
    // is not deleted with the window.
    void detachedClosing(QWidget *window)
    {
        freezer->thaw(window);
        if (switcher && switcher->parentWidget() == window) {
            switcher->hide();
            switcher->setParent(q);
        }
    }

    // Go To…: the switcher over the active window when it is the main
    // window or one of its detached windows, else over the main window.
    void showSwitcher()
    {
        if (!switcher) {
            switcher = new Switcher(model, kinds, q);
            switcher->setObjectName(QStringLiteral("switcher"));
            // The window that shows the chosen tab group comes to the front.
            // openTabGroup() raises a detached window that has it; the main
            // window is raised here, as for the extension's openInApp.
            QObject::connect(switcher, &Switcher::activated, q, [this](const SwitcherEntry &entry) {
                q->openTabGroup(entry.tabGroupId, entry.kind == SwitcherEntry::Kind::Item ? entry.id : QString());
                if (areaOf(entry.tabGroupId) == area)
                    raiseWindow(q);
            });
            // A new or reloaded workspace makes the listed entries stale.
            QObject::connect(&model, &Model::modelReset, switcher, &QWidget::hide);
        }
        QWidget *target = q;
        QWidget *active = QApplication::activeWindow();
        for (DetachedWindow *window : std::as_const(detached)) {
            if (window == active)
                target = window;
        }
        switcher->popup(target);
    }

    // A detached window closed: its tab groups are closed, and the open tabs
    // are saved without it.
    void forget(DetachedWindow *window)
    {
        if (!detached.removeOne(window))
            return;
        QObject::disconnect(window, nullptr, q, nullptr);
        QObject::disconnect(window->tabArea(), nullptr, q, nullptr);
        closing.append(window);
        window->deleteLater();
        saveOpenTabs();
    }

    // Every window's open views write the edits they have not saved yet,
    // such as a note's last typing, before the store writes or leaves the
    // workspace.
    void savePendingEdits()
    {
        for (TabArea *tabArea : areas())
            tabArea->savePending();
    }

    // Before the main window closes or the app quits: the views' last edits,
    // then the store, then this computer's state of the workspace. Writes
    // that keep failing would be lost: the user decides. False when the user
    // keeps the window.
    bool saveBeforeClosing()
    {
        savePendingEdits();
        store.flush();
        if (store.hasUnsavedChanges() && !confirm(MainWindow::tr("Some changes could not be saved. Quit anyway?")))
            return false;
        settings.setWindowGeometry(q->saveGeometry());
        settings.setSplitterState(splitterState());
        settings.setSidebarShown(sidebar->isVisibleTo(q));
        saveSidebarState();
        saveOpenTabs();
        return true;
    }

    // The app was asked to quit, from the Dock, by logging out or at the end
    // of the session. Qt then closes the windows in no fixed order, so the
    // open tabs are saved first, with every detached window, and nothing is
    // saved while the windows close. False when the user keeps the app open.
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

    // Closes the detached windows without saving, as when the workspace
    // changes or the main window closes after saving.
    void closeDetachedWindows()
    {
        const QList<DetachedWindow *> windows = std::exchange(detached, {});
        for (DetachedWindow *window : windows) {
            QObject::disconnect(window, nullptr, q, nullptr);
            QObject::disconnect(window->tabArea(), nullptr, q, nullptr);
            window->close();
            delete window;
        }
    }

    // Move to Main Window: the view moves with its pages, after the current
    // tab, and the main window comes to the front.
    void moveToMain(const QString &id)
    {
        TabArea *from = areaOf(id);
        if (!from || from == area)
            return;
        QWidget *view = from->takeTab(id);
        if (!view)
            return;
        area->addTab(id, view);
        raiseWindow(q);
        saveOpenTabs();
    }

    // Whether the id names a tab group that can open: it exists, and its
    // task is not in the trash.
    bool canOpen(const QString &tabGroupId) const
    {
        const Task *task = model.taskOfTabGroup(tabGroupId);
        return model.tabGroup(tabGroupId) && task && !model.taskInTrash(task->id);
    }

    // The open tabs of every window, as DeviceSettings keeps them.
    OpenTabsState openTabsState() const
    {
        OpenTabsState state;
        state.main.tabs = area->openTabs();
        state.main.current = area->currentTab();
        for (DetachedWindow *window : detached) {
            WindowTabs tabs;
            tabs.tabs = window->tabArea()->openTabs();
            tabs.current = window->tabArea()->currentTab();
            tabs.geometry = window->saveGeometry();
            state.detached.push_back(tabs);
        }
        for (TabArea *tabArea : areas()) {
            for (const QString &id : tabArea->openTabs()) {
                if (TabGroupView *view = tabArea->tabGroupView(id); view && !view->currentItemId().isEmpty())
                    state.currentItems.insert(id, view->currentItemId());
            }
        }
        return state;
    }

    void saveOpenTabs()
    {
        if (!holdSaving && !workspace.isEmpty())
            settings.setOpenTabs(workspace, openTabsState());
    }

    // After a workspace opens: the main window's tabs, then each detached
    // window at its place, then the current tabs. Each tab group opens at its
    // current item. The areas stay hidden while they fill, so only the
    // current tab group of each window is shown and loads its page at once.
    void restoreOpenTabs()
    {
        holdSaving = true;
        const OpenTabsState state = settings.openTabs(workspace);
        const bool areaShown = !area->isHidden();
        area->hide();
        for (const QString &id : state.main.tabs) {
            if (id == kInboxId)
                q->openInbox();
            else if (id == kTrashId)
                q->openTrash();
            else if (canOpen(id) && !areaOf(id))
                area->openTabGroup(id, state.currentItems.value(id));
        }
        area->setCurrentTab(state.main.current);
        for (const WindowTabs &tabs : state.detached) {
            QStringList ids;
            for (const QString &id : tabs.tabs) {
                if (canOpen(id) && !areaOf(id) && !ids.contains(id))
                    ids << id;
            }
            if (ids.isEmpty())
                continue;
            DetachedWindow *window = makeDetached();
            if (!tabs.geometry.isEmpty())
                window->restoreGeometry(tabs.geometry);
            for (const QString &id : std::as_const(ids))
                window->tabArea()->openTabGroup(id, state.currentItems.value(id));
            window->tabArea()->setCurrentTab(tabs.current);
            if (q->isVisible())
                window->show();
        }
        area->setVisible(areaShown);
        holdSaving = false;
        saveOpenTabs();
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

    // Settings…: the two page counts, the Window section, and the browser
    // extension when the window has its server and registration. The pool
    // takes its limit at once; tab groups read the other count when they
    // start loading. The hotkey is registered again, and starting at
    // sign-in changes in the system only when it was changed.
    void showSettings()
    {
        SettingsDialog dialog(settings, q, hostRegistration, extensionServer);
        dialog.setHotkeyError(hotkeyError);
        dialog.setTrayAvailable(trayPresent);
        if (offersStartAtSignIn)
            dialog.setStartAtSignIn(platform::loginitem::isEnabled());
        if (dialog.exec() != QDialog::Accepted)
            return;
        if (web.pool)
            web.pool->setLimit(settings.hiddenPageLimit());
        // The dialog has closed, so a hotkey that could not be registered is
        // told here.
        registerHotkey();
        if (!hotkeyError.isEmpty())
            QMessageBox::warning(q, MainWindow::tr("Settings"), hotkeyError);
        if (dialog.offersStartAtSignIn() && dialog.startAtSignIn() != platform::loginitem::isEnabled())
            setStartAtSignIn(dialog.startAtSignIn());
    }

    // Before the main window goes: its detached windows, closed or not, then
    // its own views, while the services they use still exist.
    void deleteViews()
    {
        holdSaving = true;
        closeDetachedWindows();
        for (const QPointer<DetachedWindow> &window : std::as_const(closing))
            delete window.data();
        closing.clear();
        delete q->takeCentralWidget();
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
        QAction *sample = file->addAction(MainWindow::tr("Open &Sample Workspace"));
        QObject::connect(sample, &QAction::triggered, q, &MainWindow::openSampleWorkspace);
        file->addSeparator();
        newGroupAction = file->addAction(MainWindow::tr("New &Group…"));
        newGroupAction->setObjectName(QStringLiteral("newGroup"));
        newGroupAction->setEnabled(false);   // until a workspace opens
        QObject::connect(newGroupAction, &QAction::triggered, q, [this] { actions->newGroup(); });
        file->addSeparator();
        QAction *preferences = file->addAction(MainWindow::tr("Se&ttings…"));
        preferences->setObjectName(QStringLiteral("settingsAction"));
        preferences->setMenuRole(QAction::PreferencesRole);
        preferences->setShortcut(QKeySequence::Preferences);
        QObject::connect(preferences, &QAction::triggered, q, [this] { showSettings(); });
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

        QMenu *view = bar->addMenu(MainWindow::tr("&View"));
        showSidebarAction = view->addAction(MainWindow::tr("&Sidebar"));
        showSidebarAction->setObjectName(QStringLiteral("showSidebar"));
        showSidebarAction->setCheckable(true);
        showSidebarAction->setChecked(sidebar->isVisibleTo(q));
        // Ctrl+B, as in Mirante, VS Code, Sublime Text and Firefox.
        showSidebarAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
        QObject::connect(showSidebarAction, &QAction::triggered, q, [this](bool on) { showSidebar(on); });
        // In every window, also while a page has the focus.
        goToAction = view->addAction(MainWindow::tr("&Go To…"));
        goToAction->setObjectName(QStringLiteral("goToAction"));
        goToAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
        goToAction->setShortcutContext(Qt::ApplicationShortcut);
        QObject::connect(goToAction, &QAction::triggered, q, [this] { showSwitcher(); });
        view->addSeparator();
        showClosedAction = view->addAction(MainWindow::tr("Show &Done and Archived Tasks"));
        showClosedAction->setObjectName(QStringLiteral("showClosedTasks"));
        showClosedAction->setCheckable(true);
        QObject::connect(showClosedAction, &QAction::toggled, q,
                         [this](bool on) { sidebar->setShowClosedTasks(on); });
        QObject::connect(sidebar, &Sidebar::showClosedTasksChanged, q, [this](bool on) {
            const QSignalBlocker blocker(showClosedAction);
            showClosedAction->setChecked(on);
        });
        view->addSeparator();
        QAction *expand = view->addAction(MainWindow::tr("&Expand All"));
        QObject::connect(expand, &QAction::triggered, q, [this] { sidebar->expandAll(); });
        QAction *collapse = view->addAction(MainWindow::tr("&Collapse All"));
        QObject::connect(collapse, &QAction::triggered, q, [this] { sidebar->collapseAll(); });

        QMenu *profilesMenu = bar->addMenu(MainWindow::tr("&Profiles"));
        manageProfilesAction = profilesMenu->addAction(MainWindow::tr("&Manage Profiles…"));
        manageProfilesAction->setObjectName(QStringLiteral("manageProfilesAction"));
        manageProfilesAction->setEnabled(false);   // until a workspace opens
        QObject::connect(manageProfilesAction, &QAction::triggered, q, [this] { manageProfiles(); });

        QMenu *help = bar->addMenu(MainWindow::tr("&Help"));
        QAction *about = help->addAction(MainWindow::tr("&About %1").arg(QStringLiteral(MP_APP_NAME)));
        about->setMenuRole(QAction::AboutRole);
        QObject::connect(about, &QAction::triggered, q, [this] { showAbout(); });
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
        if (name.isEmpty())
            q->setWindowTitle(QStringLiteral(MP_APP_NAME));
        else if (!workspace.isEmpty() && store.isReadOnly())
            q->setWindowTitle(MainWindow::tr("%1 (read-only) - %2").arg(name, QStringLiteral(MP_APP_NAME)));
        else
            q->setWindowTitle(MainWindow::tr("%1 - %2").arg(name, QStringLiteral(MP_APP_NAME)));
    }

    // Shows or hides the sidebar, as in Mirante. While it is hidden, a
    // button before the top tabs brings it back.
    void showSidebar(bool show)
    {
        const bool shown = sidebar->isVisibleTo(q);
        if (!show && shown) {
            shownSplitterState = splitter->saveState();
            shownSidebarWidth = splitter->sizes().value(0);
        }
        if (showSidebarAction)
            showSidebarAction->setChecked(show);
        sidebar->setVisible(show);
        showSidebarButton->setVisible(!show);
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
    d->detachedWatcher = new DetachedWatcher([this](QWidget *window) { d->updateFreezing(window); },
                                             [this](QWidget *window) { d->detachedClosing(window); }, this);
    setWindowTitle(QStringLiteral(MP_APP_NAME));
    resize(1280, 800);
    setMinimumSize(720, 480);

    d->sidebar = new Sidebar(model, kinds);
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
    d->services = std::make_unique<PageServices>(PageServices{model, kinds, *d->actions, settings, web});
    d->addArea(content);
    if (web.pool)
        web.pool->setLimit(settings.hiddenPageLimit());
    d->confirm = [this](const QString &question) {
        return QMessageBox::question(this, QGuiApplication::applicationDisplayName(), question) == QMessageBox::Yes;
    };
    d->chooseFolder = [this](const QString &title, const QString &start) {
        return QFileDialog::getExistingDirectory(this, title, start);
    };
    d->askName = [this](const QString &title, const QString &name) {
        bool ok = false;
        const QString answer = QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, name, &ok);
        return ok ? answer : QString();
    };

    // The window's place and size, and the sidebar's width, from the last
    // session on this computer.
    const QByteArray geometry = settings.windowGeometry();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    const QByteArray splitterState = settings.splitterState();
    if (!splitterState.isEmpty())
        d->splitter->restoreState(splitterState);
    if (!settings.sidebarShown()) {
        d->showSidebar(false);
        // The splitter is not laid out yet, so its sizes are not the saved ones.
        d->shownSidebarWidth = splitterFirstSize(splitterState);
    }

    d->buildMenus();

    connect(d->sidebar, &Sidebar::tabGroupOpenRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) { openTabGroup(tabGroupId, itemId); });
    connect(d->sidebar, &Sidebar::inboxOpenRequested, this, &MainWindow::openInbox);
    connect(d->sidebar, &Sidebar::trashOpenRequested, this, &MainWindow::openTrash);
    connect(d->sidebar, &Sidebar::hideRequested, this, [this] { d->showSidebar(false); });

    // The sidebar's menus, keys and drops go to the EntityActions.
    EntityActions *actions = d->actions;
    d->sidebar->setMenuFiller([actions](QMenu *menu, SidebarModel::Kind kind, const QString &id) {
        actions->fillMenu(menu, kind, id);
    });
    d->sidebar->setAddMenuFiller([actions](QMenu *menu, SidebarModel::Kind kind, const QString &id) {
        actions->fillAddMenu(menu, kind, id);
    });
    connect(d->sidebar, &Sidebar::removeRequested, actions, &EntityActions::removeRow);
    connect(d->sidebar, &Sidebar::editRequested, actions, &EntityActions::editRow);
    connect(d->sidebar->model(), &SidebarModel::moveRequested, actions, &EntityActions::moveRow);
    connect(d->sidebar->model(), &SidebarModel::fileRequested, actions, &EntityActions::fileEntries);

    // What the EntityActions ask of the window.
    connect(actions, &EntityActions::created, this,
            [this](SidebarModel::Kind, const QString &id) { d->sidebar->reveal(id); });
    connect(actions, &EntityActions::openTabGroupRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) { openTabGroup(tabGroupId, itemId); });
    connect(actions, &EntityActions::openInboxRequested, this, &MainWindow::openInbox);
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

    // Hide on macOS hides every window without minimising it.
    connect(qApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) { d->setAppHidden(state == Qt::ApplicationHidden); });

    connect(&store, &Store::problemsChanged, this, [this] { d->updateWarning(); });
    connect(&model, &Model::modelReset, this, [this] { d->updateTitle(); });
    connect(&model, &Model::workspaceChanged, this, [this] { d->updateTitle(); });
}

MainWindow::~MainWindow() { d->deleteViews(); }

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

    // The sidebar state and open tabs of the workspace being left, and its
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
    // The detached windows close after their state was saved. The saved tabs
    // of the next workspace bring back its own.
    d->closeDetachedWindows();
    d->area->closeAll();
    d->workspace = absolute;
    d->actions->setWorkspaceDir(absolute);
    // A removal in the workspace left cannot be undone here.
    d->undoBar->hide();
    d->newGroupAction->setEnabled(true);
    d->manageProfilesAction->setEnabled(true);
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
    d->restoreOpenTabs();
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
    // A tab group is open in one window at a time (decision 0027).
    if (TabArea *area = d->areaOf(tabGroupId); area && area != d->area) {
        area->openTabGroup(tabGroupId, itemId);
        // A detached window hidden to the tray comes back with the app.
        if (d->inTray)
            bringToFront();
        Private::raiseWindow(area->window());
        return;
    }
    d->area->openTabGroup(tabGroupId, itemId);
}

void MainWindow::openInbox()
{
    if (d->area->view(kInboxId)) {
        d->area->setCurrentTab(kInboxId);
        return;
    }
    auto *inbox = new InboxView(d->model, d->kinds);
    inbox->setPageServices(d->services.get());
    connect(inbox, &InboxView::moveRequested, d->actions, &EntityActions::fileEntriesTo);
    connect(inbox, &InboxView::newTabGroupRequested, d->actions,
            [this](const QStringList &entryIds) { d->actions->newTabGroupFromEntries(entryIds); });
    connect(inbox, &InboxView::removeRequested, d->actions, &EntityActions::removeEntries);
    d->area->addTab(kInboxId, inbox, lineIcon(QStringLiteral("inbox")), tr("Inbox"));
}

// The trash opens as a top tab, like the Inbox. See decision 0025.
void MainWindow::openTrash()
{
    if (d->area->view(kTrashId)) {
        d->area->setCurrentTab(kTrashId);
        return;
    }
    d->area->addTab(kTrashId, new TrashView(d->model, *d->actions), lineIcon(QStringLiteral("trash")), tr("Trash"));
}

// Closing a tab drops its view, in whichever window has it. Nothing in the
// workspace changes.
void MainWindow::closeTab(const QString &id)
{
    if (TabArea *area = d->areaOf(id))
        area->closeTab(id);
}

QStringList MainWindow::openTabs() const { return d->area->openTabs(); }

QString MainWindow::currentTab() const { return d->area->currentTab(); }

Sidebar *MainWindow::sidebar() const { return d->sidebar; }

TopTabBar *MainWindow::topTabBar() const { return d->area->tabBar(); }

EntityActions *MainWindow::entityActions() const { return d->actions; }

// The view moves with its pages to a new window, a little right of and below
// the window it came from, and the same size. Only tab groups move.
DetachedWindow *MainWindow::detachTab(const QString &id)
{
    TabArea *from = d->areaOf(id);
    if (!from || !from->tabGroupView(id))
        return nullptr;
    QWidget *source = from->window();
    const QPoint position = source->pos() + QPoint(32, 32);
    const QSize size = source->size();
    QWidget *view = from->takeTab(id);
    if (!view)
        return nullptr;
    DetachedWindow *window = d->makeDetached();
    window->tabArea()->addTab(id, view);
    window->resize(size);
    window->move(position);
    Private::raiseWindow(window);
    d->saveOpenTabs();
    return window;
}

QList<DetachedWindow *> MainWindow::detachedWindows() const { return d->detached; }

TabArea *MainWindow::tabArea() const { return d->area; }

TabGroupView *MainWindow::tabGroupView(const QString &tabGroupId) const
{
    TabArea *area = d->areaOf(tabGroupId);
    return area ? area->tabGroupView(tabGroupId) : nullptr;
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

void MainWindow::setExtension(ExtensionServer *server, platform::HostRegistration *registration)
{
    if (d->extensionServer)
        disconnect(d->extensionServer, nullptr, this, nullptr);
    d->extensionServer = server;
    d->hostRegistration = registration;
    if (!server)
        return;
    // openInApp from the extension: the tab group opens, and its window
    // comes to the front. A detached window that has it was raised by
    // openTabGroup().
    connect(server, &ExtensionServer::openInAppRequested, this, [this](const QString &tabGroupId) {
        openTabGroup(tabGroupId);
        TabArea *area = d->areaOf(tabGroupId);
        if (!area || area == d->area)
            bringToFront();
    });
}

void MainWindow::bringToFront()
{
    // Windows hidden to the tray come back on the current desktop.
    QList<QWidget *> hidden;
    if (!isVisible())
        hidden << this;
    for (const QPointer<QWidget> &other : std::as_const(d->hiddenWithWindow)) {
        if (other)
            hidden << other.data();
    }
    platform::showOnActiveSpace(hidden);
    d->setInTray(false);
    Private::raiseWindow(this);
    if (QWidget *modal = QApplication::activeModalWidget()) {
        modal->raise();
        modal->activateWindow();
    }
}

void MainWindow::startTrayAndHotkey()
{
    d->offersStartAtSignIn = platform::loginitem::isSupported();
    d->hotkey = new platform::GlobalHotkey(this);
    connect(d->hotkey, &platform::GlobalHotkey::activated, this, &MainWindow::toggleVisible);
    d->registerHotkey();
    d->createTray();
}

void MainWindow::startHidden()
{
    d->startedHidden = true;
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
    d->settings.setWindowGeometry(saveGeometry());
    d->settings.setSplitterState(d->splitterState());
    d->settings.setSidebarShown(d->sidebar->isVisibleTo(this));
    d->saveSidebarState();
    d->saveOpenTabs();
    const QWidgetList windows = QApplication::topLevelWidgets();
    for (QWidget *window : windows) {
        const Qt::WindowType type = window->windowType();
        if (window != this && window->isVisible() && (type == Qt::Window || type == Qt::Dialog)) {
            d->hiddenWithWindow << window;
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
    // Changes still waiting for the write delay are written now. The open
    // tabs are saved before the detached windows close, so they come back at
    // the next start. A quit saved all this before any window closed.
    if (!d->quitting && !d->saveBeforeClosing()) {
        event->ignore();
        return;
    }
    d->holdSaving = true;
    d->closeDetachedWindows();
    d->holdSaving = d->quitting;
    d->closed = true;
    QMainWindow::closeEvent(event);
}

// Detached windows restored while the main window was hidden, as at start,
// show with it. A window shown while hidden to the tray, as by the
// extension, brings the app back from the tray.
void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    d->setInTray(false);
    for (DetachedWindow *window : std::as_const(d->detached)) {
        if (window->isHidden())
            window->show();
    }
}

// The top tabs follow the palette in their TabArea. Minimising the window
// freezes its pages, and restoring it thaws them.
void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange)
        d->updateFreezing(this);
}

} // namespace mirantepages
