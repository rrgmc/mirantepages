#pragma once

#include "kinds/ItemKind.h"

#include <QStringList>

#include <functional>

class QMenu;

namespace mirantepages {

class KindRegistry;

// The entries of the + menus: the toolbar's, a tab group's + button's and
// its empty tab strip's. See docs/plans/m7-plugins.md#newitemmenu.
namespace NewItemMenu {
// Adds one action per choice of every kind, in the registry's order. When
// only is not empty, only kinds whose id it holds are listed. enabled: false
// disables every action, as the toolbar's menu does with no tab group shown.
void fill(QMenu *menu, const KindRegistry &kinds, std::function<void(const NewItemChoice &)> chosen,
          const QStringList &only = {}, bool enabled = true);
} // namespace NewItemMenu

} // namespace mirantepages
