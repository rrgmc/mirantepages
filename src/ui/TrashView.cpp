#include "ui/TrashView.h"

// T0 stubs. Task T4 implements these.

namespace mirantepages {

struct TrashView::Private {
};

TrashView::TrashView(const Model &, EntityActions &, QWidget *parent) : QWidget(parent), d(std::make_unique<Private>())
{
}
TrashView::~TrashView() = default;
QStringList TrashView::shownIds() const { return {}; }
void TrashView::select(const QString &) {}

} // namespace mirantepages
