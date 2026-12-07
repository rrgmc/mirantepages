// Stub from task T0. Task T7 implements it.
#include "ui/InboxView.h"

#include "core/Model.h"
#include "kinds/KindRegistry.h"

namespace mirantepages {

struct InboxView::Private {};

InboxView::InboxView(const Model &, const KindRegistry &, QWidget *parent)
    : QWidget(parent), d(std::make_unique<Private>())
{
}

InboxView::~InboxView() = default;

int InboxView::rowCount() const { return 0; }

} // namespace mirantepages
