#include "ui/ItemContexts.h"

#include "kinds/ItemView.h"
#include "ui/PageServices.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
ItemView *createItemView(PageServices &, const QString &, TabHost &) { return new ItemView; }

ItemView *createTemporaryView(PageServices &, const QUrl &, const QString &, TabHost &) { return new ItemView; }

} // namespace mirantepages
