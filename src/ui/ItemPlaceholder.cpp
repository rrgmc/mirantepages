// Stub from task T0. Task T7 implements it.
#include "ui/ItemPlaceholder.h"

#include "core/Entities.h"
#include "kinds/ItemKind.h"

namespace mirantepages {

ItemPlaceholder::ItemPlaceholder(const Item &, const ItemKind *, QWidget *parent) : QWidget(parent) {}

void ItemPlaceholder::setItem(const Item &, const ItemKind *) {}

} // namespace mirantepages
