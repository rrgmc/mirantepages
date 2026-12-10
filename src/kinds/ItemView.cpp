#include "kinds/ItemView.h"

namespace mirantepages {

void ItemView::focusBody()
{
    for (QWidget *child : findChildren<QWidget *>()) {
        if (child->isVisible() && (child->focusPolicy() & Qt::TabFocus)) {
            child->setFocus(Qt::ShortcutFocusReason);
            return;
        }
    }
    setFocus(Qt::ShortcutFocusReason);
}

} // namespace mirantepages
