#include "ui/NewItemMenu.h"

#include "kinds/KindRegistry.h"

#include <QMenu>

namespace mirantepages {

// Part E fills this in.
void NewItemMenu::fill(QMenu *menu, const KindRegistry &kinds, std::function<void(const NewItemChoice &)> chosen,
                       const QStringList &only, bool enabled)
{
    (void)menu;
    (void)kinds;
    (void)chosen;
    (void)only;
    (void)enabled;
}

} // namespace mirantepages
