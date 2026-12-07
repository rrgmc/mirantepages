// Adapted from mirante-core src/ui/RootTabBar.h.
#pragma once

#include <functional>

class QTabBar;

namespace mirantepages::tabbar {

// Draws the tabs of a bar as QTabBar does. A tab for which italic returns true
// has an italic title. The current tab is drawn as selected only if
// selectionShown; it is drawn last so that it overlaps its neighbours.
void paintTabs(QTabBar *bar, const std::function<bool(int)> &italic);

// Shows or hides the current tab's selection. AppStyle reads the flag to hide
// the current tab's close button too.
void setSelectionShown(QTabBar *bar, bool shown);
bool selectionShown(const QTabBar *bar);

} // namespace mirantepages::tabbar
