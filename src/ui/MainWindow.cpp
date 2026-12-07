// Adapted from mirante-core src/ui/MainWindow.cpp.
#include "ui/MainWindow.h"

#include "Version.h"
#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"
#include "ui/ColourDot.h"
#include "ui/ConflictBar.h"
#include "ui/DetachedWindow.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/InboxView.h"
#include "ui/LineIcons.h"
#include "ui/Sidebar.h"
#include "ui/SidebarModel.h"
#include "ui/TabArea.h"
#include "ui/TabGroupView.h"
#include "ui/Tints.h"
#include "ui/TopTabBar.h"
#include "ui/TrashView.h"
#include "ui/UndoBar.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

namespace mirantepages {

namespace {

// The sample workspace, compiled into the app.
const QString sampleWorkspace = QStringLiteral(":/sample");

bool isSample(const QString &folder) { return folder.startsWith(QLatin1Char(':')); }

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

    EntityActions *actions = nullptr;
    WebServices web;
    std::unique_ptr<PageServices> services;   // made with the actions
    QSplitter *splitter = nullptr;
    Sidebar *sidebar = nullptr;
    QFrame *warningBar = nullptr;
    QLabel *warningLabel = nullptr;
    UndoBar *undoBar = nullptr;
    TopTabBar *tabBar = nullptr;
    QStackedWidget *pages = nullptr;
    QLabel *emptyLabel = nullptr;
    QHash<QString, QWidget *> views;   // by tab id: a TabGroupView, the InboxView or the TrashView
    QAction *showClosedAction = nullptr;
    QAction *newGroupAction = nullptr;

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

    QWidget *buildContent()
    {
        auto *content = new QWidget;
        tabBar = new TopTabBar(content);
        tabBar->setObjectName(QStringLiteral("topTabBar"));
        pages = new QStackedWidget(content);
        pages->setObjectName(QStringLiteral("pages"));
        emptyLabel = new QLabel(MainWindow::tr("Open a tab group from the sidebar."));
        emptyLabel->setObjectName(QStringLiteral("emptyLabel"));
        emptyLabel->setAlignment(Qt::AlignCenter);
        emptyLabel->setEnabled(false);   // dimmed
        pages->addWidget(emptyLabel);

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
        layout->addWidget(tabBar);
        layout->addWidget(pages, 1);

        QObject::connect(tabBar, &QTabBar::currentChanged, q, [this] { showCurrent(); });
        QObject::connect(tabBar, &QTabBar::tabCloseRequested, q,
                         [this](int index) { q->closeTab(tabBar->idAt(index)); });
        return content;
    }

    void buildMenus()
    {
        QMenuBar *bar = q->menuBar();

        QMenu *file = bar->addMenu(MainWindow::tr("&File"));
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
        QAction *quit = file->addAction(MainWindow::tr("&Quit"));
        quit->setShortcut(QKeySequence::Quit);
        quit->setMenuRole(QAction::QuitRole);
        QObject::connect(quit, &QAction::triggered, q, &QWidget::close);

        QMenu *view = bar->addMenu(MainWindow::tr("&View"));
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

    // Shows the page of the current top tab, or the empty state.
    void showCurrent()
    {
        QWidget *view = views.value(tabBar->idAt(tabBar->currentIndex()));
        pages->setCurrentWidget(view ? view : emptyLabel);
    }

    // A tab group's top tab: its Chrome colour as a dot, its name, and the
    // names of its group, project and task as the tooltip.
    void updateTab(const QString &tabGroupId)
    {
        const int index = tabBar->indexOfTab(tabGroupId);
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        if (index < 0 || !tabGroup)
            return;
        const Task *task = model.taskOfTabGroup(tabGroupId);
        const Project *project = task ? model.project(task->projectId) : nullptr;
        const Group *group = project ? model.group(project->groupId) : nullptr;
        tabBar->setTabText(index, displaynames::tabGroupName(*tabGroup));
        tabBar->setTabIcon(index, colourDot(tints::tabGroupColour(tabGroup->colour, QApplication::palette())));
        tabBar->setTabToolTip(index, MainWindow::tr("%1 / %2 / %3")
                                         .arg(group ? group->name : QString(), project ? project->name : QString(),
                                              task ? task->title : QString()));
    }

    // Adds a top tab after the current one, makes it current and shows view.
    void addTab(const QString &id, QWidget *view, const QIcon &icon, const QString &text)
    {
        views.insert(id, view);
        pages->addWidget(view);
        const int index = tabBar->currentIndex() + 1;
        {
            // The tab's id is set before anyone reads it.
            const QSignalBlocker blocker(tabBar);
            tabBar->insertTab(index, icon, text);
            tabBar->setTabData(index, id);
            tabBar->setCurrentIndex(index);
        }
        showCurrent();
    }

    void closeAllTabs()
    {
        while (tabBar->count() > 0)
            q->closeTab(tabBar->idAt(tabBar->count() - 1));
    }
};

MainWindow::MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
                       WebServices web, QWidget *parent)
    : QMainWindow(parent), d(std::make_unique<Private>(this, model, store, settings, kinds))
{
    d->web = web;
    setWindowTitle(QStringLiteral(MP_APP_NAME));
    resize(1280, 800);
    setMinimumSize(720, 480);

    d->sidebar = new Sidebar(model, kinds);
    d->splitter = new QSplitter(Qt::Horizontal, this);
    d->splitter->setChildrenCollapsible(false);
    d->splitter->addWidget(d->sidebar);
    d->splitter->addWidget(d->buildContent());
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
    d->confirm = [this](const QString &question) {
        return QMessageBox::question(this, QGuiApplication::applicationDisplayName(), question) == QMessageBox::Yes;
    };

    // The window's place and size, and the sidebar's width, from the last
    // session on this computer.
    const QByteArray geometry = settings.windowGeometry();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    const QByteArray splitterState = settings.splitterState();
    if (!splitterState.isEmpty())
        d->splitter->restoreState(splitterState);

    d->buildMenus();

    connect(d->sidebar, &Sidebar::tabGroupOpenRequested, this,
            [this](const QString &tabGroupId, const QString &itemId) { openTabGroup(tabGroupId, itemId); });
    connect(d->sidebar, &Sidebar::inboxOpenRequested, this, &MainWindow::openInbox);
    connect(d->sidebar, &Sidebar::trashOpenRequested, this, &MainWindow::openTrash);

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

    connect(&store, &Store::problemsChanged, this, [this] { d->updateWarning(); });
    connect(&model, &Model::modelReset, this, [this] { d->updateTitle(); });
    connect(&model, &Model::workspaceChanged, this, [this] { d->updateTitle(); });
}

MainWindow::~MainWindow() = default;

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

    // The sidebar state of the workspace being left, and its pending changes.
    d->saveSidebarState();
    d->store.flush();
    // Writes that keep failing are lost once the store leaves the folder.
    if (d->store.hasUnsavedChanges()
        && !d->confirm(tr("Some changes could not be saved. Open the other workspace anyway?")))
        return false;
    // A refused folder leaves the model and the open tabs as they are.
    const LoadResult result = d->store.open(absolute);
    if (!result.opened) {
        d->refuse(result.error);
        return false;
    }
    d->closeAllTabs();
    d->workspace = absolute;
    d->actions->setWorkspaceDir(absolute);
    // A removal in the workspace left cannot be undone here.
    d->undoBar->hide();
    d->newGroupAction->setEnabled(true);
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
    const TabGroup *tabGroup = d->model.tabGroup(tabGroupId);
    if (!tabGroup)
        return;
    if (auto *view = qobject_cast<TabGroupView *>(d->views.value(tabGroupId))) {
        d->tabBar->setCurrentIndex(d->tabBar->indexOfTab(tabGroupId));
        if (!itemId.isEmpty())
            view->setCurrentItem(itemId);
        return;
    }
    auto *view = new TabGroupView(*d->services, tabGroupId);
    if (!itemId.isEmpty())
        view->setCurrentItem(itemId);
    connect(view, &TabGroupView::tabGroupChanged, this, [this, tabGroupId] { d->updateTab(tabGroupId); });
    connect(view, &TabGroupView::tabGroupRemoved, this, [this, tabGroupId] { closeTab(tabGroupId); });
    d->addTab(tabGroupId, view, QIcon(), displaynames::tabGroupName(*tabGroup));
    d->updateTab(tabGroupId);
}

void MainWindow::openInbox()
{
    if (d->views.contains(kInboxId)) {
        d->tabBar->setCurrentIndex(d->tabBar->indexOfTab(kInboxId));
        return;
    }
    auto *inbox = new InboxView(d->model, d->kinds);
    connect(inbox, &InboxView::moveRequested, d->actions, &EntityActions::fileEntriesTo);
    connect(inbox, &InboxView::newTabGroupRequested, d->actions,
            [this](const QStringList &entryIds) { d->actions->newTabGroupFromEntries(entryIds); });
    connect(inbox, &InboxView::removeRequested, d->actions, &EntityActions::removeEntries);
    d->addTab(kInboxId, inbox, lineIcon(QStringLiteral("inbox")), tr("Inbox"));
}

// The trash opens as a top tab, like the Inbox. See decision 0025.
void MainWindow::openTrash()
{
    if (d->views.contains(kTrashId)) {
        d->tabBar->setCurrentIndex(d->tabBar->indexOfTab(kTrashId));
        return;
    }
    d->addTab(kTrashId, new TrashView(d->model, *d->actions), lineIcon(QStringLiteral("trash")), tr("Trash"));
}

// Closing a tab drops its view. Nothing in the workspace changes. The view is
// deleted later, since it may be the one asking to close.
void MainWindow::closeTab(const QString &id)
{
    const int index = d->tabBar->indexOfTab(id);
    QWidget *view = d->views.take(id);
    if (index >= 0)
        d->tabBar->removeTab(index);
    if (!view)
        return;
    view->disconnect(this);
    d->pages->removeWidget(view);
    view->deleteLater();
    d->showCurrent();
}

QStringList MainWindow::openTabs() const
{
    QStringList ids;
    for (int i = 0; i < d->tabBar->count(); ++i)
        ids << d->tabBar->idAt(i);
    return ids;
}

QString MainWindow::currentTab() const { return d->tabBar->idAt(d->tabBar->currentIndex()); }

Sidebar *MainWindow::sidebar() const { return d->sidebar; }

TopTabBar *MainWindow::topTabBar() const { return d->tabBar; }

EntityActions *MainWindow::entityActions() const { return d->actions; }

// Stubs from task T0 of the M3 plan.
DetachedWindow *MainWindow::detachTab(const QString &) { return nullptr; }

QList<DetachedWindow *> MainWindow::detachedWindows() const { return {}; }

TabArea *MainWindow::tabArea() const { return nullptr; }

TabGroupView *MainWindow::tabGroupView(const QString &tabGroupId) const
{
    return qobject_cast<TabGroupView *>(d->views.value(tabGroupId));
}

QString MainWindow::warningText() const { return d->warningBar->isHidden() ? QString() : d->warningLabel->text(); }

void MainWindow::setConfirm(std::function<bool(const QString &question)> confirm) { d->confirm = std::move(confirm); }

void MainWindow::closeEvent(QCloseEvent *event)
{
    // Changes still waiting for the write delay are written now. Writes that
    // keep failing would be lost: the user decides.
    d->store.flush();
    if (d->store.hasUnsavedChanges() && !d->confirm(tr("Some changes could not be saved. Quit anyway?"))) {
        event->ignore();
        return;
    }
    d->settings.setWindowGeometry(saveGeometry());
    d->settings.setSplitterState(d->splitter->saveState());
    d->saveSidebarState();
    QMainWindow::closeEvent(event);
}

// The top tabs' dots take the dark values of Chrome's colours in dark mode.
// A change of the application palette reaches changeEvent() as PaletteChange.
// Setting a tab's icon does not change the window's palette, so this does not
// loop.
void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        for (int i = 0; i < d->tabBar->count(); ++i)
            d->updateTab(d->tabBar->idAt(i));
    }
    QMainWindow::changeEvent(event);
}

} // namespace mirantepages
