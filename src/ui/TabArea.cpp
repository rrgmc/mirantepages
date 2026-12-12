// Adapted from mirante-core src/ui/MainWindow.cpp, its root tab bar and pages.
#include "ui/TabArea.h"

#include "bridge/BrowserOpener.h"
#include "core/Model.h"
#include "platform/Shortcuts.h"
#include "ui/Breadcrumb.h"
#include "core/GroupColours.h"
#include "ui/ColourDot.h"
#include "ui/DisplayNames.h"
#include "ui/EntityActions.h"
#include "ui/PageOwners.h"
#include "ui/PageServices.h"
#include "ui/SidebarModel.h"
#include "ui/TabGroupView.h"
#include "ui/Tints.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QHash>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QPair>
#include <QPointer>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

namespace mirantepages {

namespace {

bool isTabGroupId(const QString &id)
{
    return !id.isEmpty() && id != kInboxId && id != kTrashId && id != kFavoritesId && id != kRecentId;
}

} // namespace

struct TabArea::Private {
    Private(TabArea *q, PageServices &services) : q(q), services(services) {}

    TabArea *q;
    PageServices &services;
    PageOwners owners;              // set in services while the area lives
    PageOwners focusOwners;         // the same, for focus tab groups
    bool focusGroupsOpen = false;   // openAllFocusGroups() was called
    Breadcrumb *breadcrumb = nullptr;
    QHBoxLayout *row = nullptr;   // the breadcrumb
    QStackedWidget *pages = nullptr;
    QLabel *emptyLabel = nullptr;
    QHash<QString, QWidget *> views;   // by id: a TabGroupView, the InboxView, the FavoritesView, the RecentView or the TrashView
    QStringList order;                 // the open ids, in the order opened
    QString current;                   // the shown id; empty for none
    // The breadcrumb of a view that is not a tab group, such as the Inbox.
    QHash<QString, QPair<QIcon, QString>> labels;

    // Whether the id's open view shows a focus tab group.
    bool isFocusView(const QString &id) const
    {
        auto *view = qobject_cast<TabGroupView *>(views.value(id));
        return view && view->source() == TabGroupView::Source::Focus;
    }

    // Adds a view, shown or left hidden behind the shown one.
    void insertView(const QString &id, QWidget *view, const QIcon &icon, const QString &text, bool show)
    {
        views.insert(id, view);
        order << id;
        if (!qobject_cast<TabGroupView *>(view))
            labels.insert(id, {icon, text});
        pages->addWidget(view);
        connectView(id, view);
        if (show) {
            current = id;
            showCurrent();
        }
        emit q->tabsChanged();
    }

    // A focus tab group's view, hidden, with its pages loading.
    void openHiddenFocusGroup(const QString &id)
    {
        if (views.contains(id) || !services.model.focusGroup(id))
            return;
        auto *view = new TabGroupView(services, id, TabGroupView::Source::Focus);
        insertView(id, view, {}, {}, false);
        view->startLoading();
    }

    // The breadcrumb's Close on a focus tab group: the empty state shows,
    // and the view stays, with its pages loaded.
    void hide(const QString &id)
    {
        if (current != id)
            return;
        current.clear();
        showCurrent();
        emit q->tabsChanged();
    }

    // Shows the current view, or the empty state, and its breadcrumb.
    void showCurrent()
    {
        QWidget *view = views.value(current);
        pages->setCurrentWidget(view ? view : emptyLabel);
        updateBreadcrumb();
    }

    // A tab group's group, project and task, then the tab group with its
    // colour as a dot. A task with a colour shows it as a square. Any other
    // view shows its own icon and name. A tab group's breadcrumb sits on a
    // band of its group's colour, as its item tab strip does, and its name
    // on a chip of its own colour. A focus tab group's has both in its own
    // colour. Any other view has neither.
    void updateBreadcrumb()
    {
        QList<Breadcrumb::Segment> segments;
        QColor band;
        QColor chip;
        if (isFocusView(current)) {
            if (const FocusGroup *group = services.model.focusGroup(current)) {
                // Its band and chip are both in its own colour, as its tab strip's tint is.
                const QColor colour = tints::tabGroupColour(group->colour, QApplication::palette());
                breadcrumb->setBandColour(colour);
                breadcrumb->setChipColour(colour);
                breadcrumb->setFocusPath(current, group->name, colour);
                return;
            }
        } else if (isTabGroupId(current)) {
            if (const TabGroup *tabGroup = services.model.tabGroup(current)) {
                const Task *task = services.model.taskOfTabGroup(current);
                const Project *project = task ? services.model.project(task->projectId) : nullptr;
                const Group *group = project ? services.model.group(project->groupId) : nullptr;
                if (group)
                    segments.append({group->id, group->name, {}});
                if (project)
                    segments.append({project->id, project->name, {}});
                if (task)
                    segments.append({task->id, task->title,
                                     groupcolours::isValid(task->colour) ? colourSquare(QColor(task->colour))
                                                                         : QIcon()});
                chip = tints::tabGroupColour(tabGroup->colour, QApplication::palette());
                segments.append({current, displaynames::tabGroupName(*tabGroup), colourDot(chip)});
                band = QColor(groupcolours::ofTabGroup(services.model, current));
                if (!band.isValid())
                    band = QApplication::palette().color(QPalette::Highlight);
            }
        } else if (!current.isEmpty()) {
            const QPair<QIcon, QString> label = labels.value(current);
            segments.append({current, label.second, label.first});
        }
        breadcrumb->setBandColour(band);
        breadcrumb->setChipColour(chip);
        breadcrumb->setSegments(segments);
    }

    // The tab group view reports its changes to the area.
    void connectView(const QString &id, QWidget *view)
    {
        auto *tabGroupView = qobject_cast<TabGroupView *>(view);
        if (!tabGroupView)
            return;
        QObject::connect(tabGroupView, &TabGroupView::tabGroupChanged, q, [this, id] {
            if (id == current)
                updateBreadcrumb();
        });
        // The view may say so in a queued call, right after it was added.
        // Only the view still open under the id closes.
        const QPointer<TabGroupView> guarded(tabGroupView);
        QObject::connect(tabGroupView, &TabGroupView::tabGroupRemoved, q, [this, id, guarded] {
            if (guarded && views.value(id) == guarded.data())
                q->closeTab(id);
        });
        QObject::connect(tabGroupView, &TabGroupView::currentItemChanged, q, [this, id] {
            if (id == current)
                emit q->tabsChanged();
        });
        // Show in Sidebar in a focus tab group's tab menu.
        QObject::connect(tabGroupView, &TabGroupView::revealRequested, q, &TabArea::revealRequested);
    }

    // A left click on a segment reveals it in the sidebar: the group,
    // project or task, and for the last one what is shown, as Show in
    // Sidebar does. The menu opens only on a right click.
    void segmentClicked(int index)
    {
        const QList<Breadcrumb::Segment> segments = breadcrumb->segments();
        if (index < 0 || index >= segments.size())
            return;
        if (index < segments.size() - 1)
            emit q->revealRequested(segments[index].id);
        else if (!current.isEmpty())
            emit q->revealRequested(current);
    }

    // The menu of what is shown.
    void showMenu(const QPoint &globalPos)
    {
        const QString id = current;
        if (id.isEmpty())
            return;
        const bool focus = isFocusView(id);
        const bool tabGroup = !focus && isTabGroupId(id) && qobject_cast<TabGroupView *>(views.value(id));
        auto *menu = new QMenu(q);
        menu->setObjectName(QStringLiteral("breadcrumbMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        // Each command reads the id again: the view may have gone meanwhile.
        if (focus) {
            QObject::connect(menu->addAction(TabArea::tr("Show in Sidebar")), &QAction::triggered, q,
                             [this, id] { emit q->revealRequested(id); });
            menu->addSeparator();
            if (BrowserOpener *opener = services.web.opener)
                QObject::connect(menu->addAction(opener->actionText()), &QAction::triggered, q,
                                 [this, id] { services.actions.openFocusGroupInBrowser(id); });
            QObject::connect(menu->addAction(TabArea::tr("Copy All Addresses")), &QAction::triggered, q,
                             [this, id] { services.actions.copyFocusGroupAddresses(id); });
            menu->addSeparator();
            QObject::connect(menu->addAction(TabArea::tr("Edit Focus Tab Group…")), &QAction::triggered, q,
                             [this, id] { services.actions.editFocusGroup(id); });
            menu->addSeparator();
            QObject::connect(menu->addAction(TabArea::tr("Close")), &QAction::triggered, q,
                             [this, id] { hide(id); });
            menu->popup(globalPos);
            return;
        }
        if (tabGroup) {
            QObject::connect(menu->addAction(TabArea::tr("Show in Sidebar")), &QAction::triggered, q,
                             [this, id] { emit q->revealRequested(id); });
            menu->addSeparator();
            if (BrowserOpener *opener = services.web.opener)
                QObject::connect(menu->addAction(opener->actionText()), &QAction::triggered, q,
                                 [this, id] { services.actions.openInBrowser(id); });
            QObject::connect(menu->addAction(TabArea::tr("Copy All Addresses")), &QAction::triggered, q,
                             [this, id] { services.actions.copyAllAddresses(id); });
            menu->addSeparator();
            QObject::connect(menu->addAction(TabArea::tr("Edit Tab Group…")), &QAction::triggered, q,
                             [this, id] { services.actions.editTabGroup(id); });
            menu->addSeparator();
        }
        QObject::connect(menu->addAction(TabArea::tr("Close")), &QAction::triggered, q,
                         [this, id] { q->closeTab(id); });
        menu->popup(globalPos);
    }

    // The window's tab shortcuts, acting on the shown tab group. See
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
        const QList<QKeySequence> nextKeys = platform::nextTabKeys();
        const QList<QKeySequence> previousKeys = platform::previousTabKeys();
        add(QStringLiteral("newPageAction"), TabArea::tr("New Web Page"), {QKeySequence(Qt::CTRL | Qt::Key_T)},
            [](TabGroupView *view) { view->addBlankPage(); });
        // Closes the selected temporary tabs; an item's tab stays, except in a
        // focus tab group, where it closes by removing its reference.
        add(QStringLiteral("closeTabAction"), TabArea::tr("Close Tab"), {QKeySequence(Qt::CTRL | Qt::Key_W)},
            [](TabGroupView *view) { view->closeCurrent(); });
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

TabArea::TabArea(PageServices &services, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, services))
{
    // The views it opens hand pages to each other through it.
    if (!services.owners)
        services.owners = &d->owners;
    if (!services.focusOwners)
        services.focusOwners = &d->focusOwners;
    d->breadcrumb = new Breadcrumb(this);
    d->breadcrumb->setObjectName(QStringLiteral("breadcrumb"));
    d->pages = new QStackedWidget(this);
    d->pages->setObjectName(QStringLiteral("pages"));
    d->emptyLabel = new QLabel(tr("Open a tab group from the sidebar."));
    d->emptyLabel->setObjectName(QStringLiteral("emptyLabel"));
    d->emptyLabel->setAlignment(Qt::AlignCenter);
    d->emptyLabel->setEnabled(false);   // dimmed
    d->pages->addWidget(d->emptyLabel);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    d->row = new QHBoxLayout;
    d->row->setContentsMargins(0, 0, 0, 0);
    d->row->setSpacing(0);
    d->row->addWidget(d->breadcrumb, 1);
    layout->addLayout(d->row);
    layout->addWidget(d->pages, 1);

    connect(d->breadcrumb, &Breadcrumb::segmentClicked, this, [this](int index) { d->segmentClicked(index); });
    connect(d->breadcrumb, &Breadcrumb::menuRequested, this,
            [this](const QPoint &globalPos) { d->showMenu(globalPos); });
    // Renames and moves of the shown tab group's group, project or task.
    const Model &model = services.model;
    const auto update = [this] { d->updateBreadcrumb(); };
    connect(&model, &Model::groupChanged, this, update);
    connect(&model, &Model::projectChanged, this, update);
    connect(&model, &Model::taskChanged, this, update);
    connect(&model, &Model::modelReset, this, update);
    // A focus tab group added gets its view at once, once they are open. A
    // removed one's view closes itself, after its queued check.
    connect(&model, &Model::focusGroupAdded, this, [this](const QString &id) {
        if (d->focusGroupsOpen)
            d->openHiddenFocusGroup(id);
    });
    d->addShortcuts();
    d->showCurrent();
}

TabArea::~TabArea()
{
    // The views' signals reach lambdas that read d.
    for (QWidget *view : std::as_const(d->views))
        QObject::disconnect(view, nullptr, this, nullptr);
    // The views are deleted after d, with the area's children: they must not
    // reach its PageOwners any more.
    if (d->services.owners == &d->owners)
        d->services.owners = nullptr;
    if (d->services.focusOwners == &d->focusOwners)
        d->services.focusOwners = nullptr;
}

Breadcrumb *TabArea::breadcrumb() const { return d->breadcrumb; }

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
    addTab(tabGroupId, view);
    return view;
}

TabGroupView *TabArea::openFocusGroup(const QString &focusGroupId, const QString &itemId)
{
    if (d->isFocusView(focusGroupId)) {
        auto *view = tabGroupView(focusGroupId);
        setCurrentTab(focusGroupId);
        view->setCurrentItem(itemId);
        return view;
    }
    if (!d->services.model.focusGroup(focusGroupId) || d->views.contains(focusGroupId))
        return nullptr;
    auto *view = new TabGroupView(d->services, focusGroupId, TabGroupView::Source::Focus);
    view->setCurrentItem(itemId);
    addTab(focusGroupId, view);
    view->startLoading();
    return view;
}

void TabArea::openAllFocusGroups()
{
    d->focusGroupsOpen = true;
    for (const FocusGroup *group : d->services.model.focusGroups())
        d->openHiddenFocusGroup(group->id);
}

void TabArea::addTab(const QString &id, QWidget *view, const QIcon &icon, const QString &text)
{
    if (id.isEmpty() || !view || d->views.contains(id))
        return;
    d->insertView(id, view, icon, text, true);
}

// Closing drops the view. Nothing in the workspace changes. The view is
// deleted later, since it may be the one asking to close.
void TabArea::closeTab(const QString &id)
{
    QWidget *view = d->views.take(id);
    if (!view)
        return;
    d->order.removeAll(id);
    d->labels.remove(id);
    QObject::disconnect(view, nullptr, this, nullptr);
    d->pages->removeWidget(view);
    view->hide();
    view->deleteLater();
    if (d->current == id)
        d->current.clear();
    d->showCurrent();
    emit tabsChanged();
}

void TabArea::hideCurrent()
{
    if (!d->current.isEmpty())
        d->hide(d->current);
}

void TabArea::closeAll()
{
    while (!d->order.isEmpty())
        closeTab(d->order.constLast());
}

QStringList TabArea::openTabs() const { return d->order; }

QString TabArea::currentTab() const { return d->current; }

void TabArea::setCurrentTab(const QString &id)
{
    if (!d->views.contains(id) || id == d->current)
        return;
    d->current = id;
    d->showCurrent();
    emit tabsChanged();
}

QWidget *TabArea::view(const QString &id) const { return d->views.value(id); }

TabGroupView *TabArea::tabGroupView(const QString &id) const
{
    return qobject_cast<TabGroupView *>(d->views.value(id));
}

void TabArea::savePending()
{
    for (const QString &id : std::as_const(d->order))
        if (TabGroupView *view = tabGroupView(id))
            view->savePending();
}

TabGroupView *TabArea::currentTabGroupView() const { return tabGroupView(d->current); }

ItemView *TabArea::itemView(const QString &itemId) const
{
    for (const QString &id : std::as_const(d->order)) {
        if (TabGroupView *view = tabGroupView(id)) {
            if (ItemView *page = view->viewOf(itemId))
                return page;
        }
    }
    return nullptr;
}

// The breadcrumb's dot takes the dark values of Chrome's colours in dark
// mode. A change of the application palette reaches changeEvent() as
// PaletteChange. Setting a button's icon does not change the area's palette,
// so this does not loop.
void TabArea::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        d->updateBreadcrumb();
    QWidget::changeEvent(event);
}

} // namespace mirantepages
