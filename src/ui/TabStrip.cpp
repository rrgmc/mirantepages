// Stub from task T0. Task T7 implements it.
#include "ui/TabStrip.h"

namespace mirantepages {

TabStrip::TabStrip(QWidget *parent) : QTabBar(parent) {}

int TabStrip::indexOfItem(const QString &) const { return -1; }
QString TabStrip::itemAt(int) const { return {}; }

void TabStrip::paintEvent(QPaintEvent *event) { QTabBar::paintEvent(event); }

} // namespace mirantepages
