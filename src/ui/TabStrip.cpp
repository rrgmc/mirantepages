#include "ui/TabStrip.h"

#include "ui/TabBars.h"

#include <QPaintEvent>
#include <QVariant>

namespace mirantepages {

// In M1 the strip only shows the items: it is not closable or movable and
// has no + button. Each tab's data is its item id.
TabStrip::TabStrip(QWidget *parent)
    : QTabBar(parent)
{
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
}

int TabStrip::indexOfItem(const QString &itemId) const
{
    if (itemId.isEmpty())
        return -1;
    for (int i = 0; i < count(); ++i) {
        if (itemAt(i) == itemId)
            return i;
    }
    return -1;
}

QString TabStrip::itemAt(int index) const { return tabData(index).toString(); }

// Drawn as the top tab bar's tabs are, so each bar shows its own current tab.
// M3 passes the temporary tabs as italic.
void TabStrip::paintEvent(QPaintEvent *) { tabbar::paintTabs(this, {}); }

} // namespace mirantepages
