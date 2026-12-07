#include "kinds/KindRegistry.h"

namespace mirantepages {

KindRegistry::KindRegistry() = default;
KindRegistry::~KindRegistry() = default;

void KindRegistry::add(std::unique_ptr<ItemKind> kind)
{
    if (kind)
        kinds.push_back(std::move(kind));
}

const ItemKind *KindRegistry::find(const QString &id) const
{
    for (const auto &kind : kinds) {
        if (kind->id() == id)
            return kind.get();
    }
    return nullptr;
}

std::vector<const ItemKind *> KindRegistry::all() const
{
    std::vector<const ItemKind *> result;
    result.reserve(kinds.size());
    for (const auto &kind : kinds)
        result.push_back(kind.get());
    return result;
}

} // namespace mirantepages
