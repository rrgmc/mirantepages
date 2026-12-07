#include "ui/TabGroupView.h"

#include "core/GroupColours.h"
#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/DisplayNames.h"
#include "ui/ItemPlaceholder.h"
#include "ui/LineIcons.h"
#include "ui/PageServices.h"
#include "ui/TabStrip.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QEvent>
#include <QHBoxLayout>
#include <QHash>
#include <QSet>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QVBoxLayout>

namespace mirantepages {

struct TabGroupView::Private {
    Private(TabGroupView *q, PageServices &services, const QString &tabGroupId)
        : q(q), services(services), model(services.model), kinds(services.kinds), tabGroupId(tabGroupId)
    {
    }

    TabGroupView *q;
    PageServices &services;
    const Model &model;
    const KindRegistry &kinds;
    const QString tabGroupId;
    // Where the tab group was at the last sync, to know which signals concern it.
    QString taskId;
    QString projectId;
    QString groupId;
    // What the top tab shows: the tab group's name and colour, and the names
    // above it for the tooltip.
    QStringList shown;
    QString currentItem;
    bool removed = false;
    bool checkQueued = false;   // gone from every task: checked again on the next turn

    QWidget *header = nullptr;
    TabStrip *strip = nullptr;
    QStackedWidget *stack = nullptr;
    QHash<QString, ItemPlaceholder *> views;   // by item id

    QIcon iconOf(const ItemKind *kind) const { return lineIcon(kind ? kind->iconName() : QStringLiteral("unknown")); }

    // Sets the header's palette only when its colour differs, so a palette
    // change does not lead to another.
    void tint()
    {
        const QColor colour(groupcolours::ofTabGroup(model, tabGroupId));
        const QPalette app = QApplication::palette();
        const QColor wanted = tints::mix(app.color(QPalette::Window),
                                         colour.isValid() ? colour : app.color(QPalette::Highlight),
                                         tints::itemStripStrength);
        if (header->autoFillBackground() && header->palette().color(QPalette::Window) == wanted)
            return;
        tints::tintHeader(header, tints::itemStripStrength, colour);
    }

    // Matches the tabs and views to the tab group's items by id: tabs of
    // items that are gone are removed with their views, the others are moved
    // into the items' order, and new items get a tab and a view. The views of
    // items that remain are kept. See docs/architecture.md#data-flow.
    void sync()
    {
        if (removed)
            return;
        const TabGroup *tabGroup = model.tabGroup(tabGroupId);
        const Task *task = model.taskOfTabGroup(tabGroupId);
        // Gone from every task: a move made elsewhere may arrive as two task
        // files, the source first. The view keeps its tabs, and closes on the
        // next turn of the event loop only if the tab group is still gone.
        if (!tabGroup || !task) {
            if (!checkQueued) {
                checkQueued = true;
                QMetaObject::invokeMethod(q, [this] { checkGone(); }, Qt::QueuedConnection);
            }
            return;
        }
        // A tab group whose task, or its project, goes to the trash closes,
        // as docs/ui.md#trash says.
        if (model.taskInTrash(task->id)) {
            remove();
            return;
        }
        const Project *project = model.project(task->projectId);
        const Group *group = project ? model.group(project->groupId) : nullptr;
        taskId = task->id;
        projectId = project ? project->id : QString();
        groupId = group ? group->id : QString();

        {
            // The strip's current tab is read once, at the end.
            const QSignalBlocker blocker(strip);
            const QStringList before = tabItems();
            QSet<QString> wanted;
            for (const Item &item : tabGroup->items)
                wanted.insert(item.id);
            for (int i = strip->count() - 1; i >= 0; --i) {
                const QString id = strip->itemAt(i);
                if (wanted.contains(id))
                    continue;
                strip->removeTab(i);
                if (ItemPlaceholder *view = views.take(id)) {
                    stack->removeWidget(view);
                    delete view;
                }
            }
            for (int i = 0; i < int(tabGroup->items.size()); ++i) {
                const Item &item = tabGroup->items[size_t(i)];
                const ItemKind *kind = kinds.find(item.kind);
                const int at = strip->indexOfItem(item.id);
                if (at < 0) {
                    strip->insertTab(i, iconOf(kind), displaynames::itemTitle(item, kind));
                    strip->setTabData(i, item.id);
                    auto *view = new ItemPlaceholder(item, kind);
                    views.insert(item.id, view);
                    stack->addWidget(view);
                    continue;
                }
                if (at != i)
                    strip->moveTab(at, i);
                strip->setTabIcon(i, iconOf(kind));
                strip->setTabText(i, displaynames::itemTitle(item, kind));
                views.value(item.id)->setItem(item, kind);
            }
            keepCurrent(before, wanted);
        }
        showCurrent();
        tint();

        const QStringList now{tabGroup->name, tabGroup->colour, group ? group->name : QString(),
                              project ? project->name : QString(), task->title};
        if (now != shown) {
            const bool first = shown.isEmpty();
            shown = now;
            if (!first)
                emit q->tabGroupChanged();
        }
    }

    void remove()
    {
        removed = true;
        emit q->tabGroupRemoved();
    }

    void checkGone()
    {
        checkQueued = false;
        if (removed)
            return;
        if (model.taskOfTabGroup(tabGroupId))
            sync();
        else
            remove();
    }

    QStringList tabItems() const
    {
        QStringList ids;
        for (int i = 0; i < strip->count(); ++i)
            ids << strip->itemAt(i);
        return ids;
    }

    // Keeps the current item current. When it is gone, the tab after it in
    // the order before the change becomes current, else the one before it,
    // else the first.
    void keepCurrent(const QStringList &before, const QSet<QString> &wanted)
    {
        if (strip->count() == 0)
            return;
        QString next;
        const int at = int(before.indexOf(currentItem));
        if (wanted.contains(currentItem)) {
            next = currentItem;
        } else if (at >= 0) {
            for (int i = at + 1; i < before.size() && next.isEmpty(); ++i) {
                if (wanted.contains(before.at(i)))
                    next = before.at(i);
            }
            for (int i = at - 1; i >= 0 && next.isEmpty(); --i) {
                if (wanted.contains(before.at(i)))
                    next = before.at(i);
            }
        }
        const int index = strip->indexOfItem(next);
        strip->setCurrentIndex(index >= 0 ? index : 0);
    }

    // Shows the view of the strip's current tab, and reports a new current item.
    void showCurrent()
    {
        const QString id = strip->itemAt(strip->currentIndex());
        if (ItemPlaceholder *view = views.value(id))
            stack->setCurrentWidget(view);
        if (id != currentItem) {
            currentItem = id;
            emit q->currentItemChanged(id);
        }
    }
};

// M2's view, adapted to the M3 headers by task T0: every tab still shows an
// ItemPlaceholder.
TabGroupView::TabGroupView(PageServices &services, const QString &tabGroupId, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(this, services, tabGroupId))
{
    d->header = new QWidget(this);
    d->header->setObjectName(QStringLiteral("tabGroupHeader"));
    d->strip = new TabStrip(d->header);
    auto *headerLayout = new QHBoxLayout(d->header);
    headerLayout->setContentsMargins(6, 4, 6, 4);
    headerLayout->addWidget(d->strip, 1);

    d->stack = new QStackedWidget(this);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(d->header);
    layout->addWidget(d->stack, 1);

    connect(d->strip, &QTabBar::currentChanged, this, [this] { d->showCurrent(); });

    // Only the tab group's own task, project and group matter, but a task
    // that gains it, as when it moves, is found through the model.
    const Model &model = services.model;
    connect(&model, &Model::taskChanged, this, [this](const QString &id) {
        const Task *task = d->model.taskOfTabGroup(d->tabGroupId);
        if (id == d->taskId || (task && task->id == id))
            d->sync();
    });
    connect(&model, &Model::taskRemoved, this, [this](const QString &id) {
        if (id == d->taskId)
            d->sync();
    });
    const auto projectOrGroup = [this](const QString &id) {
        if (id == d->projectId || id == d->groupId)
            d->sync();
    };
    connect(&model, &Model::projectChanged, this, projectOrGroup);
    connect(&model, &Model::projectRemoved, this, projectOrGroup);
    connect(&model, &Model::groupChanged, this, projectOrGroup);
    connect(&model, &Model::groupRemoved, this, projectOrGroup);
    connect(&model, &Model::modelReset, this, [this] { d->sync(); });

    d->sync();
}

TabGroupView::~TabGroupView() = default;

QString TabGroupView::tabGroupId() const { return d->tabGroupId; }

QString TabGroupView::currentItemId() const { return d->currentItem; }

void TabGroupView::setCurrentItem(const QString &itemId)
{
    const int index = d->strip->indexOfItem(itemId);
    if (index >= 0)
        d->strip->setCurrentIndex(index);
}

TabStrip *TabGroupView::strip() const { return d->strip; }

QWidget *TabGroupView::header() const { return d->header; }

ItemView *TabGroupView::viewOf(const QString &itemId) const { return d->views.value(itemId); }

// Stubs from task T0 of the M3 plan.
ItemView *TabGroupView::currentView() const { return d->views.value(d->currentItem); }

int TabGroupView::temporaryCount() const { return 0; }

void TabGroupView::addBlankPage() {}

void TabGroupView::addMarkdownNote() {}

void TabGroupView::closeCurrent() {}

void TabGroupView::keepCurrent() {}

void TabGroupView::selectNext() {}

void TabGroupView::selectPrevious() {}

void TabGroupView::selectIndex(int) {}

void TabGroupView::pasteAddress() {}

void TabGroupView::openTemporaryTab(const QUrl &) {}

void TabGroupView::showEvent(QShowEvent *event) { QWidget::showEvent(event); }

// The header's tint is mixed into the application's window colour, so it is
// mixed again when the system changes between light and dark. Such a change
// reaches changeEvent() as PaletteChange; ApplicationPaletteChange is handled
// too, in case a later Qt delivers it.
void TabGroupView::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
        d->tint();
    QWidget::changeEvent(event);
}

} // namespace mirantepages
