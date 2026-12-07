// Adapted from mirante-core src/ui/RootTabBar.cpp.
#include "ui/TopTabBar.h"

#include "ui/TabBars.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QVariant>

namespace mirantepages {

TopTabBar::TopTabBar(QWidget *parent)
    : QTabBar(parent)
{
    setTabsClosable(true);
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setMovable(true);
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
        if (index >= 0)
            emit tabPressed(index);
    }
    QTabBar::mousePressEvent(event);
}

// A middle click on a tab closes it, as in web browsers.
void TopTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton) {
        const int index = tabAt(event->position().toPoint());
        if (index >= 0) {
            emit tabCloseRequested(index);
            return;
        }
    }
    QTabBar::mouseReleaseEvent(event);
}

// Stubs from task T0 of the M3 plan.
void TopTabBar::mouseMoveEvent(QMouseEvent *event) { QTabBar::mouseMoveEvent(event); }

void TopTabBar::contextMenuEvent(QContextMenuEvent *event) { QTabBar::contextMenuEvent(event); }

void TopTabBar::dragEnterEvent(QDragEnterEvent *event) { QTabBar::dragEnterEvent(event); }

void TopTabBar::dragMoveEvent(QDragMoveEvent *event) { QTabBar::dragMoveEvent(event); }

void TopTabBar::dropEvent(QDropEvent *event) { QTabBar::dropEvent(event); }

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
