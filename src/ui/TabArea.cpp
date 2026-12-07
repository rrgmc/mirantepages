// Adapted from mirante-core src/ui/MainWindow.cpp, its root tab bar and pages.
#include "ui/TabArea.h"

#include "bridge/BrowserOpener.h"
#include "core/Model.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/PageServices.h"
#include "ui/SidebarModel.h"
#include "ui/TabGroupView.h"
#include "ui/Tints.h"
#include "ui/TopTabBar.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QHash>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <functional>

namespace mirantepages {

namespace {

bool isTabGroupId(const QString &id) { return !id.isEmpty() && id != kInboxId && id != kTrashId; }

} // namespace

struct TabArea::Private {
    Private(TabArea *q, PageServices &services, bool isMain) : q(q), services(services), isMain(isMain) {}

    TabArea *q;
    PageServices &services;
    const bool isMain;
    TopTabBar *tabBar = nullptr;
    QStackedWidget *pages = nullptr;
    QLabel *emptyLabel = nullptr;
    QHash<QString, QWidget *> views;   // by tab id: a TabGroupView, the InboxView or the TrashView

    // Shows the page of the current top tab, or the empty state. The area's
    // own window title is the current tab's text: a detached window shows it.
    void showCurrent()
    {
        const int index = tabBar->currentIndex();
        QWidget *view = views.value(tabBar->idAt(index));
        pages->setCurrentWidget(view ? view : emptyLabel);
        q->setWindowTitle(index >= 0 ? tabBar->tabText(index) : QString());
    }

    // A tab group's top tab: its Chrome colour as a dot, its name, and the
    // names of its group, project and task as the tooltip.
    void updateTab(const QString &tabGroupId)
    {
        const int index = tabBar->indexOfTab(tabGroupId);
        const TabGroup *tabGroup = services.model.tabGroup(tabGroupId);
        if (index < 0 || !tabGroup)
            return;
        const Task *task = services.model.taskOfTabGroup(tabGroupId);
        const Project *project = task ? services.model.project(task->projectId) : nullptr;
        const Group *group = project ? services.model.group(project->groupId) : nullptr;
        tabBar->setTabText(index, displaynames::tabGroupName(*tabGroup));
        tabBar->setTabIcon(index, colourDot(tints::tabGroupColour(tabGroup->colour, QApplication::palette())));
        tabBar->setTabToolTip(index, TabArea::tr("%1 / %2 / %3")
                                         .arg(group ? group->name : QString(), project ? project->name : QString(),
                                              task ? task->title : QString()));
        if (index == tabBar->currentIndex())
            q->setWindowTitle(tabBar->tabText(index));
    }

    // The tab group view reports its changes to the area while it is here.
    void connectView(const QString &id, QWidget *view)
    {
        auto *tabGroupView = qobject_cast<TabGroupView *>(view);
        if (!tabGroupView)
            return;
        QObject::connect(tabGroupView, &TabGroupView::tabGroupChanged, q, [this, id] { updateTab(id); });
        // The view may say so in a queued call, right after it was added or
        // after it moved here. Only the view still open under the id closes.
        const QPointer<TabGroupView> guarded(tabGroupView);
        QObject::connect(tabGroupView, &TabGroupView::tabGroupRemoved, q, [this, id, guarded] {
            if (guarded && views.value(id) == guarded.data())
                q->closeTab(id);
        });
        QObject::connect(tabGroupView, &TabGroupView::currentItemChanged, q, [this] { emit q->tabsChanged(); });
    }

    // Takes the tab and its view out, without deleting the view.
    QWidget *removeTab(const QString &id)
    {
        const int index = tabBar->indexOfTab(id);
        QWidget *view = views.take(id);
        if (index >= 0) {
            const QSignalBlocker blocker(tabBar);
            tabBar->removeTab(index);
        }
        if (view) {
            QObject::disconnect(view, nullptr, q, nullptr);
            pages->removeWidget(view);
            view->hide();
        }
        showCurrent();
        return view;
    }

    // After a tab left: the window saves, and an empty detached window closes.
    void tabLeft()
    {
        emit q->tabsChanged();
        if (tabBar->count() == 0)
            emit q->emptied();
    }

    void showMenu(int index, const QPoint &globalPos)
    {
        const QString id = tabBar->idAt(index);
        if (id.isEmpty())
            return;
        const bool tabGroup = isTabGroupId(id) && qobject_cast<TabGroupView *>(views.value(id));
        auto *menu = new QMenu(q);
        menu->setObjectName(QStringLiteral("topTabMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        // Each command reads the id again: the tab may have gone meanwhile.
        QObject::connect(menu->addAction(TabArea::tr("Close")), &QAction::triggered, q,
                         [this, id] { q->closeTab(id); });
        if (tabGroup) {
            if (isMain || tabBar->count() > 1)
                QObject::connect(menu->addAction(TabArea::tr("Move to New Window")), &QAction::triggered, q,
                                 [this, id] { emit q->detachRequested(id); });
            if (!isMain)
                QObject::connect(menu->addAction(TabArea::tr("Move to Main Window")), &QAction::triggered, q,
                                 [this, id] { emit q->moveToMainRequested(id); });
            menu->addSeparator();
            if (BrowserOpener *opener = services.web.opener)
                QObject::connect(menu->addAction(opener->actionText()), &QAction::triggered, q,
                                 [this, id] { services.actions.openInBrowser(id); });
            QObject::connect(menu->addAction(TabArea::tr("Copy All Addresses")), &QAction::triggered, q,
                             [this, id] { services.actions.copyAllAddresses(id); });
            menu->addSeparator();
            QObject::connect(menu->addAction(TabArea::tr("Edit Tab Group…")), &QAction::triggered, q,
                             [this, id] { services.actions.editTabGroup(id); });
        }
        menu->popup(globalPos);
    }

    // The window's tab shortcuts, acting on the current tab group. See
    // docs/plans/m3-tabs-and-pages.md#shortcuts. On macOS Qt's Ctrl is
    // Command and Meta is Control.
    void addShortcuts()
    {
        const auto add = [this](const QString &name, const QString &text, const QList<QKeySequence> &keys,
                                std::function<void(TabGroupView *)> command) {
            auto *action = new QAction(text, q);
            action->setObjectName(name);
            action->setShortcuts(keys);
            action->setShortcutContext(Qt::WindowShortcut);
            QObject::connect(action, &QAction::triggered, q, [this, command] {
                if (TabGroupView *view = q->currentTabGroupView())
                    command(view);
            });
            q->addAction(action);
        };
#ifdef Q_OS_MACOS
        const QList<QKeySequence> nextKeys{QKeySequence(Qt::META | Qt::Key_Tab),
                                           QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)};
        const QList<QKeySequence> previousKeys{QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Tab),
                                               QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_Backtab),
                                               QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)};
#else
        const QList<QKeySequence> nextKeys{QKeySequence(Qt::CTRL | Qt::Key_Tab),
                                           QKeySequence(Qt::CTRL | Qt::Key_PageDown)};
        // Shift+Tab arrives as Backtab on some systems.
        const QList<QKeySequence> previousKeys{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab),
                                               QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab),
                                               QKeySequence(Qt::CTRL | Qt::Key_PageUp)};
#endif
        add(QStringLiteral("newPageAction"), TabArea::tr("New Web Page"), {QKeySequence(Qt::CTRL | Qt::Key_T)},
            [](TabGroupView *view) { view->addBlankPage(); });
        // Without asking when Shift is held: EntityActions reads the keys.
        add(QStringLiteral("closeTabAction"), TabArea::tr("Close Tab"), {QKeySequence(Qt::CTRL | Qt::Key_W)},
            [](TabGroupView *view) { view->closeCurrent(); });
        add(QStringLiteral("closeTabNowAction"), TabArea::tr("Close Tab Without Asking"),
            {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W)}, [](TabGroupView *view) { view->closeCurrent(); });
        add(QStringLiteral("keepAction"), TabArea::tr("Keep"), {QKeySequence(Qt::CTRL | Qt::Key_S)},
            [](TabGroupView *view) { view->keepCurrent(); });
        add(QStringLiteral("nextTabAction"), TabArea::tr("Next Tab"), nextKeys,
            [](TabGroupView *view) { view->selectNext(); });
        add(QStringLiteral("previousTabAction"), TabArea::tr("Previous Tab"), previousKeys,
            [](TabGroupView *view) { view->selectPrevious(); });
        for (int n = 1; n <= 9; ++n) {
            // Ctrl+9 is the last tab.
            const int index = n == 9 ? -1 : n - 1;
            add(QStringLiteral("selectTab%1Action").arg(n),
                n == 9 ? TabArea::tr("Last Tab") : TabArea::tr("Tab %1").arg(n),
                {QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_0 + n))},
                [index](TabGroupView *view) { view->selectIndex(index); });
        }
    }
};

TabArea::TabArea(PageServices &services, bool isMain, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, services, isMain))
{
    d->tabBar = new TopTabBar(this);
    d->tabBar->setObjectName(QStringLiteral("topTabBar"));
    d->pages = new QStackedWidget(this);
    d->pages->setObjectName(QStringLiteral("pages"));
    // A detached window closes when it is empty, so only the main window
    // shows the empty state's text.
    d->emptyLabel = new QLabel(isMain ? tr("Open a tab group from the sidebar.") : QString());
    d->emptyLabel->setObjectName(QStringLiteral("emptyLabel"));
    d->emptyLabel->setAlignment(Qt::AlignCenter);
    d->emptyLabel->setEnabled(false);   // dimmed
    d->pages->addWidget(d->emptyLabel);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->tabBar);
    layout->addWidget(d->pages, 1);

    connect(d->tabBar, &QTabBar::currentChanged, this, [this] {
        d->showCurrent();
        emit tabsChanged();
    });
    connect(d->tabBar, &QTabBar::tabMoved, this, [this] { emit tabsChanged(); });
    connect(d->tabBar, &QTabBar::tabCloseRequested, this, [this](int index) { closeTab(d->tabBar->idAt(index)); });
    connect(d->tabBar, &TopTabBar::menuRequested, this,
            [this](int index, const QPoint &globalPos) { d->showMenu(index, globalPos); });
    connect(d->tabBar, &TopTabBar::detachRequested, this, [this](int index) {
        const QString id = d->tabBar->idAt(index);
        if (isTabGroupId(id) && tabGroupView(id))
            emit detachRequested(id);
    });
    // An item dropped on a tab group's top tab goes to the end of it.
    connect(d->tabBar, &TopTabBar::itemDropped, this, [this](int index, const QString &itemId) {
        const QString id = d->tabBar->idAt(index);
        if (isTabGroupId(id) && !itemId.isEmpty())
            d->services.actions.moveItem(itemId, id, QString());
    });
    d->addShortcuts();
}

TabArea::~TabArea()
{
    // The views' signals reach lambdas that read d.
    for (QWidget *view : std::as_const(d->views))
        QObject::disconnect(view, nullptr, this, nullptr);
}

TopTabBar *TabArea::tabBar() const { return d->tabBar; }

TabGroupView *TabArea::openTabGroup(const QString &tabGroupId, const QString &itemId)
{
    if (auto *view = tabGroupView(tabGroupId)) {
        setCurrentTab(tabGroupId);
        view->setCurrentItem(itemId);
        return view;
    }
    // A tab group of a task in the trash does not open.
    const TabGroup *tabGroup = d->services.model.tabGroup(tabGroupId);
    const Task *task = d->services.model.taskOfTabGroup(tabGroupId);
    if (!tabGroup || !task || d->services.model.taskInTrash(task->id) || !isTabGroupId(tabGroupId))
        return nullptr;
    auto *view = new TabGroupView(d->services, tabGroupId);
    view->setCurrentItem(itemId);
    addTab(tabGroupId, view, QIcon(), displaynames::tabGroupName(*tabGroup));
    return view;
}

void TabArea::addTab(const QString &id, QWidget *view, const QIcon &icon, const QString &text)
{
    if (id.isEmpty() || !view || d->views.contains(id))
        return;
    d->views.insert(id, view);
    d->pages->addWidget(view);
    d->connectView(id, view);
    const int index = d->tabBar->currentIndex() + 1;
    {
        // The tab's id is set before anyone reads it.
        const QSignalBlocker blocker(d->tabBar);
        d->tabBar->insertTab(index, icon, text);
        d->tabBar->setTabData(index, id);
        d->tabBar->setCurrentIndex(index);
    }
    // QTabBar does not update its size hint while it is hidden.
    d->tabBar->updateGeometry();
    d->updateTab(id);
    d->showCurrent();
    emit tabsChanged();
}

// Closing a tab drops its view. Nothing in the workspace changes. The view is
// deleted later, since it may be the one asking to close.
void TabArea::closeTab(const QString &id)
{
    if (d->tabBar->indexOfTab(id) < 0 && !d->views.contains(id))
        return;
    if (QWidget *view = d->removeTab(id))
        view->deleteLater();
    d->tabLeft();
}

QWidget *TabArea::takeTab(const QString &id)
{
    if (!d->views.contains(id))
        return nullptr;
    QWidget *view = d->removeTab(id);
    view->setParent(nullptr);
    d->tabLeft();
    return view;
}

void TabArea::closeAll()
{
    while (d->tabBar->count() > 0)
        closeTab(d->tabBar->idAt(d->tabBar->count() - 1));
}

QStringList TabArea::openTabs() const
{
    QStringList ids;
    for (int i = 0; i < d->tabBar->count(); ++i)
        ids << d->tabBar->idAt(i);
    return ids;
}

QString TabArea::currentTab() const { return d->tabBar->idAt(d->tabBar->currentIndex()); }

void TabArea::setCurrentTab(const QString &id)
{
    const int index = d->tabBar->indexOfTab(id);
    if (index >= 0)
        d->tabBar->setCurrentIndex(index);
}

QWidget *TabArea::view(const QString &id) const { return d->views.value(id); }

TabGroupView *TabArea::tabGroupView(const QString &id) const
{
    return qobject_cast<TabGroupView *>(d->views.value(id));
}

void TabArea::savePending()
{
    for (const QString &id : openTabs())
        if (TabGroupView *view = tabGroupView(id))
            view->savePending();
}

TabGroupView *TabArea::currentTabGroupView() const { return tabGroupView(currentTab()); }

// The top tabs' dots take the dark values of Chrome's colours in dark mode.
// A change of the application palette reaches changeEvent() as PaletteChange.
// Setting a tab's icon does not change the area's palette, so this does not
// loop.
void TabArea::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        for (int i = 0; i < d->tabBar->count(); ++i)
            d->updateTab(d->tabBar->idAt(i));
    }
    QWidget::changeEvent(event);
}

} // namespace mirantepages
