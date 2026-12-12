#include "ui/BrowserActions.h"

#include <QAction>
#include <QMenu>

namespace mirantepages {

QList<QAction *> addOpenInBrowserActions(QMenu *menu, BrowserOpener *opener, QObject *context,
                                         std::function<void(BrowserOpener::Target target)> open)
{
    QList<QAction *> added;
    if (!menu || !opener)
        return added;
    added << menu->addAction(opener->actionText(), context,
                             [open] { open(BrowserOpener::Target::DefaultBrowser); });
    if (opener->chromeAvailable())
        added << menu->addAction(opener->chromeActionText(), context,
                                 [open] { open(BrowserOpener::Target::Chrome); });
    return added;
}

} // namespace mirantepages
