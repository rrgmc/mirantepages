// Adapted from mirante-core src/ui/SidebarTree.cpp.
#include "ui/SidebarTree.h"

#include "ui/SidebarModel.h"
#include "ui/Tints.h"

#include <QEvent>
#include <QKeyEvent>
#include <QPainter>

namespace mirantepages {

namespace {

constexpr int inset = 6;
constexpr qreal radius = 5.0;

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
    const QRectF row(inset, option.rect.top() + 1, viewport()->width() - 2 * inset, option.rect.height() - 2);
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
    if (fill.isValid()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(row, radius, radius);
        painter->restore();
    }

    // The view and the delegate draw the selection with a transparent
    // highlight, so only the text changes colour.
    QStyleOptionViewItem rowOption = option;
    for (const auto group : {QPalette::Active, QPalette::Inactive})
        rowOption.palette.setColor(group, QPalette::Highlight, Qt::transparent);
    QTreeView::drawRow(painter, rowOption, index);
}

// On macOS, QTreeView emits activated() for a double click but not for Enter,
// so the key is handled here, the same on every platform.
void SidebarTree::keyPressEvent(QKeyEvent *event)
{
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && state() != EditingState
        && currentIndex().isValid()) {
        emit enterPressed(currentIndex());
        event->accept();
        return;
    }
    QTreeView::keyPressEvent(event);
}

// The colours set in the constructor are set again when the application's
// palette or the sidebar's changes, as when the system switches between light
// and dark. Setting them sends another PaletteChange, which then changes nothing.
void SidebarTree::changeEvent(QEvent *event)
{
    QTreeView::changeEvent(event);
    if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange) {
        QPalette palette = this->palette();
        if (deriveColours(palette))
            setPalette(palette);
    }
}

} // namespace mirantepages
