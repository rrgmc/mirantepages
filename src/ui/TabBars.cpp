// Stub from task T0. Task T4 implements it.
#include "ui/TabBars.h"

namespace mirantepages::tabbar {

void paintTabs(QTabBar *, const std::function<bool(int)> &) {}
void setSelectionShown(QTabBar *, bool) {}
bool selectionShown(const QTabBar *) { return true; }

} // namespace mirantepages::tabbar
