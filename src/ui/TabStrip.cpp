#include "ui/TabStrip.h"

#include "ui/TabBars.h"

#include <QAtomicInt>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QVariant>

namespace mirantepages {

namespace {

const QString temporaryPrefix = QStringLiteral("temporary:");

} // namespace

// Partly stubs from task T0 of the M3 plan.
struct TabStrip::Private {
};

TabStrip::TabStrip(QWidget *parent)
    : QTabBar(parent), d(std::make_unique<Private>())
{
    setDrawBase(false);
    setExpanding(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
}

TabStrip::~TabStrip() = default;

int TabStrip::indexOfItem(const QString &id) const
{
    if (id.isEmpty())
        return -1;
    for (int i = 0; i < count(); ++i) {
        if (itemAt(i) == id)
            return i;
    }
    return -1;
}

QString TabStrip::itemAt(int index) const { return tabData(index).toString(); }

bool TabStrip::isTemporary(int index) const { return isTemporaryId(itemAt(index)); }

QString TabStrip::temporaryId()
{
    static QAtomicInt next;
    return temporaryPrefix + QString::number(next.fetchAndAddRelaxed(1) + 1);
}

bool TabStrip::isTemporaryId(const QString &id) { return id.startsWith(temporaryPrefix); }

void TabStrip::setKeepButton(int, bool) {}

// Drawn as the top tab bar's tabs are, so each bar shows its own current tab.
// Temporary tabs are in italics.
void TabStrip::paintEvent(QPaintEvent *)
{
    tabbar::paintTabs(this, [this](int index) { return isTemporary(index); });
}

void TabStrip::mousePressEvent(QMouseEvent *event) { QTabBar::mousePressEvent(event); }

void TabStrip::mouseMoveEvent(QMouseEvent *event) { QTabBar::mouseMoveEvent(event); }

void TabStrip::mouseReleaseEvent(QMouseEvent *event) { QTabBar::mouseReleaseEvent(event); }

void TabStrip::contextMenuEvent(QContextMenuEvent *event) { QTabBar::contextMenuEvent(event); }

void TabStrip::keyPressEvent(QKeyEvent *event) { QTabBar::keyPressEvent(event); }

void TabStrip::dragEnterEvent(QDragEnterEvent *event) { QTabBar::dragEnterEvent(event); }

void TabStrip::dragMoveEvent(QDragMoveEvent *event) { QTabBar::dragMoveEvent(event); }

void TabStrip::dropEvent(QDropEvent *event) { QTabBar::dropEvent(event); }

} // namespace mirantepages
