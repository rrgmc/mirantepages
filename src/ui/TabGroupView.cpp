// Stub from task T0. Task T7 implements it.
#include "ui/TabGroupView.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"
#include "ui/TabStrip.h"

namespace mirantepages {

struct TabGroupView::Private {
    QString tabGroupId;
};

TabGroupView::TabGroupView(const Model &, const KindRegistry &, const QString &tabGroupId, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
    d->tabGroupId = tabGroupId;
}

TabGroupView::~TabGroupView() = default;

QString TabGroupView::tabGroupId() const { return d->tabGroupId; }
QString TabGroupView::currentItemId() const { return {}; }
void TabGroupView::setCurrentItem(const QString &) {}
TabStrip *TabGroupView::strip() const { return nullptr; }
QWidget *TabGroupView::header() const { return nullptr; }
QWidget *TabGroupView::viewOf(const QString &) const { return nullptr; }
void TabGroupView::changeEvent(QEvent *event) { QWidget::changeEvent(event); }

} // namespace mirantepages
