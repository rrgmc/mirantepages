#include "kinds/KindRegistry.h"
#include "kinds/markdown/MarkdownKind.h"
#include "kinds/web/WebKind.h"

namespace mirantepages {

// Every kind of this build. Adding a kind means writing its class, adding one
// line here and adding its tests. See docs/item-kinds.md.
void registerKinds(KindRegistry &registry)
{
    registry.add(std::make_unique<WebKind>());
    registry.add(std::make_unique<MarkdownKind>());
}

} // namespace mirantepages
