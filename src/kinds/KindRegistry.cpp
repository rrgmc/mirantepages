// Stub from task T0. Task T7 implements it.
#include "kinds/KindRegistry.h"

namespace mirantepages {

KindRegistry::KindRegistry() = default;
KindRegistry::~KindRegistry() = default;

void KindRegistry::add(std::unique_ptr<ItemKind> kind) { kinds.push_back(std::move(kind)); }
const ItemKind *KindRegistry::find(const QString &) const { return nullptr; }
std::vector<const ItemKind *> KindRegistry::all() const { return {}; }

} // namespace mirantepages
