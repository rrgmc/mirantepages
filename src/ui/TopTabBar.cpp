// Adapted from mirante-core src/ui/RootTabBar.cpp.
#include "ui/TopTabBar.h"

#include "ui/TabBars.h"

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
