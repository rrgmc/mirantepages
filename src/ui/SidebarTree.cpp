// Adapted from mirante-core src/ui/SidebarTree.cpp.
#include "ui/SidebarTree.h"

#include "ui/SidebarDelegate.h"
#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QEvent>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace mirantepages {

namespace {

constexpr qreal radius = 5.0;

// The width of a tab group's rail, the gap between its dot and the rail, and
// the space the rail leaves under the text of the tab group's last item.
constexpr qreal railWidth = 2.0;
constexpr qreal railGap = 2.0;
constexpr qreal railEnd = 4.0;

// The share of a colour dot's icon that the dot fills, from ColourDot.
constexpr qreal dotShare = 1.0 - 2 * 0.22;

// The window colour behind the rows, which Sidebar sets to its own grey, and
// the selection in its full colour when the tree loses the focus: the tree
// rarely has the focus while the user works in the open tab group. Window and
// the active highlight are inherited, so this follows the palette when it is
// called again. Returns whether anything changed.
bool deriveColours(QPalette &palette)
{
    bool changed = false;
    const auto set = [&](QPalette::ColorGroup group, QPalette::ColorRole role, const QColor &colour) {
        if (palette.color(group, role) != colour) {
            palette.setColor(group, role, colour);
            changed = true;
        }
    };
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
        set(group, QPalette::Base, palette.color(group, QPalette::Window));
    for (const auto role : {QPalette::Highlight, QPalette::HighlightedText})
        set(QPalette::Inactive, role, palette.color(QPalette::Active, role));
    return changed;
}

SidebarModel::Kind kindOf(const QModelIndex &index)
{
    return SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());
}

// Whether two rows are of one kind for the selection: FocusItem rows are only
// when they are in the same focus tab group.
bool sameKind(const QModelIndex &a, const QModelIndex &b)
{
    if (kindOf(a) != kindOf(b))
        return false;
    return kindOf(a) != SidebarModel::Kind::FocusItem
        || a.data(SidebarModel::FocusGroupIdRole) == b.data(SidebarModel::FocusGroupIdRole);
}

// Keeps the selection to shown rows of one kind, the kind of the row the
// view acts on, so the view's own record of a Shift range holds only those
// rows. A row of another kind, or a FocusItem row of another focus tab group,
// starts a new selection.
class OneKindSelectionModel : public QItemSelectionModel {
public:
    OneKindSelectionModel(QAbstractItemModel *model, const SidebarTree *tree)
        : QItemSelectionModel(model, const_cast<SidebarTree *>(tree)), tree(tree)
    {
    }

    using QItemSelectionModel::select;
    void select(const QItemSelection &selection, QItemSelectionModel::SelectionFlags command) override
    {
        if (!(command & (Select | Toggle)) || selection.isEmpty()) {
            QItemSelectionModel::select(selection, command);
            return;
        }
        const QModelIndexList indexes = selection.indexes();
        // The row acted on, unless the selection is set anew without it, as
        // when the sidebar puts it back after a reset.
        QModelIndex anchor = tree->selectionTarget();
        if (!anchor.isValid() || ((command & Clear) && !indexes.contains(anchor)))
            anchor = indexes.first();
        QItemSelection kept;
        for (const QModelIndex &index : indexes) {
            if (sameKind(index, anchor) && tree->isShown(index))
                kept.select(index, index);
        }
        if (!(command & Clear)) {
            const QModelIndexList selected = selectedIndexes();
            if (std::any_of(selected.begin(), selected.end(),
                            [&anchor](const QModelIndex &index) { return !sameKind(index, anchor); }))
                command |= Clear;
        }
        QItemSelectionModel::select(kept, command);
    }

private:
    const SidebarTree *tree;
};

} // namespace

SidebarTree::SidebarTree(QWidget *parent) : QTreeView(parent)
{
    QPalette palette = this->palette();
    deriveColours(palette);
    setPalette(palette);
}

void SidebarTree::drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // The whole width of the row, indentation included, inset on both sides.
    const QRectF row(selectionInset, option.rect.top() + 1, viewport()->width() - 2 * selectionInset, option.rect.height() - 2);
    const bool selected = selectionModel() && selectionModel()->isSelected(index);
    const auto kind = SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());

    QColor fill;
    if (selected) {
        fill = option.palette.color(QPalette::Active, QPalette::Highlight);
    } else if (kind == SidebarModel::Kind::Project) {
        // Projects get a light tint of their group's colour, so they stand out
        // between groups and tasks and show their group while its heading is
        // scrolled away.
        QColor tint = index.data(SidebarModel::GroupColourRole).value<QColor>();
        if (!tint.isValid())
            tint = option.palette.color(QPalette::Highlight);
        fill = tints::mix(option.palette.color(QPalette::Base), tint, tints::projectStrength);
    }
    // The row of what the page area shows, so it can be found after another
    // row was selected. Over a project's own tint, as Mirante's hover tint.
    if (!selected && open.isValid() && index == open) {
        const QColor base = fill.isValid() ? fill : option.palette.color(QPalette::Base);
        fill = tints::mix(base, option.palette.color(QPalette::Active, QPalette::Highlight), tints::openRowStrength);
    }
    if (fill.isValid()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(row, radius, radius);
        painter->restore();
    }

    drawTabGroupRail(painter, option, index);

    // The view and the delegate draw the selection with a transparent
    // highlight, so only the text changes colour.
    QStyleOptionViewItem rowOption = option;
    for (const auto group : {QPalette::Active, QPalette::Inactive})
        rowOption.palette.setColor(group, QPalette::Highlight, Qt::transparent);
    QTreeView::drawRow(painter, rowOption, index);
}

// A line in a tab group's colour from under its dot, down the indentation of
// its items, to just above the bottom of its last item's text, so a tab group
// and its items read as one block, as Chrome underlines the tabs of a group.
// Dimmed under a closed task, as the rows are.
void SidebarTree::drawTabGroupRail(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const auto kind = SidebarModel::Kind(index.data(SidebarModel::KindRole).toInt());
    QModelIndex tabGroup;
    // Focus tab groups and their rows have the same rail.
    const bool group = kind == SidebarModel::Kind::TabGroup || kind == SidebarModel::Kind::FocusGroup;
    if (group && isExpanded(index) && model()->rowCount(index) > 0)
        tabGroup = index;
    else if (kind == SidebarModel::Kind::Item || kind == SidebarModel::Kind::FocusItem)
        tabGroup = index.parent();
    if (!tabGroup.isValid())
        return;
    const QColor colour = tabGroup.data(SidebarModel::TabGroupColourRole).value<QColor>();
    const QRectF dot = dotRect(tabGroup);
    if (!colour.isValid() || dot.isEmpty())
        return;

    const QRect &row = option.rect;
    qreal top = row.top();
    qreal bottom = row.bottom() + 1;
    if (group)
        top = dot.bottom() + railGap;
    else if (index.row() == model()->rowCount(tabGroup) - 1)
        bottom = row.center().y() + 1 + option.fontMetrics.height() / 2.0 - railEnd;
    if (bottom <= top)
        return;

    painter->save();
    if (index.data(SidebarModel::ClosedRole).toBool())
        painter->setOpacity(painter->opacity() * SidebarDelegate::dimmedOpacity);
    const qreal left = std::round(dot.center().x() - railWidth / 2);
    painter->fillRect(QRectF(left, top, railWidth, bottom - top), colour);
    painter->restore();
}

// Where a tab group's dot is drawn, in the viewport, as the style lays out the
// row's icon.
QRectF SidebarTree::dotRect(const QModelIndex &tabGroup) const
{
    QStyleOptionViewItem opt;
    initViewItemOption(&opt);
    opt.rect = visualRect(tabGroup);
    if (opt.rect.isEmpty())
        return {};
    opt.features |= QStyleOptionViewItem::HasDecoration | QStyleOptionViewItem::HasDisplay;
    opt.text = tabGroup.data(Qt::DisplayRole).toString();
    opt.icon = tabGroup.data(Qt::DecorationRole).value<QIcon>();
    const QRect icon = style()->subElementRect(QStyle::SE_ItemViewItemDecoration, &opt, this);
    const qreal side = qMin(icon.width(), icon.height()) * dotShare;
    const QPointF centre = QRectF(icon).center();
    return QRectF(centre.x() - side / 2, centre.y() - side / 2, side, side);
}

void SidebarTree::setOpenRow(const QModelIndex &index)
{
    if (open == QPersistentModelIndex(index))
        return;
    open = index;
    viewport()->update();
}

// On macOS, QTreeView emits activated() for a double click but not for Enter,
// so the key is handled here, the same on every platform. So are the Menu key
// and Shift+F10, which open the current row's menu: macOS sends no context
// menu event for them.
void SidebarTree::keyPressEvent(QKeyEvent *event)
{
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && state() != EditingState
        && currentIndex().isValid()) {
        emit enterPressed(currentIndex());
        event->accept();
        return;
    }
    const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
    if ((event->key() == Qt::Key_Menu && modifiers == Qt::NoModifier)
        || (event->key() == Qt::Key_F10 && modifiers == Qt::ShiftModifier)) {
        requestMenuOfCurrent();
        event->accept();
        return;
    }
    QTreeView::keyPressEvent(event);
}

void SidebarTree::requestMenuOfCurrent()
{
    const QModelIndex index = currentIndex();
    if (!index.isValid() || !isShown(index))
        return;
    scrollTo(index);
    const QRect rect = visualRect(index);
    emit menuRequested(index, viewport()->mapToGlobal(QPoint(rect.left() + rect.height(), rect.center().y())));
}

// A right click asks for the row under the mouse. A context menu from the
// keyboard, which some systems send for the Menu key, asks for the current
// row: its position is not on a row.
void SidebarTree::contextMenuEvent(QContextMenuEvent *event)
{
    event->accept();
    if (event->reason() == QContextMenuEvent::Keyboard) {
        requestMenuOfCurrent();
        return;
    }
    const QModelIndex index = indexAt(event->pos());
    if (index.isValid())
        emit menuRequested(index, event->globalPos());
}

// Qt keeps drawing the last accepted drop line while the mouse moves over a
// place that refuses the drop, where nothing would be dropped. The line shows
// only while the place under the mouse takes the drop.
void SidebarTree::dragMoveEvent(QDragMoveEvent *event)
{
    setDropIndicatorShown(true);
    QTreeView::dragMoveEvent(event);
    if (!event->isAccepted()) {
        setDropIndicatorShown(false);
        viewport()->update();
    }
}

void SidebarTree::dragLeaveEvent(QDragLeaveEvent *event)
{
    QTreeView::dragLeaveEvent(event);
    setDropIndicatorShown(true);
}

void SidebarTree::dropEvent(QDropEvent *event)
{
    QTreeView::dropEvent(event);
    setDropIndicatorShown(true);
}

bool SidebarTree::isShown(const QModelIndex &index) const
{
    for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        if (!isExpanded(parent))
            return false;
    }
    return true;
}

void SidebarTree::setModel(QAbstractItemModel *model)
{
    QItemSelectionModel *old = selectionModel();
    QTreeView::setModel(model);
    QItemSelectionModel *made = selectionModel();
    if (model)
        setSelectionModel(new OneKindSelectionModel(model, this));
    // The view does not delete the selection models it replaces.
    if (made != old)
        delete made;
    delete old;
}

QItemSelectionModel::SelectionFlags SidebarTree::selectionCommand(const QModelIndex &index, const QEvent *event) const
{
    target = index;
    return QTreeView::selectionCommand(index, event);
}

void SidebarTree::mousePressEvent(QMouseEvent *event)
{
    lastPressModifiers = event->modifiers();
    doubleClickedRow = QPersistentModelIndex();
    QTreeView::mousePressEvent(event);
}

// QTreeView handles the second press of a double-click in
// mouseDoubleClickEvent(). A plain double-click on a row is reported when the
// button is let go on that row; Ctrl, Shift and Meta keep their meaning for
// the selection. The row is the one under the mouse before QTreeView acts:
// a double-click that collapses a row near the end of the tree scrolls the
// rows, and another row then lies under the mouse.
void SidebarTree::mouseDoubleClickEvent(QMouseEvent *event)
{
    lastPressModifiers = event->modifiers();
    doubleClickedRow = QPersistentModelIndex();
    const QPersistentModelIndex index = indexAt(event->position().toPoint());
    QTreeView::mouseDoubleClickEvent(event);
    const bool plain = !(event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier));
    if (event->button() == Qt::LeftButton && plain && index.isValid())
        doubleClickedRow = index;
}

void SidebarTree::mouseReleaseEvent(QMouseEvent *event)
{
    const QPersistentModelIndex row = doubleClickedRow;
    doubleClickedRow = QPersistentModelIndex();
    QTreeView::mouseReleaseEvent(event);
    if (row.isValid() && event->button() == Qt::LeftButton && indexAt(event->position().toPoint()) == row)
        emit rowDoubleClicked(row);
}

// The colours set in the constructor are set again when the application's
// palette or the sidebar's changes, as when the system switches between light
// and dark. Setting them sends another PaletteChange, which then changes nothing.
void SidebarTree::changeEvent(QEvent *event)
{
    QTreeView::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        if (m_ownBackground)
            return;   // Sidebar gives the tree its colours again
        QPalette palette = this->palette();
        if (deriveColours(palette))
            setPalette(palette);
    }
}

void SidebarTree::setOwnBackground(const std::optional<QPalette> &background)
{
    if (!background && !m_ownBackground)
        return;
    // While this is set, changeEvent() leaves the palette alone.
    m_ownBackground = true;
    QPalette palette;
    if (background) {
        // Every role is set, so nothing comes from the sidebar.
        const QPalette app = QApplication::palette(this);
        for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            for (int role = 0; role < QPalette::NColorRoles; ++role)
                palette.setBrush(group, QPalette::ColorRole(role), app.brush(group, QPalette::ColorRole(role)));
            palette.setColor(group, QPalette::Window, background->color(group, QPalette::Window));
        }
    } else {
        setPalette(QPalette());
        palette = this->palette();
    }
    deriveColours(palette);
    if (palette.resolveMask() != this->palette().resolveMask() || palette != this->palette())
        setPalette(palette);
    m_ownBackground = background.has_value();
}

} // namespace mirantepages
