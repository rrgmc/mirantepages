#pragma once

#include "bridge/BrowserOpener.h"

#include <QList>

#include <functional>

class QAction;
class QMenu;
class QObject;

namespace mirantepages {

// Adds "Open in Browser" to menu, and "Open in Chrome" after it while the
// extension is connected. Each calls open with its target, in context.
// Adds nothing when opener is null. Returns the actions added, so the caller
// can disable them.
QList<QAction *> addOpenInBrowserActions(QMenu *menu, BrowserOpener *opener, QObject *context,
                                         std::function<void(BrowserOpener::Target target)> open);

} // namespace mirantepages
