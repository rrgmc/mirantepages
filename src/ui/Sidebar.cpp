// Adapted from mirante-core src/ui/Sidebar.cpp.
#include "ui/Sidebar.h"

#include "core/Model.h"
#include "platform/Shortcuts.h"
#include "ui/FrameColour.h"
#include "ui/LineIcons.h"
#include "ui/SidebarDelegate.h"
#include "ui/SidebarModel.h"
#include "ui/SidebarTree.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMenu>
#include <QScopeGuard>
#include <QSet>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace mirantepages {

namespace {

// How much of the window text colour darkens the sidebar's background.
constexpr qreal backgroundStrength = 0.04;

// The tree's indentation per level, tighter than Mirante's 20 pixels: the
// tree is two levels deeper than Mirante's, with tab groups and their pages.
// Qt 6.10's Windows 11 style indents 30 pixels, which makes a deep tree wide.
constexpr int treeIndentation = 16;

// A light grey behind the whole sidebar, a little darker than the window, as
// in macOS sidebars, or the window colour of Settings a little darker. It is
// mixed from the application's palette, so making it again when that palette
// changes replaces it instead of adding to it. Only the roles it sets are
// resolved, so the children inherit those.
QPalette sidebarPalette(const QColor &frame)
{
    const QPalette base = framecolour::palette(QApplication::palette(), frame);
    QPalette palette;
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        palette.setColor(group, QPalette::Window,
                         tints::mix(base.color(group, QPalette::Window), base.color(group, QPalette::WindowText),
                                    backgroundStrength));
        if (!frame.isValid())
            continue;
        for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::PlaceholderText,
                                QPalette::Highlight, QPalette::HighlightedText})
            palette.setColor(group, role, base.color(group, role));
    }
    return palette;
}

// Sets the palette in one call, and only when it differs, since setting it
// sends another PaletteChange. Clearing it first would not do: Qt sends that
// event before it tells the children, so they would end up with the cleared
// palette and not with the one set in answer to the event.
void applyBackground(QWidget *sidebar, const QColor &frame)
{
    const QPalette palette = sidebarPalette(frame);
    const QPalette now = sidebar->palette();
    bool changed = now.resolveMask() != palette.resolveMask();
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (const auto role : {QPalette::Window, QPalette::WindowText, QPalette::Text, QPalette::ButtonText,
                                QPalette::PlaceholderText, QPalette::Highlight, QPalette::HighlightedText})
            changed = changed || (palette.isBrushSet(group, role) && now.color(group, role) != palette.color(group, role));
    }
    if (changed)
        sidebar->setPalette(palette);
}

QToolButton *headerButton(QWidget *parent, const QString &objectName, const QString &icon, const QString &text)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setIcon(lineIcon(icon));
    button->setText(text);
    button->setToolTip(text);
    button->setAutoRaise(true);
    return button;
}

// The keys on the tree that act on its rows: Delete, and Backspace on macOS,
// remove the selected rows; F2 edits the current row; Alt+Up and Alt+Down
// move the selected rows; Ctrl+D marks their tasks done or active; Escape
// sends the focus to the page. When the row takes the key, the filter
// accepts its ShortcutOverride, so a menu shortcut on the same key does not
// take it while the tree has the focus.
class KeyFilter : public QObject {
public:
    // Whether the rows take the key; it acts on them only if act is true.
    using Handler = std::function<bool(int key, Qt::KeyboardModifiers modifiers, bool act)>;

    KeyFilter(QObject *parent, Handler handler) : QObject(parent), handler(std::move(handler)) {}

    static bool isRowKey(const QKeyEvent *event)
    {
        const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
        switch (event->key()) {
        case Qt::Key_Up:
        case Qt::Key_Down:
            return modifiers == Qt::AltModifier;
        case Qt::Key_D:
            return modifiers == Qt::ControlModifier;
        case Qt::Key_Escape:
            return modifiers == Qt::NoModifier;
        default:
            break;
        }
        if (modifiers & ~Qt::ShiftModifier)
            return false;
        switch (event->key()) {
        case Qt::Key_Delete:
        case Qt::Key_F2:
            return true;
        case Qt::Key_Backspace:
            return platform::backspaceDeletes();
        default:
            return false;
        }
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (isRowKey(key)) {
                const bool act = event->type() == QEvent::KeyPress;
                if (handler(key->key(), key->modifiers() & ~Qt::KeypadModifier, act)) {
                    event->accept();
                    return true;
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    Handler handler;
};

} // namespace

struct Sidebar::Private {
    const Model &model;
    SidebarModel *sidebarModel = nullptr;
    SidebarTree *tree = nullptr;
    QColor frameColour;   // invalid for the system's
    bool frameOnTree = true;

    // The tree takes the sidebar's colours, unless Settings leaves the
    // window colour off it: then the ones it has without a window colour.
    void applyTreeColours()
    {
        if (frameColour.isValid() && !frameOnTree)
            tree->setOwnBackground(sidebarPalette(QColor()));
        else
            tree->setOwnBackground(std::nullopt);
    }
    QToolButton *filter = nullptr;
    QToolButton *add = nullptr;
    QObject *keyFilter = nullptr;
    RowsMenuFiller menuFiller;
    FocusRowsMenuFiller focusMenuFiller;
    MenuFiller addMenuFiller;

    // Expansion survives a reset of the model, by id. Groups and projects
    // start expanded, so the user's collapsed ones are kept; tasks and tab
    // groups start collapsed, so the expanded ones are kept.
    QSet<QString> collapsed;
    QSet<QString> expanded;
    // A row found again after a reset: its id, and for a FocusItem row its
    // focus tab group, since its id is its item's, whose home row indexOf()
    // finds.
    struct RowKey {
        QString id;
        QString focusGroupId;
    };
    // The current and the selected rows survive a reset of the model too.
    RowKey current;
    std::vector<RowKey> selected;
    // Whether every parent of the current row was expanded before the reset.
    bool currentShown = true;
    // What the page area shows: see Sidebar::setOpen().
    QString openId;
    QString openItemId;

    explicit Private(const Model &m) : model(m) {}

    SidebarModel::Kind kind(const QModelIndex &index) const
    {
        return SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());
    }

    QString id(const QModelIndex &index) const { return index.data(SidebarModel::IdRole).toString(); }

    // The focus tab group of a FocusItem row; empty for other rows.
    QString focusGroupIdOfItem(const QModelIndex &index) const
    {
        return kind(index) == SidebarModel::Kind::FocusItem
            ? index.data(SidebarModel::FocusGroupIdRole).toString()
            : QString();
    }

    RowKey key(const QModelIndex &index) const { return {id(index), focusGroupIdOfItem(index)}; }

    QModelIndex find(const RowKey &row) const
    {
        return row.focusGroupId.isEmpty() ? sidebarModel->indexOf(row.id)
                                          : sidebarModel->indexOfFocusItem(row.focusGroupId, row.id);
    }

    // The context menu of rows. FocusItem rows go to the FocusRowsMenuFiller,
    // with their focus tab group, which MainWindow sets to EntityActions'
    // fillRowsMenu(); without it, the RowsMenuFiller fills them without the
    // focus tab group's id.
    bool fillMenu(QMenu *menu, SidebarModel::Kind rowKind, const QStringList &rowIds,
                  const QString &focusGroupId) const
    {
        if (rowKind == SidebarModel::Kind::FocusItem && focusMenuFiller) {
            focusMenuFiller(menu, rowKind, rowIds, focusGroupId);
            return true;
        }
        if (menuFiller) {
            menuFiller(menu, rowKind, rowIds);
            return true;
        }
        return false;
    }

    QStringList ids(const QModelIndexList &indexes) const
    {
        QStringList result;
        for (const QModelIndex &index : indexes)
            result << id(index);
        return result;
    }

    // The selected rows, in the tree's order.
    QModelIndexList selectedRows() const
    {
        QModelIndexList rows = tree->selectionModel()->selectedRows();
        SidebarModel::sortInTreeOrder(rows);
        return rows;
    }

    // Takes the rows under a collapsed row out of the selection, so commands
    // never act on rows out of sight.
    void deselectUnder(const QModelIndex &parent)
    {
        QItemSelection under;
        for (const QModelIndex &index : tree->selectionModel()->selectedIndexes()) {
            for (QModelIndex up = index.parent(); up.isValid(); up = up.parent()) {
                if (up == parent) {
                    under.select(index, index);
                    break;
                }
            }
        }
        if (under.isEmpty())
            return;
        tree->selectionModel()->select(under, QItemSelectionModel::Deselect);
        // Commits the deselection, so a later Shift+click, which replaces
        // the selection model's pending part, does not bring the rows back.
        tree->selectionModel()->select(QItemSelection(), QItemSelectionModel::Select);
    }

    // Puts the current row and the selection back after a reset, by id. The
    // tree's selection model leaves out the rows that are no longer shown.
    // The view scrolls to a new current row, and QTreeView::scrollTo() expands
    // the row's parents. A current row that was hidden before the reset must
    // not reopen the parents the user closed, so it is set without scrolling.
    void restoreSelection()
    {
        const bool autoScroll = tree->hasAutoScroll();
        tree->setAutoScroll(autoScroll && currentShown);
        const auto restoreAutoScroll = qScopeGuard([this, autoScroll] { tree->setAutoScroll(autoScroll); });
        const QModelIndex currentIndex = find(current);
        QItemSelection selection;
        for (const RowKey &row : std::as_const(selected)) {
            const QModelIndex index = find(row);
            if (index.isValid())
                selection.select(index, index);
        }
        if (selection.isEmpty()) {
            if (currentIndex.isValid())
                tree->selectionModel()->setCurrentIndex(currentIndex, QItemSelectionModel::ClearAndSelect);
            return;
        }
        if (currentIndex.isValid())
            tree->selectionModel()->setCurrentIndex(currentIndex, QItemSelectionModel::NoUpdate);
        tree->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
    }

    // Tints the row of the open item, else of the open tab group, focus tab
    // group, Inbox or Trash. The open item of a focus tab group is its
    // FocusItem row there. When a collapsed row hides it, that row takes the
    // tint: the nearest row the user can see. Nothing if it is not in the
    // tree, as for a closed task while closed tasks are hidden.
    void applyOpen()
    {
        QModelIndex index = openIndex();
        if (index.isValid()) {
            std::vector<QModelIndex> ancestors;
            for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
                ancestors.push_back(parent);
            for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it) {
                if (!tree->isExpanded(*it)) {
                    index = *it;
                    break;
                }
            }
        }
        tree->setOpenRow(index);
    }

    // The row of what the page area shows: the open item's row, its
    // FocusItem row in a focus tab group, else the row of the open tab
    // group, focus tab group, Inbox, Favorites or Trash. Invalid when it is
    // not in the tree.
    QModelIndex openIndex() const
    {
        QModelIndex index;
        if (!openItemId.isEmpty())
            index = model.focusGroup(openId) ? sidebarModel->indexOfFocusItem(openId, openItemId)
                                             : sidebarModel->indexOf(openItemId);
        if (!index.isValid() && !openId.isEmpty())
            index = sidebarModel->indexOf(openId);
        return index;
    }

    // An item's row under a focus tab group stands for the item's home row,
    // as the row's Show in Sidebar does. An Inbox entry's item has no home
    // row, so its row under the focus tab group stays.
    QModelIndex homeIndex(const QModelIndex &index) const
    {
        if (kind(index) != SidebarModel::Kind::FocusItem)
            return index;
        const QModelIndex home = sidebarModel->indexOf(id(index));
        return home.isValid() ? home : index;
    }

    // Expands the row's parents, selects it alone and scrolls to it.
    void revealIndex(const QModelIndex &index)
    {
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
            tree->expand(parent);
        // Selected alone, whatever keys are held.
        tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        tree->scrollTo(index);
    }

    static bool startsCollapsed(SidebarModel::Kind kind)
    {
        return kind == SidebarModel::Kind::Task || kind == SidebarModel::Kind::TabGroup
            || kind == SidebarModel::Kind::FocusGroup;
    }

    void applyExpansion(const QModelIndex &parent)
    {
        const int rows = sidebarModel->rowCount(parent);
        for (int row = 0; row < rows; ++row) {
            const QModelIndex index = sidebarModel->index(row, 0, parent);
            if (sidebarModel->rowCount(index) == 0)
                continue;
            const SidebarModel::Kind k = kind(index);
            const QString entityId = id(index);
            const bool expand = startsCollapsed(k) ? expanded.contains(entityId) : !collapsed.contains(entityId);
            if (tree->isExpanded(index) != expand)
                tree->setExpanded(index, expand);
            applyExpansion(index);
        }
    }

    // Calls fn for every entry of the given kind under parent. It does not
    // look inside the entries it finds.
    void forEach(SidebarModel::Kind wanted, const QModelIndex &parent,
                 const std::function<void(const QModelIndex &)> &fn)
    {
        for (int row = 0; row < sidebarModel->rowCount(parent); ++row) {
            const QModelIndex index = sidebarModel->index(row, 0, parent);
            if (kind(index) == wanted)
                fn(index);
            else
                forEach(wanted, index, fn);
        }
    }

    // Every row under parent, at all levels, that has rows of its own.
    // Parents come before their children.
    std::vector<QModelIndex> parentsUnder(const QModelIndex &parent) const
    {
        std::vector<QModelIndex> found;
        const std::function<void(const QModelIndex &)> collect = [&](const QModelIndex &up) {
            for (int row = 0; row < sidebarModel->rowCount(up); ++row) {
                const QModelIndex index = sidebarModel->index(row, 0, up);
                if (sidebarModel->rowCount(index) > 0) {
                    found.push_back(index);
                    collect(index);
                }
            }
        };
        collect(parent);
        return found;
    }

    // The row F5 and F6 act on: the current row, else the open row.
    QModelIndex focusedRow() const
    {
        if (tree->currentIndex().isValid())
            return tree->currentIndex();
        return openIndex();
    }

    // Alt+Up and Alt+Down: the selected rows, else the current one, move
    // past the sibling of their kind before the first or after the last of
    // them. They must share a parent. Whether they can move; they move only
    // if act is true.
    bool moveRows(Sidebar *sidebar, int step, bool act)
    {
        QModelIndexList rows = selectedRows();
        if (rows.isEmpty() && tree->currentIndex().isValid())
            rows = {tree->currentIndex()};
        if (rows.isEmpty())
            return false;
        const SidebarModel::Kind k = kind(rows.first());
        if (k == SidebarModel::Kind::Inbox || k == SidebarModel::Kind::Trash || k == SidebarModel::Kind::Favorites
            || k == SidebarModel::Kind::Recent || k == SidebarModel::Kind::Focus)
            return false;
        const QModelIndex parent = rows.first().parent();
        for (const QModelIndex &row : std::as_const(rows)) {
            if (row.parent() != parent)
                return false;
        }
        QModelIndexList siblings;
        for (int row = 0; row < sidebarModel->rowCount(parent); ++row) {
            const QModelIndex index = sidebarModel->index(row, 0, parent);
            if (kind(index) == k)
                siblings << index;
        }
        const qsizetype first = siblings.indexOf(rows.first());
        const qsizetype last = siblings.indexOf(rows.last());
        if (first < 0 || last < 0)
            return false;
        QString beforeId;
        if (step < 0) {
            if (first == 0)
                return false;
            beforeId = id(siblings.at(first - 1));
        } else {
            if (last + 1 >= siblings.size())
                return false;
            if (last + 2 < siblings.size())
                beforeId = id(siblings.at(last + 2));
        }
        if (!act)
            return true;
        const QString parentId = parent.isValid() ? id(parent) : QString();
        const QStringList moved = ids(rows);
        for (const QString &movedId : moved)
            emit sidebar->moveRequested(k, movedId, parentId, beforeId);
        if (tree->currentIndex().isValid())
            tree->scrollTo(tree->currentIndex());
        return true;
    }

    // Ctrl+D: the tasks of the selected rows, else of the current row, become
    // done, or active when they all are done or archived already. A task
    // that the filter then hides gives the selection to its next sibling,
    // else the one before, else its parent.
    bool toggleDone(Sidebar *sidebar, bool act)
    {
        QModelIndexList rows = selectedRows();
        if (rows.isEmpty() && tree->currentIndex().isValid())
            rows = {tree->currentIndex()};
        QStringList taskIds;
        bool allClosed = true;
        QModelIndex firstTask;
        for (const QModelIndex &row : std::as_const(rows)) {
            const QString taskId = row.data(SidebarModel::TaskIdRole).toString();
            if (taskId.isEmpty() || taskIds.contains(taskId))
                continue;
            taskIds << taskId;
            allClosed = allClosed && row.data(SidebarModel::ClosedRole).toBool();
            if (!firstTask.isValid())
                firstTask = sidebarModel->indexOf(taskId);
        }
        if (taskIds.isEmpty())
            return false;
        if (!act)
            return true;
        QString neighbourId;
        if (firstTask.isValid()) {
            QModelIndex neighbour = firstTask.siblingAtRow(firstTask.row() + 1);
            if (!neighbour.isValid() || taskIds.contains(id(neighbour)))
                neighbour = firstTask.siblingAtRow(firstTask.row() - 1);
            if (!neighbour.isValid() || taskIds.contains(id(neighbour)))
                neighbour = firstTask.parent();
            neighbourId = id(neighbour);
        }
        emit sidebar->tasksDoneRequested(taskIds, !allClosed);
        if (!sidebarModel->indexOf(taskIds.first()).isValid() && !neighbourId.isEmpty())
            sidebar->reveal(neighbourId);
        return true;
    }

    // Whether some entry of the given kind that has contents is open.
    bool anyExpanded(SidebarModel::Kind wanted)
    {
        bool found = false;
        forEach(wanted, {}, [&](const QModelIndex &index) {
            found = found || (sidebarModel->rowCount(index) > 0 && tree->isExpanded(index));
        });
        return found;
    }

    // Whether some entry of the given kind that has contents is closed.
    bool anyCollapsed(SidebarModel::Kind wanted)
    {
        bool found = false;
        forEach(wanted, {}, [&](const QModelIndex &index) {
            found = found || (sidebarModel->rowCount(index) > 0 && !tree->isExpanded(index));
        });
        return found;
    }
};

Sidebar::Sidebar(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>(model))
{
    // The tree takes the sidebar's grey as its background.
    setAutoFillBackground(true);
    applyBackground(this, QColor());

    d->sidebarModel = new SidebarModel(model, kinds, this);

    // Header, as in Mirante: the buttons, and the hide button at the right.
    // The workspace's name is in the window title.
    auto *hide = new QToolButton(this);
    hide->setObjectName(QStringLiteral("hideSidebar"));
    hide->setText(QStringLiteral("«"));
    hide->setToolTip(tr("Hide sidebar"));
    hide->setAutoRaise(true);
    connect(hide, &QToolButton::clicked, this, &Sidebar::hideRequested);

    d->filter = headerButton(this, QStringLiteral("showClosedTasks"), QStringLiteral("filter"),
                             tr("Show done and archived tasks"));
    d->filter->setCheckable(true);
    connect(d->filter, &QToolButton::toggled, this, &Sidebar::setShowClosedTasks);

    // Expand or collapse at once. A second press goes one level further:
    // expanding opens the projects first, then the tasks; collapsing closes
    // the tasks first, then the projects. Groups open and close by hand only.
    auto *expand = headerButton(this, QStringLiteral("expandAll"), QStringLiteral("expand-all"), tr("Expand all"));
    connect(expand, &QToolButton::clicked, this, &Sidebar::expandAll);
    auto *collapse =
        headerButton(this, QStringLiteral("collapseAll"), QStringLiteral("collapse-all"), tr("Collapse all"));
    connect(collapse, &QToolButton::clicked, this, &Sidebar::collapseAll);

    // The + button: a menu of what can be made, filled when it opens, for
    // the current row.
    d->add = headerButton(this, QStringLiteral("add"), QStringLiteral("add"), tr("New…"));
    d->add->setPopupMode(QToolButton::InstantPopup);
    auto *addMenu = new QMenu(d->add);
    addMenu->setObjectName(QStringLiteral("addMenu"));
    d->add->setMenu(addMenu);
    connect(addMenu, &QMenu::aboutToShow, this, [this, addMenu] {
        addMenu->clear();
        if (d->addMenuFiller)
            d->addMenuFiller(addMenu, currentKind(), currentId());
    });

    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 4, 4, 4);
    header->addWidget(d->add);
    header->addWidget(d->filter);
    header->addWidget(expand);
    header->addWidget(collapse);
    header->addStretch(1);
    header->addWidget(hide);

    // The tree.
    d->tree = new SidebarTree(this);
    d->tree->setModel(d->sidebarModel);
    d->tree->setItemDelegate(new SidebarDelegate(d->tree));
    d->tree->setHeaderHidden(true);
    d->tree->setIndentation(treeIndentation);
    d->tree->setFrameShape(QFrame::NoFrame);
    // Several shown rows of one kind can be selected, as in the system's
    // lists; SidebarTree keeps them to one kind. See decision 0040.
    d->tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // The selected rows are dragged among their siblings and onto their
    // parents, and Inbox entries onto tab groups. The model asks for the
    // move; see SidebarModel.
    d->tree->setDragEnabled(true);
    d->tree->setDragDropMode(QAbstractItemView::DragDrop);
    d->tree->setDefaultDropAction(Qt::MoveAction);
    d->tree->setDropIndicatorShown(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(d->tree, 1);

    // Expansion and the current row across resets.
    connect(d->tree, &QTreeView::collapsed, this, [this](const QModelIndex &index) {
        d->deselectUnder(index);
        if (Private::startsCollapsed(d->kind(index)))
            d->expanded.remove(d->id(index));
        else
            d->collapsed.insert(d->id(index));
        d->applyOpen();
    });
    connect(d->tree, &QTreeView::expanded, this, [this](const QModelIndex &index) {
        if (Private::startsCollapsed(d->kind(index)))
            d->expanded.insert(d->id(index));
        else
            d->collapsed.remove(d->id(index));
        d->applyOpen();
    });
    connect(d->sidebarModel, &QAbstractItemModel::modelAboutToBeReset, this, [this] {
        d->current = d->key(d->tree->currentIndex());
        d->currentShown = d->tree->isShown(d->tree->currentIndex());
        d->selected.clear();
        for (const QModelIndex &index : d->selectedRows())
            d->selected.push_back(d->key(index));
    });
    connect(d->sidebarModel, &QAbstractItemModel::modelReset, this, [this] {
        d->applyExpansion({});
        d->restoreSelection();
        d->applyOpen();
    });
    d->applyExpansion({});

    // Opening: a click on the Inbox, Favorites, the Trash, a tab group, a focus tab
    // group or an item, or Enter on it. A click with Ctrl or Shift only selects.
    // A click on a branch arrow only expands or collapses, and emits no click.
    const auto open = [this](const QModelIndex &index) {
        switch (d->kind(index)) {
        case SidebarModel::Kind::Inbox:
            emit inboxOpenRequested();
            break;
        case SidebarModel::Kind::Trash:
            emit trashOpenRequested();
            break;
        case SidebarModel::Kind::Favorites:
            emit favoritesOpenRequested();
            break;
        case SidebarModel::Kind::Recent:
            emit recentOpenRequested();
            break;
        case SidebarModel::Kind::TabGroup:
            emit tabGroupOpenRequested(d->id(index), {});
            break;
        case SidebarModel::Kind::Item:
            emit tabGroupOpenRequested(index.data(SidebarModel::TabGroupIdRole).toString(), d->id(index));
            break;
        case SidebarModel::Kind::FocusGroup:
            emit focusGroupOpenRequested(d->id(index), {});
            break;
        case SidebarModel::Kind::FocusItem:
            emit focusGroupOpenRequested(index.data(SidebarModel::FocusGroupIdRole).toString(), d->id(index));
            break;
        default:
            break;
        }
    };
    connect(d->tree, &QTreeView::clicked, this, [this, open](const QModelIndex &index) {
        if (!(d->tree->pressModifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier)))
            open(index);
    });
    connect(d->tree, &SidebarTree::enterPressed, this, open);

    // A double-click on an item edits it, as a double-click on its tab does;
    // on a FocusItem row too, which edits its item. Other rows keep
    // QTreeView's double-click, which expands or collapses.
    connect(d->tree, &SidebarTree::rowDoubleClicked, this, [this](const QModelIndex &index) {
        const SidebarModel::Kind kind = d->kind(index);
        if (kind == SidebarModel::Kind::Item || kind == SidebarModel::Kind::FocusItem)
            emit editRequested(SidebarModel::Kind::Item, d->id(index));
    });

    // The context menu of the selected rows when the row is one of them,
    // else of the row alone, filled by the menu filler. Nothing shows when it
    // stays empty.
    connect(d->tree, &SidebarTree::menuRequested, this, [this](const QModelIndex &index, const QPoint &globalPos) {
        if (!index.isValid() || (!d->menuFiller && !d->focusMenuFiller))
            return;
        // A row outside the selection becomes the selection, even when Qt
        // left the selection as it was, as for a right click with Shift.
        // setCurrentIndex() would read the keys held, and Ctrl+click is a
        // right click on macOS.
        if (!d->tree->selectionModel()->isSelected(index))
            d->tree->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
        const QStringList ids = d->ids(d->selectedRows());
        QMenu menu(this);
        if (!d->fillMenu(&menu, d->kind(index), ids, d->focusGroupIdOfItem(index)) || menu.isEmpty())
            return;
        menu.exec(globalPos);
    });

    // F2 acts on the current row, and Delete on the selected rows, unless
    // they are the Inbox, Favorites, the Trash or the Focus heading. F2 on a FocusItem
    // row edits its item; Delete takes the rows out of their focus tab group.
    d->keyFilter = new KeyFilter(d->tree, [this](int key, Qt::KeyboardModifiers, bool act) {
        switch (key) {
        case Qt::Key_Up:
        case Qt::Key_Down:
            return d->moveRows(this, key == Qt::Key_Up ? -1 : 1, act);
        case Qt::Key_D:
            return d->toggleDone(this, act);
        case Qt::Key_Escape:
            if (act)
                emit pageFocusRequested();
            return true;
        default:
            break;
        }
        QModelIndexList rows;
        if (key != Qt::Key_F2)
            rows = d->selectedRows();
        else if (d->tree->currentIndex().isValid())
            rows = {d->tree->currentIndex()};
        if (rows.isEmpty())
            return false;
        const SidebarModel::Kind kind = d->kind(rows.first());
        if (kind == SidebarModel::Kind::Inbox || kind == SidebarModel::Kind::Trash
            || kind == SidebarModel::Kind::Favorites
            || kind == SidebarModel::Kind::Recent
            || kind == SidebarModel::Kind::Focus)
            return false;
        if (!act)
            return true;
        if (key == Qt::Key_F2)
            emit editRequested(kind == SidebarModel::Kind::FocusItem ? SidebarModel::Kind::Item : kind,
                               d->id(rows.first()));
        else if (kind == SidebarModel::Kind::FocusItem)
            emit removeFromFocusRequested(d->focusGroupIdOfItem(rows.first()), d->ids(rows));
        else
            emit removeRequested(kind, d->ids(rows));
        return true;
    });
    d->tree->installEventFilter(d->keyFilter);
}

Sidebar::~Sidebar()
{
    // The children outlive d, so their signals must not reach it.
    delete d->keyFilter;
    d->filter->disconnect(this);
    d->add->menu()->disconnect(this);
    d->tree->disconnect(this);
    d->tree->selectionModel()->disconnect(this);
    d->sidebarModel->disconnect(this);
}

SidebarModel *Sidebar::model() const { return d->sidebarModel; }

SidebarTree *Sidebar::tree() const { return d->tree; }

void Sidebar::setShowClosedTasks(bool show)
{
    if (show == d->sidebarModel->showClosedTasks())
        return;
    d->sidebarModel->setShowClosedTasks(show);
    {
        const QSignalBlocker blocker(d->filter);
        d->filter->setChecked(show);
    }
    emit showClosedTasksChanged(show);
}

bool Sidebar::showClosedTasks() const { return d->sidebarModel->showClosedTasks(); }

// Expanding works in two steps, the reverse of collapsing: while a project is
// closed, the first press opens the projects; once they are all open, it
// opens every task.
void Sidebar::expandAll()
{
    using Kind = SidebarModel::Kind;
    if (d->anyCollapsed(Kind::Project)) {
        d->forEach(Kind::Project, {}, [this](const QModelIndex &project) { d->tree->expand(project); });
        return;
    }
    d->forEach(Kind::Task, {}, [this](const QModelIndex &task) { d->tree->expand(task); });
}

// Collapsing works in two steps: while a task is open, the first press closes
// the tasks; once they are all closed, it closes the projects. Both presses
// also close every tab group of a task, seen or not, so a task opened later
// shows its tab groups closed.
void Sidebar::collapseAll()
{
    using Kind = SidebarModel::Kind;
    d->forEach(Kind::TabGroup, {}, [this](const QModelIndex &tabGroup) { d->tree->collapse(tabGroup); });
    if (d->anyExpanded(Kind::Task)) {
        d->forEach(Kind::Task, {}, [this](const QModelIndex &task) { d->tree->collapse(task); });
        return;
    }
    d->forEach(Kind::Project, {}, [this](const QModelIndex &project) { d->tree->collapse(project); });
}

// Like Collapse All, in two steps, but the focused row and its parents stay
// open. While a task off its path is open, or a tab group of its task, the
// first press closes those; then the projects off its path.
void Sidebar::collapseAllButFocused()
{
    using Kind = SidebarModel::Kind;
    const QModelIndex focused = d->focusedRow();
    QSet<QModelIndex> path;
    QModelIndex task;
    for (QModelIndex up = focused; up.isValid(); up = up.parent()) {
        path.insert(up);
        if (d->kind(up) == Kind::Task)
            task = up;
    }
    for (QModelIndex up = focused.parent(); up.isValid(); up = up.parent())
        d->tree->expand(up);

    std::vector<QModelIndex> open;
    const auto collect = [&](const QModelIndex &index) {
        if (!path.contains(index) && d->sidebarModel->rowCount(index) > 0 && d->tree->isExpanded(index))
            open.push_back(index);
    };
    d->forEach(Kind::Task, {}, collect);
    if (task.isValid())
        d->forEach(Kind::TabGroup, task, collect);
    if (open.empty())
        d->forEach(Kind::Project, {}, collect);
    for (const QModelIndex &index : open)
        d->tree->collapse(index);
    if (focused.isValid())
        d->tree->scrollTo(focused);
}

// Shift+F7: the focused row and every row under it open, with its parents.
// Shift+F8: the rows under it close; when none was open, the row itself.
void Sidebar::setFocusedSubtreeExpanded(bool expand)
{
    const QModelIndex focused = d->focusedRow();
    if (!focused.isValid())
        return;
    const std::vector<QModelIndex> under = d->parentsUnder(focused);
    if (expand) {
        for (QModelIndex up = focused.parent(); up.isValid(); up = up.parent())
            d->tree->expand(up);
        d->tree->expand(focused);
        for (const QModelIndex &index : under)
            d->tree->expand(index);
    } else {
        bool closed = false;
        for (auto it = under.rbegin(); it != under.rend(); ++it) {
            if (d->tree->isExpanded(*it)) {
                d->tree->collapse(*it);
                closed = true;
            }
        }
        if (!closed)
            d->tree->collapse(focused);
    }
    d->tree->scrollTo(focused);
}

// Ctrl+Shift+E: the tree takes the focus, with the focused row current, else
// the first row.
void Sidebar::focusTree()
{
    if (!d->tree->currentIndex().isValid()) {
        QModelIndex row = d->focusedRow();
        if (row.isValid())
            reveal(d->id(row));
        else if (d->sidebarModel->rowCount() > 0)
            d->tree->selectionModel()->setCurrentIndex(d->sidebarModel->index(0, 0),
                                                       QItemSelectionModel::ClearAndSelect);
    }
    d->tree->setFocus(Qt::ShortcutFocusReason);
    if (d->tree->currentIndex().isValid())
        d->tree->scrollTo(d->tree->currentIndex());
}

void Sidebar::revealFocused()
{
    const QModelIndex focused = d->focusedRow();
    if (focused.isValid())
        d->revealIndex(d->homeIndex(focused));
}

bool Sidebar::revealOpen()
{
    const QModelIndex index = d->openIndex();
    if (!index.isValid())
        return false;
    d->revealIndex(d->homeIndex(index));
    return true;
}

void Sidebar::collapseOtherTasks(const QString &taskId)
{
    using Kind = SidebarModel::Kind;
    const QModelIndex task = d->sidebarModel->indexOf(taskId);
    if (!task.isValid() || d->kind(task) != Kind::Task)
        return;
    QModelIndex group = task.parent();
    while (group.isValid() && d->kind(group) != Kind::Group)
        group = group.parent();
    if (!group.isValid())
        return;
    d->forEach(Kind::Task, group, [this, task](const QModelIndex &other) {
        if (other != task)
            d->tree->collapse(other);
    });
}

void Sidebar::setTabGroupsExpanded(const QString &taskId, bool expanded)
{
    using Kind = SidebarModel::Kind;
    const QModelIndex task = d->sidebarModel->indexOf(taskId);
    if (!task.isValid() || d->kind(task) != Kind::Task)
        return;
    if (expanded)
        d->tree->expand(task);
    d->forEach(Kind::TabGroup, task, [this, expanded](const QModelIndex &tabGroup) {
        d->tree->setExpanded(tabGroup, expanded);
    });
}

void Sidebar::setChildrenExpanded(const QString &id, bool expanded)
{
    const QModelIndex row = d->sidebarModel->indexOf(id);
    if (!row.isValid())
        return;
    const std::vector<QModelIndex> under = d->parentsUnder(row);
    if (expanded) {
        d->tree->expand(row);
        for (const QModelIndex &index : under)
            d->tree->expand(index);
    } else {
        for (auto it = under.rbegin(); it != under.rend(); ++it)
            d->tree->collapse(*it);
    }
}

SidebarState Sidebar::state() const
{
    SidebarState state;
    state.collapsed = QStringList(d->collapsed.begin(), d->collapsed.end());
    state.expanded = QStringList(d->expanded.begin(), d->expanded.end());
    std::sort(state.collapsed.begin(), state.collapsed.end());
    std::sort(state.expanded.begin(), state.expanded.end());
    state.showClosedTasks = showClosedTasks();
    return state;
}

void Sidebar::setState(const SidebarState &state)
{
    d->collapsed = QSet<QString>(state.collapsed.begin(), state.collapsed.end());
    d->expanded = QSet<QString>(state.expanded.begin(), state.expanded.end());
    // A change of the filter resets the model, which applies the expansion.
    if (state.showClosedTasks != showClosedTasks())
        setShowClosedTasks(state.showClosedTasks);
    else
        d->applyExpansion({});
}

void Sidebar::reveal(const QString &id)
{
    const QModelIndex index = d->sidebarModel->indexOf(id);
    if (index.isValid())
        d->revealIndex(index);
}

void Sidebar::setOpen(const QString &id, const QString &itemId)
{
    d->openId = id;
    d->openItemId = itemId;
    d->applyOpen();
}

QString Sidebar::openRowId() const { return d->id(d->tree->openRow()); }

// The background follows the system's switch between light and dark. Qt
// tells of it with a PaletteChange, since the inherited colours change. The
// tree's colours follow it in SidebarTree::changeEvent(), and the tab group
// dots, which the model mixes from the application's palette, on repaint.
void Sidebar::setFrameColour(const QColor &colour, bool onTree)
{
    d->frameColour = colour;
    d->frameOnTree = onTree;
    framecolour::setFramed(this, colour.isValid());
    framecolour::setFramed(d->tree, colour.isValid() && onTree);
    applyBackground(this, colour);
    d->applyTreeColours();
}

void Sidebar::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        applyBackground(this, d ? d->frameColour : QColor());
        if (d && d->tree) {
            d->applyTreeColours();
            d->tree->viewport()->update();
        }
    }
}

void Sidebar::setMenuFiller(RowsMenuFiller filler) { d->menuFiller = std::move(filler); }

void Sidebar::setFocusMenuFiller(FocusRowsMenuFiller filler) { d->focusMenuFiller = std::move(filler); }

void Sidebar::setAddMenuFiller(MenuFiller filler) { d->addMenuFiller = std::move(filler); }

SidebarModel::Kind Sidebar::currentKind() const
{
    const QModelIndex index = d->tree->currentIndex();
    return index.isValid() ? d->kind(index) : SidebarModel::Kind::Inbox;
}

QString Sidebar::currentId() const
{
    const QModelIndex index = d->tree->currentIndex();
    return index.isValid() ? d->id(index) : QString();
}

SidebarModel::Kind Sidebar::selectedKind() const
{
    const QModelIndexList rows = d->selectedRows();
    return rows.isEmpty() ? SidebarModel::Kind::Inbox : d->kind(rows.first());
}

QStringList Sidebar::selectedIds() const { return d->ids(d->selectedRows()); }

QString Sidebar::selectedFocusGroupId() const
{
    const QModelIndexList rows = d->selectedRows();
    return rows.isEmpty() ? QString() : d->focusGroupIdOfItem(rows.first());
}

} // namespace mirantepages
