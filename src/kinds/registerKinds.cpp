#include "kinds/KindRegistry.h"
#include "kinds/markdown/MarkdownKind.h"
#include "kinds/plugin/PluginKind.h"
#include "kinds/plugin/PluginServices.h"
#include "kinds/web/WebKind.h"

namespace mirantepages {

// Every kind of this build. Adding a kind means writing its class, adding one
// line here and adding its tests. See docs/item-kinds.md.
void registerKinds(KindRegistry &registry) { registerKinds(registry, PluginServices{}); }

void registerKinds(KindRegistry &registry, const PluginServices &plugins)
{
    registry.add(std::make_unique<WebKind>());
    registry.add(std::make_unique<MarkdownKind>());
    registry.add(std::make_unique<PluginKind>(plugins));
}

} // namespace mirantepages
