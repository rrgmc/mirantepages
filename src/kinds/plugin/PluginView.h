#pragma once

#include "kinds/ItemView.h"
#include "kinds/plugin/PluginServices.h"

#include <memory>

namespace mirantepages {

class ItemContext;

// The tab of a plugin item: the plugin's page, with the version bar above
// it when the workspace uses a newer version, or a placeholder that says why
// the plugin does not run. A heavy view: it starts unloaded. See
// docs/research/plugin-system.md#pluginview and docs/plans/m7-plugins.md#d-kinds.
class PluginView : public ItemView {
    Q_OBJECT
public:
    PluginView(ItemContext &context, const PluginServices &services, QWidget *parent = nullptr);
    ~PluginView() override;

    bool isHeavy() const override { return true; }
    bool isLoaded() const override;
    bool holdsPage() const override;   // a page, not a placeholder
    void load() override;
    void unload() override;
    void reload() override;
    // data or pluginVersion changed: tells the page of data written
    // elsewhere, unless it is the page's own write.
    void configChanged() override;
    // Tells the page of the new list, when its plugin may read it.
    void tabListChanged() override;
    QUrl currentUrl() const override { return {}; }   // nothing to Keep, copy or open in a browser
    void fillTabMenu(QMenu *menu) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
