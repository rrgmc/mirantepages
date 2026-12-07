#pragma once

#include "kinds/ItemKind.h"

#include <QString>

#include <memory>
#include <vector>

namespace mirantepages {

// Maps a kind id to its ItemKind.
class KindRegistry {
public:
    KindRegistry();
    ~KindRegistry();
    void add(std::unique_ptr<ItemKind> kind);
    const ItemKind *find(const QString &id) const;   // nullptr for a kind this build does not know
    std::vector<const ItemKind *> all() const;        // in the order added
private:
    std::vector<std::unique_ptr<ItemKind>> kinds;
};

void registerKinds(KindRegistry &registry);   // src/kinds/registerKinds.cpp: web, then markdown

} // namespace mirantepages
