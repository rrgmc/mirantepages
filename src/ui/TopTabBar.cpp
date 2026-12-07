// Stub from task T0. Task T7 implements it.
#include "ui/TopTabBar.h"

namespace mirantepages {

TopTabBar::TopTabBar(QWidget *parent) : QTabBar(parent) {}

int TopTabBar::indexOfTab(const QString &) const { return -1; }
QString TopTabBar::idAt(int) const { return {}; }

void TopTabBar::mousePressEvent(QMouseEvent *event) { QTabBar::mousePressEvent(event); }
void TopTabBar::mouseReleaseEvent(QMouseEvent *event) { QTabBar::mouseReleaseEvent(event); }
void TopTabBar::paintEvent(QPaintEvent *event) { QTabBar::paintEvent(event); }

} // namespace mirantepages
