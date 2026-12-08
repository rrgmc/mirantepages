// Adapted from mirante-core src/ui/RootTabBar.cpp.
#include "ui/TopTabBar.h"

#include "ui/DragData.h"
#include "ui/SidebarModel.h"
#include "ui/TabBars.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QVariant>

#include <optional>

namespace mirantepages {

namespace {

// How far outside the bar a tab must be released to go to a new window.
constexpr int detachDistance = 40;
// The dynamic property that holds the tab pressed for a drag, or -1.
const char *const pressedTabProperty = "mirantepagesPressedTab";

bool isTabGroupId(const QString &id) { return !id.isEmpty() && id != kInboxId && id != kTrashId; }

// An item row from a tab strip or the sidebar.
bool isItemDrag(const QMimeData *data)
{
    const std::optional<dragdata::Row> row = dragdata::readRow(data);
    return row && row->kind == SidebarModel::Kind::Item && !row->id.isEmpty();
}

} // namespace

TopTabBar::TopTabBar(QWidget *parent)
    : QTabBar(parent)
{
    setTabsClosable(true);
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setMovable(true);
    setAcceptDrops(true);
    setProperty(pressedTabProperty, -1);
}

int TopTabBar::indexOfTab(const QString &id) const
{
    if (id.isEmpty())
        return -1;
    for (int i = 0; i < count(); ++i) {
        if (idAt(i) == id)
            return i;
    }
    return -1;
}

QString TopTabBar::idAt(int index) const { return tabData(index).toString(); }

void TopTabBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int index = tabAt(event->position().toPoint());
        setProperty(pressedTabProperty, index);
        if (index >= 0)
            emit tabPressed(index);
    }
    QTabBar::mousePressEvent(event);
}

// A middle click on a tab closes it, as in web browsers. A tab group's tab
// dragged well out of the bar and released there asks to go to a new window.
// The pressed tab is current: a press makes it so, and a drag along the bar
// keeps it so.
void TopTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        const int index = tabAt(event->position().toPoint());
        if (index >= 0) {
            emit tabCloseRequested(index);
            return;
        }
    }
    if (event->button() != Qt::LeftButton) {
        QTabBar::mouseReleaseEvent(event);
        return;
    }
    const bool pressed = property(pressedTabProperty).toInt() >= 0;
    setProperty(pressedTabProperty, -1);
    unsetCursor();
    const bool out = !rect().adjusted(-detachDistance, -detachDistance, detachDistance, detachDistance)
                          .contains(event->position().toPoint());
    // The base class ends a drag along the bar first, so the index is final.
    QTabBar::mouseReleaseEvent(event);
    const int index = currentIndex();
    if (pressed && out && index >= 0 && isTabGroupId(idAt(index)))
        emit detachRequested(index);
}

// While a tab is dragged far out of the bar, the cursor says that a release
// makes a new window.
void TopTabBar::mouseMoveEvent(QMouseEvent *event)
{
    QTabBar::mouseMoveEvent(event);
    if (!(event->buttons() & Qt::LeftButton))
        return;
    const int pressed = property(pressedTabProperty).toInt();
    const bool out = pressed >= 0 && isTabGroupId(idAt(currentIndex()))
        && !rect().adjusted(-detachDistance, -detachDistance, detachDistance, detachDistance)
                .contains(event->position().toPoint());
    if (out)
        setCursor(Qt::DragMoveCursor);
    else
        unsetCursor();
}

void TopTabBar::contextMenuEvent(QContextMenuEvent *event)
{
    const int index = tabAt(event->pos());
    if (index < 0) {
        QTabBar::contextMenuEvent(event);
        return;
    }
    event->accept();
    emit menuRequested(index, event->globalPos());
}

void TopTabBar::dragEnterEvent(QDragEnterEvent *event)
{
    if (isItemDrag(event->mimeData())) {
        event->acceptProposedAction();
        return;
    }
    QTabBar::dragEnterEvent(event);
}

// Only a tab group's tab takes an item.
void TopTabBar::dragMoveEvent(QDragMoveEvent *event)
{
    const int index = tabAt(event->position().toPoint());
    if (isItemDrag(event->mimeData()) && index >= 0 && isTabGroupId(idAt(index))) {
        event->setDropAction(Qt::MoveAction);
        event->accept();
        return;
    }
    event->ignore();
}

void TopTabBar::dropEvent(QDropEvent *event)
{
    const int index = tabAt(event->position().toPoint());
    const std::optional<dragdata::Row> row = dragdata::readRow(event->mimeData());
    if (!row || row->kind != SidebarModel::Kind::Item || index < 0 || !isTabGroupId(idAt(index))) {
        event->ignore();
        return;
    }
    event->setDropAction(Qt::MoveAction);
    event->accept();
    // Several items, the selected tabs of a strip, each go to the end, in order.
    for (const QString &id : row->ids())
        emit itemDropped(index, id);
}

void TopTabBar::paintEvent(QPaintEvent *event)
{
    // Only QTabBar's own painting draws a tab being dragged. A drag starts with
    // a press, which makes the tab current, so the selection is shown by then.
    if (tabbar::selectionShown(this)) {
        QTabBar::paintEvent(event);
        return;
    }
    tabbar::paintTabs(this, {});
}

} // namespace mirantepages
