#pragma once

#include "kinds/KindRegistry.h"
#include "kinds/markdown/MarkdownKind.h"
#include "kinds/plugin/PluginKind.h"
#include "kinds/web/WebKind.h"

#include <memory>

// The Web page kind with its rules, but with views that hold no page, for
// tests of windows and tabs that open the sample workspace. Its pages have
// https addresses, which real views would load from the network.
class LightWebKind : public mirantepages::WebKind {
public:
    mirantepages::ItemView *createView(mirantepages::ItemContext &) const override
    {
        return new mirantepages::ItemView;
    }
};

// registerKinds() with LightWebKind in place of WebKind.
inline void registerLightKinds(mirantepages::KindRegistry &registry)
{
    registry.add(std::make_unique<LightWebKind>());
    registry.add(std::make_unique<mirantepages::MarkdownKind>());
    registry.add(std::make_unique<mirantepages::PluginKind>(mirantepages::PluginServices{}));
}
